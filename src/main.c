#include "board.h"
#include "soft_limiter.h"
#include "audio_hpf.h"
static unsigned limiter_mix;
#include "board_config.h"
#include "display.h"
#include "save_store.h"
#include "rgb_led.h"

#define songs (game_tracks[0].modes)
#include "spectrum.inc"
static GameApp app;
static uint8_t judged[8192]; /* Capacity enforced by the song converter. */
static GameFrame frame;
static GameApp view;
static volatile uint32_t audio_epoch;
extern volatile uint32_t audio_late,audio_dma_overruns,audio_dma_stalls,audio_dma_errors;
static unsigned pressure;
static uint32_t last_faults;
/* Read-only via debugger. No serial traffic during gameplay. */
volatile uint32_t tune_note_frames,tune_frame_overruns,tune_max_frame_ms;
static int snapshot(void){
    /* Foreground only. An ISR always finishes before execution resumes.
       Reject interrupted copies before dereferencing any copied pointer. */
    uint32_t before=audio_epoch;
    __asm volatile ("" ::: "memory");
    view=app;
    __asm volatile ("" ::: "memory");
    if(before!=audio_epoch)return 0;
    game_frame(&frame,&view);
    __asm volatile ("" ::: "memory");
    return before==audio_epoch;
}
static uint8_t oled_pixels[OLED_COLUMNS*OLED_PAGES];
static uint8_t oled_sent[OLED_COLUMNS*OLED_PAGES];

void audio_fill(int16_t *buffer) {
    ++audio_epoch;
    uint8_t raw=board_buttons();
    uint32_t now=board_ms();
    int play_input=app.state==GAME_PLAY;
    play_input|=app.state==GAME_CALIBRATION;
    uint8_t pressed=play_input ? buttons_update_play(app.buttons,raw,now) :
        buttons_update(app.buttons,raw,now);
    pressed=game_app_filter_start(&app,pressed,now);
    game_app_press(&app,pressed);
    unsigned volume=game_output_volume(&app);
    if (volume>GAME_VOLUME_LIMIT) volume=GAME_VOLUME_LIMIT;
    unsigned limiter_target=app.limiter_off?0u:128u;
    int32_t volume_steps=volume/GAME_VOLUME_STEP;
    for (unsigned i=0;i<AUDIO_BLOCK_FRAMES;i++) {
        int16_t melody,backing;
        game_app_sample(&app,&melody,&backing);
        int16_t sum=rg_mix_mono(melody,backing);
        const int32_t full_scale=GAME_VOLUME_MAX/GAME_VOLUME_STEP;
        /* Keep history across DMA boundaries. One sample of delay, half gain. */
        static int32_t prev,prev2;
        int32_t filtered=(sum+2*prev+prev2)/8;
        prev2=prev;
        prev=sum;
        static int32_t low_q7;
        _Static_assert(RG_SAMPLE_RATE==16000u,"Recalculate high-pass coefficient");
        filtered=audio_hpf300(&low_q7,filtered);
        int16_t out=(int16_t)(filtered*volume_steps/full_scale);
        /* Crossfade bypass over 8 ms without a gain step. */
        if(limiter_mix<limiter_target)++limiter_mix;
        else if(limiter_mix>limiter_target)--limiter_mix;
        buffer[2u*i]=buffer[2u*i+1]=soft_limit(out,limiter_mix);
    }
}


int main(void) {
    TftBus tft = {0,board_tft_write,board_tft_reset,board_delay,board_tft_queue,board_tft_finish};
    OledBus oled = {board_oled_write,0,OLED_ADDR_7BIT};
    board_init();
    RgbLed strip[RGB_LED_COUNT]={0};
    RgbLedTransition led_transition={0};
    board_delay(0,1); /* reset low before clearing the strip at startup */
    board_rgb_led_submit(strip);
    uint32_t last_led=0;
    game_app_init(&app,songs,judged);
    SaveStore storage;
    SaveData saved=save_capture(&app);
    if (save_open(&storage,&board_save_flash,&saved)) save_apply(&app,&saved);
    app.volume=GAME_VOLUME_DEFAULT; /* Volume is session-only. */
    saved=save_capture(&app);
    SaveData pending_save=saved;
    uint32_t save_at=0;
    display_init(&tft);
    if (oled_init(&oled)) {
        oled.address ^= 1u;
        if (oled_init(&oled)) oled.write=0;
    }
    if (oled.write) {
        if (oled_visible(&oled,0) || oled_contrast(&oled,127)) oled.write=0;
    }
    /* Mix peripheral initialization timing into the first demo draw. */
    app.demo_rng=board_subtick() ^ (board_ms()<<16);
    limiter_mix=app.limiter_off?0u:128u;
    board_audio_start();
    uint32_t next=board_ms(),last_oled_service=next;
    unsigned repaired=0,frame_fraction=0, oled_page_valid=0, pending_pages=0;
    unsigned spec_active=0,spec_tick=~0u;
    uint32_t spec_last=0;
    unsigned oled_active=OLED_SCENE_BLANK,oled_powered=0;
    for (;;) {
        board_audio_service();
        uint32_t now=board_ms();
        int32_t slack=(int32_t)(next-now);
        /* Bound OLED starvation even if a long TFT transition takes the whole frame. */
        int oled_due=oled.write && (pending_pages || (!oled_powered && oled_page_valid==((1u<<OLED_PAGES)-1u)));
        int realtime=frame.state==GAME_PLAY && (!frame.opening_ready || frame.countdown==1);
        int oled_force=!realtime && oled_due && now-last_oled_service>=24u;
        if (slack<=0 && !oled_force) {
            /* Use a common 60 Hz timebase to avoid drift when switching rates. */
            unsigned period=realtime?1000u:2000u;
            if((now-next)>=period/60u)next=now;
            frame_fraction+=period;
            next+=frame_fraction/60u;
            frame_fraction%=60u;
            repaired=0;
            uint32_t faults=audio_late+audio_dma_overruns+audio_dma_stalls+audio_dma_errors;
            if(faults!=last_faults){pressure=30;last_faults=faults;}
            if(!snapshot() && !snapshot()){next=board_ms();continue;}
            display_budget(board_ms,next,pressure);
            if(pressure)--pressure;
            /* Submit moving notes before LED preparation and OLED work. */
            if(frame.state==GAME_PLAY){
                display_frame(&tft,&frame,now);
                if(realtime && !frame.opening_ready && !frame.restart_fade && !frame.lesson){
                    uint32_t done=board_ms();
                    ++tune_note_frames;
                    if((int32_t)(done-next)>0)++tune_frame_overruns;
                    if(done-now>tune_max_frame_ms)tune_max_frame_ms=done-now;
                }
            }
            uint16_t led_beat=view.state==GAME_PLAY ? game_app_beat_led(&view) : game_app_menu_beat_led(&view);
            if(view.state!=GAME_PLAY){
            __asm volatile ("cpsid i" ::: "memory");
            /* Skip all record scans while playback owns the audio clock. */
            if (app.state!=GAME_PLAY && app.state!=GAME_INTRO
                && app.state!=GAME_CALIBRATION && app.state!=GAME_CELEBRATE && app.state!=GAME_SPLASH_BOOT && app.state!=GAME_SPLASH_PROJECT
                && !app.start_after_cue) {
                /* Save the active chart and cached records for every other track. */
                SaveData current=save_capture(&app);
                if (!save_equal(&current,&pending_save)) {
                    pending_save=current;
                    save_at=app.state==GAME_RESULT ? now : now+300u;
                }
                if ((int32_t)(now-save_at)>=0 && !save_equal(&current,&saved)) {
                    /* Flash stalls instruction fetch on this MCU. Stop DMA while saving. */
                    board_audio_suspend();
                    if (!save_append(&storage,&current)) saved=current;
                    else save_at=now+1000u;
                    board_audio_resume();
                }
            }
            __asm volatile ("cpsie i" ::: "memory");
            }
            unsigned scene=oled_scene_key(&frame,0);
            unsigned refresh=scene!=oled_active || scene<OLED_SCENE_TITLE;
            unsigned playing=frame.state==GAME_PLAY && scene>=OLED_SCENE_TITLE && !frame.lesson;
            if(playing!=spec_active){refresh=1;spec_tick=~0u;}
            spec_active=playing;
            if(oled.write && refresh){
                oled_active=scene;
                if(spec_active)oled_play_title(oled_pixels,frame.track);
                else
                if(scene>=OLED_SCENE_TITLE)
                    oled_title_render(oled_pixels,(scene-OLED_SCENE_TITLE)/8u,0,0);
                else if(scene==OLED_SCENE_READY)oled_prompt_render(oled_pixels,&frame,0);
                else oled_status_render(oled_pixels,&frame,0);
                pending_pages=0;
                for(unsigned page=0;page<OLED_PAGES;page++){
                    unsigned bit=1u<<page,base=page*OLED_COLUMNS;
                    if(!(oled_page_valid&bit)){pending_pages|=bit;continue;}
                    for(unsigned x=0;x<OLED_COLUMNS;x++)
                        if(oled_pixels[base+x]!=oled_sent[base+x]){pending_pages|=bit;break;}
                }
            }
            if (now-last_led>=32u) {
                last_led=now;
                rgb_led_render(strip,&frame,led_beat,now);
                rgb_led_loading(&led_transition,strip,display_transition_active(&frame),
                    frame.state==GAME_INTRO ||
                    frame.state==GAME_CELEBRATE ||
                    (frame.state==GAME_PLAY && frame.opening_ready),now);
                board_rgb_led_submit(strip);
            }
            if(frame.state!=GAME_PLAY)display_frame(&tft,&frame,now);
            if (frame.state==GAME_PLAY && view.waiting_reveal && frame.opening_ready && display_game_revealed()) {
                __asm volatile ("cpsid i" ::: "memory");
                if (app.run_id==frame.run_id) game_app_reveal_complete(&app);
                __asm volatile ("cpsie i" ::: "memory");
            }
            continue;
        }
        /* A 128-byte I2C page needs roughly 3 ms at 400 kHz. */
        if (oled_due && (slack>=5 || oled_force)) {
            last_oled_service=now;
            if(pending_pages){
                unsigned page=0;
                while(!(pending_pages&(1u<<page)))++page;
                unsigned base=page*OLED_COLUMNS;
                if(oled_page(&oled,page,oled_pixels+base)){
                    oled_page_valid&=~(1u<<page);
                    continue;
                }
                for(unsigned x=0;x<OLED_COLUMNS;x++)oled_sent[base+x]=oled_pixels[base+x];
                oled_page_valid|=1u<<page;
                pending_pages&=~(1u<<page);
            }else if(!oled_visible(&oled,1))oled_powered=1;
            continue;
        }
        if(realtime && !repaired && !pressure && !oled_due && slack>=5){
            repaired=1;
            display_repair(&tft);
            continue;
        }
        /* Never queue late frames or run analysis inside the audio ISR. */
        if(spec_active && oled.write && oled_powered && !oled_due && !pressure &&
           !frame.restart_fade && slack>=6 && now-spec_last>=112u){
            unsigned tick=view.game.sample/(RG_SAMPLE_RATE/8u);
            if(tick!=spec_tick){
                spec_tick=tick;spec_last=now;
                if(spectrum_send(&oled,oled_sent,spectrum_at(frame.track,view.game.sample))){
                    oled_page_valid&=~0xc0u;
                    pending_pages|=0xc0u;
                    pressure=30;
                }
                continue;
            }
        }
        board_idle();
    }
}

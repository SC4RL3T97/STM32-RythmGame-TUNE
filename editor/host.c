/* Capture the exact RGB565 pixels emitted by the firmware's ILI9341 driver. */
#include "display.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint16_t pix[TFT_HEIGHT][TFT_WIDTH];
static unsigned command,x0,x1,y0,y1,pixel;
static int write_data(void *ctx,int data,const uint8_t *p,size_t n){
 (void)ctx;
 if(!data){assert(n==1);command=p[0];pixel=0;}
 else if(command==0x2a||command==0x2b){assert(n==4);unsigned a=p[0]*256u+p[1],b=p[2]*256u+p[3];
 if(command==0x2a){x0=a;x1=b;assert(x1<TFT_WIDTH);}else{y0=a;y1=b;assert(y1<TFT_HEIGHT);}}
 else if(command==0x2c){unsigned width=x1-x0+1;assert(n%2==0);
 for(size_t i=0;i<n;i+=2,pixel++){unsigned row=y0+pixel/width,col=x0+pixel%width;assert(row<=y1);pix[row][col]=(uint16_t)(p[i]*256u+p[i+1]);}}
 return 0;
}
static void reset(void *p,int x){(void)p;(void)x;}
static void delay(void*p,uint32_t x){(void)p;(void)x;}
static TftBus bus={0,write_data,reset,delay};
#include "save_store.h"
#include "rgb_led.h"
#include "audio_hpf.h"
#include "soft_limiter.h"
#include "spectrum.inc"

static GameApp app;
static uint8_t judged[8192];
static unsigned samples;
static int discard(void *ctx,uint8_t addr,const uint8_t *data,size_t size){return 0;}

#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif

API unsigned record_size(void){return sizeof(SaveData);}
API void record_save(SaveData *data){*data=save_capture(&app);}

API void boot(int track,int mode,int launch,const SaveData *data){
    game_app_init(&app,game_tracks[0].modes,judged);
    if(data){
        int valid=(data->settings&255)<=100 && abs(data->timing_ms)<=50;
        for(int i=0;i<SAVE_CHARTS;i++) valid &= data->speed[i]<=15;
        if(valid) save_apply(&app,data);
    }
    display_init(&bus);
    if(!launch) return;
    for(int i=0;i<3;i++) game_app_press(&app,GAME_KEY_START);
    for(int i=0;i<track;i++) game_app_press(&app,GAME_KEY_B);
    game_app_press(&app,GAME_KEY_START);
    for(int i=0;i<mode;i++) game_app_press(&app,GAME_KEY_B);
    app.autoplay=launch==2;
    game_app_press(&app,GAME_KEY_START);
}

API void audio(unsigned raw,int16_t *out,unsigned count){
    static int32_t prev,prev2,low;
    static unsigned mix;
    for(unsigned i=0;i<count;i++,samples++){
        if(samples%32==0){
            unsigned now=samples/16;
            int active=app.state==GAME_PLAY || app.state==GAME_CALIBRATION;
            uint8_t keys=(active?buttons_update_play:buttons_update)(app.buttons,raw,now);
            game_app_press(&app,game_app_filter_start(&app,keys,now));
        }
        int16_t a,b;
        game_app_sample(&app,&a,&b);
        int32_t sum=rg_mix_mono(a,b);
        int32_t filtered=audio_hpf300(&low,(sum+2*prev+prev2)/8);
        prev2=prev;
        prev=sum;
        unsigned target=app.limiter_off?0:128;
        if(mix<target) mix++;
        else if(mix>target) mix--;
        out[i]=soft_limit(filtered*(int)game_output_volume(&app)/100,mix);
    }
}

API int screen(uint16_t *rgb,uint8_t *oled,RgbLed *led){
    GameFrame f;
    game_frame(&f,&app);
    unsigned now=samples/16;
    display_frame(&bus,&f,now);
    if(f.state==GAME_PLAY && app.waiting_reveal && f.opening_ready && display_game_revealed())
        game_app_reveal_complete(&app);
    memcpy(rgb,pix,sizeof pix);
    unsigned scene=oled_scene_key(&f,0);
    memset(oled,0,1024);
    if(scene>=OLED_SCENE_TITLE && f.state==GAME_PLAY && !f.lesson){
        oled_play_title(oled,f.track);
        OledBus dummy={discard,0,0x3c};
        spectrum_send(&dummy,oled,spectrum_at(f.track,app.game.sample));
    }else if(scene>=OLED_SCENE_TITLE) oled_title_render(oled,(scene-OLED_SCENE_TITLE)/8,0,0);
    else if(scene==OLED_SCENE_READY) oled_prompt_render(oled,&f,0);
    else if(scene) oled_status_render(oled,&f,0);
    rgb_led_render(led,&f,f.state==GAME_PLAY?game_app_beat_led(&app):game_app_menu_beat_led(&app),now);
    return app.state;
}

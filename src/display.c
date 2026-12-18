#include "display.h"
#include "build_stamp.h"

#define RGB(r,g,b) ((uint16_t)((((r)&0xf8u)<<8)|(((g)&0xfcu)<<3)|((b)>>3)))
enum { PLAY_X=ALL_SONGS?0:12, PLAY_W=ALL_SONGS?220:212, LANE_W=ALL_SONGS?52:50, LANE_STEP=ALL_SONGS?56:54, KEY_Y=ALL_SONGS?215:211, KEY_H=ALL_SONGS?25:21 };
enum { HUD_X=ALL_SONGS?227:236, HUD_W=ALL_SONGS?88:72, HUD_CENTER=HUD_X+HUD_W/2, PROGRESS_Y=187 };
enum { COMBO_BAR_Y=91, COMBO_BAR_H=4 };
enum { CARD_X=14, CARD_W=174, CARD_FIRST_Y=58, CARD_STEP=27, CARD_H=24 };
enum { ITEM_X=66, ITEM_W=188, ITEM_H=17, PAUSE_ITEM_Y=84, PAUSE_ITEM_STEP=22,
       RESULT_ITEM_Y=165, RESULT_ITEM_STEP=21, HINT_Y=219 };
enum { OPTIONS_ENTRY_Y=CARD_FIRST_Y+GAME_MENU_OPTIONS*CARD_STEP, OPTIONS_ENTRY_H=21,
       AUTO_ROW_Y=50, AUTO_ROW_H=26, VOLUME_ROW_Y=83, VOLUME_ROW_H=26,
       TIMING_ROW_Y=116, TIMING_ROW_H=26, SPEED_ROW_Y=149, SPEED_ROW_H=26, BACK_ROW_Y=182 };
enum { WIPE_ROWS=14, WIPE_EDGE=2, GLOW_STEPS=8, NOTE_WIDTH=38, NOTE_CAP_WIDTH=12 };
enum { BEAM_HEIGHT=48, BEAM_TOP=HIT_LINE-LANE_TOP-BEAM_HEIGHT };
enum { ROW_EMPTY, ROW_HEAD, ROW_HEAD_CAP, ROW_HOLD, ROW_HELD, ROW_TAIL, ROW_CHORD };
static const uint16_t lane_color[4]={RGB(80,164,255),RGB(48,235,164),RGB(199,135,255),RGB(255,102,92)};
static const uint16_t lane_shade[4]={RGB(8,19,34),RGB(6,26,24),RGB(23,13,35),RGB(32,12,19)};
static const uint16_t bg=RGB(4,6,11), panel=RGB(23,34,55), track=RGB(35,49,73);
static const uint16_t white=RGB(245,249,255), muted=RGB(143,169,199);
static const uint16_t accent=RGB(84,228,199);

/* Each row is a five-bit mask, from top to bottom. */
static const uint8_t glyph[37][7]={
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},{14,17,17,15,1,1,14},
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{0,0,0,0,0,0,0}
};
static const uint8_t percent[7]={17,2,4,8,17,0,0};
static const uint8_t decimal[7]={0,0,0,0,0,6,6}, colon[7]={0,6,6,0,6,6,0};
static const uint8_t plus[7]={0,4,4,31,4,4,0}, minus[7]={0,0,0,31,0,0,0};
static const uint8_t slash[7]={1,1,2,4,8,16,16};
static const char *const song_modes[GAME_SONG_COUNT]={
    "EASY","HARD","EXPERT"
};
static const char *const song_titles[GAME_SONG_COUNT]={
    PORT_TEST_TITLE,PORT_TEST_TITLE,PORT_TEST_TITLE,PORT_TEST_TITLE,PORT_TEST_TITLE
};
static const uint8_t song_colors[GAME_SONG_COUNT]={0,2,0,2,3};

/* Reuse one staging buffer for transition stripes, dirty note runs and HUD fields. */
enum { PATCH_BYTES=TFT_WIDTH*(WIPE_ROWS+WIPE_EDGE)*2 };
static _Alignas(4) uint8_t patches[2][PATCH_BYTES];
static uint8_t *canvas;
static int clipFlight;
/* Account for CASET/PASET/RAMWR as well as the pixel payload. */
static unsigned wire_bytes, shed, repair_index, beam_cursor;
static uint32_t (*clock_now)(void);
static uint32_t due, last_beam[4], last_hud,last_progress;
void display_budget(uint32_t (*clock_ms)(void),uint32_t deadline,unsigned pressure){
    clock_now=clock_ms;due=deadline;shed=pressure;
}
static int room(unsigned bytes,unsigned ms){
    return wire_bytes+bytes<=(shed?10500u:14600u) &&
           (!clock_now || (int32_t)(due-clock_now())>=(int32_t)ms);
}
static int canvas_x, canvas_y, canvas_w, canvas_h, paint_failed;

static void begin_patch(int x,int y,int w,int h) {
    if(w<=0 || h<=0 || (unsigned)w*(unsigned)h>PATCH_BYTES/2u){
        paint_failed=1;canvas_x=canvas_y=0;canvas_h=1;canvas_w=0;return;
    }
    canvas_x=x;
    canvas_y=y;
    canvas_w=w;
    canvas_h=h;
}

static void send_patch(TftBus *tft) {
    int height=canvas_h;
    wire_bytes+=11u+2u*canvas_w*height;
    canvas_h=0;
    if(paint_failed)return;
    if(tft_ili9341_blit(tft,canvas_x,canvas_y,canvas_w,height,canvas))paint_failed=1;
    else canvas=canvas==patches[0]?patches[1]:patches[0];
}

static void fill(TftBus *tft,int x,int y,int w,int h,uint16_t color) {
    if (!canvas_h) {
        if(w>0 && h>0)wire_bytes+=11u+2u*w*h;
        if (tft_ili9341_fill(tft,x,y,w,h,color)) paint_failed=1;
        return;
    }
    int right=x+w, bottom=y+h;
    if(clipFlight){if(x<0)x=0;if(right>320)right=320;}
    if (x<canvas_x) x=canvas_x;
    if (right>canvas_x+canvas_w) right=canvas_x+canvas_w;
    if (y<canvas_y) y=canvas_y;
    if (bottom>canvas_y+canvas_h) bottom=canvas_y+canvas_h;
    if (right<=x) return;
    for (;y<bottom;y++) {
        uint8_t *pixel=&canvas[((y-canvas_y)*canvas_w+x-canvas_x)*2];
        for (int col=x;col<right;col++) {
            *pixel++=(uint8_t)(color>>8);
            *pixel++=(uint8_t)color;
        }
    }
}

static uint16_t color_mix(uint16_t base,uint16_t bright,unsigned amount) {
    unsigned rest=GLOW_STEPS-amount;
    unsigned r=((base>>11)*rest+(bright>>11)*amount)/GLOW_STEPS;
    unsigned g=(((base>>5)&63u)*rest+((bright>>5)&63u)*amount)/GLOW_STEPS;
    unsigned b=((base&31u)*rest+(bright&31u)*amount)/GLOW_STEPS;
    return (uint16_t)((r<<11)|(g<<5)|b);
}

static unsigned text_width(const char *s,unsigned scale) {
    unsigned width=0;
    while (*s++) width+=6u*scale;
    return width ? width-scale : 0u;
}

static void text(TftBus *tft,int x,int y,const char *s,int scale,uint16_t color) {
    if (canvas_h && (y>=canvas_y+canvas_h || y+7*scale<=canvas_y)) return;
    for (;*s;s++,x+=scale*6) {
        unsigned ch=(unsigned char)*s;
        unsigned index=ch>='0' && ch<='9' ? ch-'0' : ch>='A' && ch<='Z' ? ch-'A'+10u : 36u;
        const uint8_t *bits=ch=='%' ? percent : ch=='.' ? decimal : ch==':' ? colon : ch=='+' ? plus :
            ch=='-' ? minus : ch=='/' ? slash : glyph[index];
        for (int row=0;row<7;row++) {
            for (int col=0;col<5;) {
                if (!(bits[row] & (16u>>col))) { col++; continue; }
                int start=col++;
                while (col<5 && (bits[row] & (16u>>col))) col++;
                fill(tft,x+start*scale,y+row*scale,(col-start)*scale,scale,color);
            }
        }
    }
}

static void centered_at(TftBus *tft,int center,int y,const char *s,int scale,uint16_t color) {
    text(tft,center-(int)text_width(s,(unsigned)scale)/2,y,s,scale,color);
}

static void centered(TftBus *tft,int y,const char *s,int scale,uint16_t color) {
    centered_at(tft,TFT_WIDTH/2,y,s,scale,color);
}

static void digits(char *buffer,uint32_t value,unsigned count) {
    buffer[count]=0;
    for (unsigned i=count;i>0;i--) {
        buffer[i-1]=(char)('0'+value%10u);
        value/=10u;
    }
}

static void number(TftBus *tft,int x,int y,uint32_t value,unsigned count,int scale,uint16_t color) {
    char buffer[8];
    digits(buffer,value,count);
    text(tft,x,y,buffer,scale,color);
}

/* Cache one row per source glyph row. Reuse for 2x2 and 2x3 digits.
   Twelve columns include the inter-digit gap. Omit it on the last digit. */
static _Alignas(4) uint8_t glyph_rows[10][7][24];
static void draw_cached_digits(TftBus *t,int x,int y,const char *digits_in,int count,int stretch){
    int width=12*count-2;
    begin_patch(x,y,width,7*stretch);
    uint8_t *out=canvas;
    for(int r=0;r<7;r++)for(int v=0;v<stretch;v++){
        for(int i=0;i<count;i++){
            const uint8_t *row=glyph_rows[digits_in[i]-'0'][r];
            int bytes=(i+1==count)?20:24;
            for(int k=0;k<bytes;k+=4)
                __builtin_memcpy(__builtin_assume_aligned(out+k,4),__builtin_assume_aligned(row+k,4),4);
            out+=bytes;
        }
    }
    send_patch(t);
}

static void update_number(TftBus *tft,int x,int y,uint32_t value,uint32_t old,
                          unsigned count,int scale,int reset) {
    if (reset) {
        number(tft,x,y,value,count,scale,white);
        return;
    }
    if (value==old) return;
    char current[8], before[8];
    digits(current,value,count);
    digits(before,old,count);
    unsigned first=0;
    while (first<count && current[first]==before[first]) ++first;
    if (first==count) return;
    int left=x+(int)first*6*scale;
    if(scale==2){
        unsigned last=count;
        while(last>first+1 && current[last-1]==before[last-1])--last;
        draw_cached_digits(tft,left,y,current+first,(int)(last-first),2);
        return;
    }
    int width=(int)(count-first)*6*scale-scale;
    begin_patch(left,y,width,7*scale);
    fill(tft,left,y,width,7*scale,bg);
    text(tft,left,y,current+first,scale,white);
    send_patch(tft);
}

static void hold_rows(GameFrame *f,unsigned lane,int32_t head,int32_t tail,uint8_t body) {
    for (int32_t y=tail<0 ? 0 : tail;y<=head && y<LANE_HEIGHT;y++)
        f->rows[lane][y]=y==tail ? ROW_TAIL : body;
}

void game_frame(GameFrame *f,const GameApp *app) {
    const RgGame *g=&app->game;
    *f=(GameFrame){0};
    for (unsigned key=0;key<5;key++) f->keys|=(uint8_t)(app->buttons[key].stable<<key);
    f->state=(uint8_t)app->state;
    f->song=app->selected;
    f->focus_samples=app->menu_focus_samples;
    f->track=app->track;
    if(app->state==GAME_MENU){
        for(unsigned i=0;i<3;i++){
            unsigned n=app->songs[i]->chart_count,score=app->best_score[i];
            f->best_rank[i]=!n || score<80u*n ? '-' : score>=95u*n ? 'S' : score>=85u*n ? 'A':'B';
        }
    }
    if(app->state==GAME_RESULT){
        f->detail=app->result_detail;
        f->fast=app->fast;f->slow=app->slow;f->timed_hits=app->timed_hits;
        int divisor=app->timed_hits*(int)(RG_SAMPLE_RATE/1000);
        if(divisor)f->mean_ms=(int16_t)((app->timing_sum+(app->timing_sum<0?-divisor/2:divisor/2))/divisor);
    }
    if(app->state==GAME_CALIBRATION){
        f->cal_count=app->cal.count;
        f->cal_ready=app->cal.clock>=CAL_TARGET-CAL_PERIOD/2;
        f->cal_pulse=app->cal.clock>=CAL_FIRST && app->cal.clock%CAL_PERIOD<RG_SAMPLE_RATE/10 && app->cal.count<CAL_TAPS;
        f->cal_suggested=app->cal.suggested;
        f->cal_unstable=app->cal.unstable;
        f->cal_limited=app->cal.limited;
    }
    if(app->state==GAME_PLAY)f->restart_fade=app->restart_fade;
    if(app->tutorial && app->state==GAME_INTRO) f->lesson=1;
    f->speed=app->speed[app->selected];
    f->menu_cursor=app->menu_cursor;
    f->autoplay=(uint8_t)game_app_autoplay(app);
    f->run_id=app->run_id;
    f->volume=app->volume; f->limiter_off=app->limiter_off;
    f->timing_ms=app->timing_ms;
    f->attract=app->attract;
    f->failed=app->failed;
    f->note_count=app->songs[app->selected]->chart_count;
    f->stars=app->songs[app->selected]->stars;
    f->best=app->best_score[app->selected];
    f->intro_samples=app->intro_samples;
    f->celebrate_tier=app->celebrate_tier;
    f->celebrate_samples=app->celebrate_samples;
    f->splash_samples=app->splash_samples;
    f->opening_ready=(uint8_t)(app->state==GAME_INTRO ||
        (app->state==GAME_PLAY && (app->waiting_reveal ||
          app->intro_delay || game_app_count_in(app)
        )));
    if (app->state==GAME_MENU || app->state==GAME_OPTIONS || app->state==GAME_TITLE ||
        app->state==GAME_TRACK_SELECT || app->state==GAME_INTRO
        || app->state==GAME_CALIBRATION || app->state==GAME_SPLASH_BOOT || app->state==GAME_SPLASH_PROJECT
        ) return;
    if (app->tutorial) {
        f->opening_ready=app->waiting_reveal;
        f->lesson=1+g->sample/(10u*RG_SAMPLE_RATE);
        f->holding=g->hold_mask;
        f->target=f->holding;
        if (!f->holding && g->next_miss<g->song->chart_count) {
            const RgChart *next=g->song->chart+g->next_miss;
            if (next->start<10u*f->lesson*RG_SAMPLE_RATE)
                for (unsigned j=g->next_miss;j<g->song->chart_count && g->song->chart[j].start==next->start;j++)
                    f->target|=1u<<g->song->chart[j].lane;
        }
    }
    f->score=g->score; f->combo=g->combo;
    f->perfect=g->perfect; f->good=g->good; f->miss=g->miss;
    f->max_combo=g->max_combo;
    f->accuracy=game_app_accuracy(app);
    f->progress=(uint8_t)(g->sample*HUD_W/g->song->end_sample);
    if (app->state==GAME_RESULT
        || app->state==GAME_CELEBRATE
        ) {
        f->previous_best=app->result_previous_best;
        f->new_record=!f->failed && !f->autoplay && f->score>f->previous_best;
        f->full_combo=!f->failed && f->note_count && f->max_combo==f->note_count
            && !app->stray_input
            ;
        return;
    }
    f->ready=app->resume_samples!=0;
    if (f->opening_ready) {
        f->countdown=(uint8_t)game_app_count_in(app);
        if (!f->countdown) f->ready=1;
        else f->count_led=game_app_count_led(app);
    }
    if (app->tutorial) f->countdown=0;
    else if(f->opening_ready)return;
    if (g->sample<app->feedback_until) {
        f->feedback=app->feedback;
        const unsigned duration=RG_SAMPLE_RATE*300u/1000u;
        unsigned age=GAME_FEEDBACK_SAMPLES-(app->feedback_until-g->sample);
        if(age<duration){
            unsigned t=(duration-age)*255u/duration;
            f->judgement_light=(uint8_t)(t*t*(765u-2u*t)/65025u);
        }
        if (!f->autoplay && (f->feedback==FEEDBACK_PERFECT || f->feedback==FEEDBACK_GOOD))
            f->hit_offset=g->hit_offset;
        f->feedback_glow=(uint8_t)(((app->feedback_until-g->sample)*GLOW_STEPS+
                                     GAME_FEEDBACK_SAMPLES-1u)/GAME_FEEDBACK_SAMPLES);
    }
    if (g->sample<app->combo_pulse_until) {
        uint32_t remaining=app->combo_pulse_until-g->sample;
        f->combo_glow=(uint8_t)((remaining*GLOW_STEPS+GAME_COMBO_PULSE_SAMPLES-1u)/
                               GAME_COMBO_PULSE_SAMPLES);
    }
    for (unsigned lane=0;lane<4;lane++) {
        if (g->sample<app->hit_until[lane]) {
            f->hit_glow[lane]=(uint8_t)(((app->hit_until[lane]-g->sample)*GLOW_STEPS+
                                        GAME_HIT_GLOW_SAMPLES-1u)/GAME_HIT_GLOW_SAMPLES);
        }
    }
    for(unsigned i=0;i<4;i++){
        f->beam[i]=f->hit_glow[i];
        if(!f->autoplay && (f->keys&(1u<<i)) && f->beam[i]<5)f->beam[i]=5;
    }
    int32_t lookahead=(int32_t)game_app_lookahead(app);
    for (uint16_t i=g->next_miss;i<g->song->chart_count;i++) {
        const RgChart *note=&g->song->chart[i];
        int32_t delta=(int32_t)note->start-(int32_t)g->sample;
        delta+=(int32_t)app->pre_roll;
        if (delta>lookahead) break;
        if (g->judged[i] || note->lane>3) continue;
        int32_t center=HIT_LINE-LANE_TOP-delta*(HIT_LINE-LANE_TOP)/lookahead;
        unsigned length=rg_hold_length(g->song,note);
        if (length) {
            int32_t tail=HIT_LINE-LANE_TOP-(delta+(int32_t)length)*(HIT_LINE-LANE_TOP)/lookahead;
            hold_rows(f,note->lane,center,tail,ROW_HOLD);
        }
        /* Sorted chart starts stay paired even after one key has been hit. */
        int chord=(i && g->song->chart[i-1].start==note->start) ||
            (i+1<g->song->chart_count && g->song->chart[i+1].start==note->start);
        for (int32_t row=0;row<7;row++) {
            int32_t y=center-3+row;
            if (y>=0 && y<LANE_HEIGHT) f->rows[note->lane][y]=(uint8_t)(chord ? ROW_CHORD : row<2 ? ROW_HEAD_CAP : ROW_HEAD);
        }
    }
    for (unsigned lane=0;lane<4;lane++) {
        if (!(g->hold_mask&(1u<<lane))) continue;
        int32_t delta=(int32_t)g->hold_end[lane]-(int32_t)g->sample;
        int32_t tail=HIT_LINE-LANE_TOP-delta*(HIT_LINE-LANE_TOP)/lookahead;
        hold_rows(f,lane,HIT_LINE-LANE_TOP,tail,ROW_HELD);
    }
}

static GameFrame previous, arrival;
static int wipe_offset, wipe_up, title_exit;
static int nav_wipe, nav_reverse;
static int play_reveal;
static int intro_row, intro_initial;
static unsigned intro_phase;
static uint32_t scene_started;
static unsigned last_phase;
static const char *const keys[]={"A","B","C","D"};

/* One stage at a time. Each group keeps its text and backing together. */
static int motionTick, motionSign, motionEntering;
static void group_at(int delay,int side){
    if(!clipFlight)return;
    int q=motionTick-delay;
    if(q<0)q=0;
    if(q>6)q=6;
    canvas_x=motionSign*side*(q*q*320/36);
}

static void draw_lanes(TftBus *tft) {
    for (int lane=0;lane<4;lane++) {
        int x=PLAY_X+lane*LANE_STEP;
        fill(tft,x,LANE_TOP,LANE_W,LANE_HEIGHT,lane_shade[lane]);
        fill(tft,x,HIT_LINE,LANE_W,2,white);
    }
}

enum { KEY_FACE_H=KEY_H-5 };
/* Immutable after init. DMA may read a face while the next patch is composed. */
static _Alignas(4) uint8_t key_face[4][2][LANE_W*KEY_FACE_H*2];
static uint8_t beam_lut[GLOW_STEPS+1][BEAM_HEIGHT];
static void init_hud_cache(TftBus *t){
    for(unsigned d=0;d<10;d++)for(int y=0;y<7;y++)
        for(int x=0;x<12;x++){
            uint16_t c=(x<10 && (glyph[d][y]&(16u>>(x/2))))?white:bg;
            glyph_rows[d][y][2*x]=(uint8_t)(c>>8);
            glyph_rows[d][y][2*x+1]=(uint8_t)c;
        }
    for(int lane=0;lane<4;lane++)for(int held=0;held<=1;held++){
        begin_patch(0,2,LANE_W,KEY_FACE_H);
        fill(t,0,2,LANE_W,KEY_FACE_H,held?white:lane_color[lane]);
        text(t,(LANE_W-10)/2,(KEY_H-14)/2,keys[lane],2,bg);
        for(unsigned i=0;i<sizeof key_face[0][0];i++)key_face[lane][held][i]=canvas[i];
    }
    canvas_h=0;
    for(unsigned k=0;k<=GLOW_STEPS;k++)for(unsigned y=0;y<BEAM_HEIGHT;y++)
        beam_lut[k][y]=(uint8_t)((k*(y+1)+BEAM_HEIGHT-1u)/BEAM_HEIGHT);
}

static void init_lane_cache(TftBus *tft);
void display_init(TftBus *tft) {
    canvas=patches[0];
    init_lane_cache(tft);
    init_hud_cache(tft);
    (void)tft_ili9341_init(tft);
    fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,bg);
    wipe_offset=TFT_HEIGHT;
    arrival.state=UINT8_MAX;
    canvas_h=0;
}

static void speed_bar(TftBus *tft,unsigned speed,int x,int y) {
    text(tft,x,y-12,"SCROLL SPEED",1,muted);
    for (int i=0;i<(int)GAME_SPEED_LEVELS;i++)
        fill(tft,x+i*5,y,4,7,(unsigned)i<speed ? accent : track);
    fill(tft,x+83,y,11,7,panel);
    number(tft,x+83,y,speed,speed>=10u?2u:1u,1,white);
}

static void track_selected(TftBus *tft,unsigned song,int y,int active) {
    uint16_t color=lane_color[song_colors[song]];
    fill(tft,CARD_X,y,4,CARD_H,panel);
    fill(tft,CARD_X,y,active ? 4 : 2,CARD_H,color);
    if (!active) {
        fill(tft,CARD_X+4,y,CARD_W-4,2,panel);
        fill(tft,125,y+13,47,7,panel);
        return;
    }
    text(tft,125,y+13,"SELECTED",1,color);
}

static void track_card(TftBus *tft,unsigned song,int y,int active) {
    fill(tft,CARD_X,y,CARD_W,CARD_H,panel);
    text(tft,27,y+4,song_titles[song],1,white);
    text(tft,27,y+14,song_modes[song],1,lane_color[song_colors[song]]);
    track_selected(tft,song,y,active);
}

static void options_entry(TftBus *tft,int selected) {
    fill(tft,CARD_X,OPTIONS_ENTRY_Y,CARD_W,OPTIONS_ENTRY_H,selected ? track : panel);
    if (selected) fill(tft,CARD_X,OPTIONS_ENTRY_Y,3,OPTIONS_ENTRY_H,accent);
    text(tft,27,OPTIONS_ENTRY_Y+9,"OPTIONS",1,selected ? accent : white);
}


static const char *pack_title(const GameFrame *f) {
    return game_tracks[f->track].title;
}

static const char *pack_author(const GameFrame *f,unsigned line) {
    return line ? game_tracks[f->track].author2 : game_tracks[f->track].author;
}

static void difficulty_rating(TftBus *tft,const GameFrame *f) {
    static const uint8_t star[]={4,21,31,14,10};
    fill(tft,204,116,96,44,panel);
    text(tft,208,118,"RATING",1,muted);
    text(tft,270,118,"/10",1,muted);
    number(tft,f->stars>=10 ? 258 : 264,118,f->stars,f->stars>=10 ? 2 : 1,1,accent);
    for (int i=0;i<10;i++)
        for (int row=0;row<5;row++)
            for (int col=0;col<5;col++)
                if (star[row]&(16u>>col))
                    fill(tft,208+i*8+col,131+row,1,1,i<f->stars ? accent : muted);
    text(tft,208,143,pack_author(f,0),1,white);
    text(tft,208,152,pack_author(f,1),1,white);
}

enum { PACK_LEFT=8, PACK_LIST_W=140, PACK_RIGHT=156, PACK_INFO_W=156,
       PACK_FIRST_Y=48, PACK_ROW_STEP=ALL_SONGS?48:36, PACK_ROW_H=ALL_SONGS?44:32, PACK_OPTION_Y=194 };
static void action_hint(TftBus *tft,const GameFrame *f,unsigned changed);
static void update_action_choice(TftBus *tft,const GameFrame *f);

static void pack_row(TftBus *tft,const GameFrame *f,unsigned row) {
    int active=row==f->menu_cursor;
    int utility=row>=GAME_MENU_OPTIONS;
    int x=row==GAME_MENU_BACK ? PACK_LEFT+81 : PACK_LEFT;
    int w=utility ? (row==GAME_MENU_BACK ? 59 : 77) : PACK_LIST_W;
    int y=utility ? PACK_OPTION_Y : PACK_FIRST_Y+PACK_ROW_STEP*(int)row;
    int h=utility ? 20 : PACK_ROW_H;
    uint16_t color=utility ? accent : lane_color[row];
    fill(tft,x,y,w,h,active ? track : panel);
    if (active) {
        fill(tft,x,y,3,h,color);
        fill(tft,x+w-14,y+h/2-2,5,5,color);
    }
    text(tft,x+11,y+(utility ? 7 : (PACK_ROW_H-14)/2),
         row==GAME_MENU_BACK ? "BACK" : utility ? "OPTIONS" : song_modes[row],
         utility ? 1 : 2,active ? color : white);
}

static void pack_information(TftBus *tft,const GameFrame *f) {
    static const uint8_t star[]={4,21,31,14,10};
    fill(tft,PACK_RIGHT,PACK_FIRST_Y,PACK_INFO_W,166,panel);
    text(tft,168,58,"NOTES",1,muted);
    text(tft,247,58,"RATING",1,muted);
    number(tft,168,70,f->note_count,f->note_count>=1000 ? 4 :
           f->note_count>=100 ? 3 : 2,2,white);
    int digits=f->stars==10 ? 2 : 1;
    number(tft,247,70,f->stars,digits,2,accent);
    text(tft,247+digits*12,70,"/10",2,muted);
    for (int i=0;i<10;i++)
        for (int row=0;row<5;row++)
            for (int col=0;col<5;col++)
                if (star[row]&(16u>>col))
                    fill(tft,168+i*14+col*2,99+row*2,2,2,i<f->stars ? accent : track);
    fill(tft,168,117,132,1,track);
    text(tft,168,126,"SCROLL SPEED",1,muted);
    for (int i=0;i<(int)GAME_SPEED_LEVELS;i++)
        fill(tft,168+i*7,139,5,7,(unsigned)i<f->speed ? accent : track);
    number(tft,284,135,f->speed,f->speed>=10u ? 2u : 1u,2,white);
    if (pack_author(f,0)[0]) {
        text(tft,168,158,"COMPOSER",1,muted);
        text(tft,168,171,pack_author(f,0),1,white);
        text(tft,168,182,pack_author(f,1),1,white);
    }
    text(tft,168,201,f->autoplay ? "AUTO ON" : "AUTO OFF",1,f->autoplay ? accent : muted);
    text(tft,221,201,"BEST",1,muted);
    number(tft,250,201,f->best,7,1,white);
}

static void pack_menu(TftBus *tft,const GameFrame *f) {
    const char *title=pack_title(f);
    int scale=text_width(title,2)>304 ? 1 : 2;
    centered(tft,13,title,scale,white);
    text(tft,8,36,"DIFFICULTY",1,muted);
    text(tft,156,36,"TRACK INFO",1,muted);
    for (unsigned row=0;row<=GAME_MENU_BACK;row++) pack_row(tft,f,row);
    pack_information(tft,f);
}

static void update_pack_menu(TftBus *tft,const GameFrame *f) {
    if (f->menu_cursor!=previous.menu_cursor) {
        pack_row(tft,f,previous.menu_cursor);
        pack_row(tft,f,f->menu_cursor);
        if ((f->menu_cursor<GAME_MENU_OPTIONS)!=(previous.menu_cursor<GAME_MENU_OPTIONS))
            update_action_choice(tft,f);
    }
    if (f->song!=previous.song || f->speed!=previous.speed) {
        for (int y=PACK_FIRST_Y;y<156;y+=WIPE_ROWS) {
            int h=156-y<WIPE_ROWS ? 156-y : WIPE_ROWS;
            begin_patch(PACK_RIGHT,y,PACK_INFO_W,h);
            pack_information(tft,f);
            send_patch(tft);
        }
        begin_patch(PACK_RIGHT,196,PACK_INFO_W,18);
        pack_information(tft,f);
        send_patch(tft);
    }
    if (f->keys!=previous.keys) action_hint(tft,f,f->keys^previous.keys);
}

static void catalog_row(TftBus *tft,unsigned row,unsigned selected) {
    int y=43+(int)row*23;
    int focused=row==selected;
    const char *title=game_tracks[row].title;
    fill(tft,12,y,296,20,focused ? track : panel);
    if (focused) fill(tft,12,y,3,20,accent);
    int scale=text_width(title,2)>268 ? 1 : 2;
    text(tft,23,y+(scale==2 ? 3 : 6),title,scale,focused ? accent : white);
}

static void pack_song_picker(TftBus *tft,const GameFrame *f) {
    centered(tft,17,"TRACK SELECT",2,muted);
    for (unsigned i=0;i<GAME_TRACK_COUNT;i++) catalog_row(tft,i,f->track);
    text(tft,16,219,"A UP  B DOWN  C BACK",1,muted);
    text(tft,217,219,"START SELECT",1,accent);
}

static void track_details(TftBus *tft,const GameFrame *f) {
    fill(tft,208,103,86,11,panel);
    number(tft,208,105,f->note_count,f->note_count>999u ? 4 : 3,1,white);
    text(tft,238,105,"NOTES",1,muted);
    difficulty_rating(tft,f);
}

static void menu(TftBus *tft,const GameFrame *f) {
    pack_menu(tft,f);
    return;
    centered(tft,15,"TUNE",4,white);
    centered(tft,48,"4 KEY",1,accent);
    int track_focused=f->menu_cursor!=GAME_MENU_OPTIONS;
    for (unsigned song=0;song<GAME_MENU_OPTIONS;++song)
        track_card(tft,song,CARD_FIRST_Y+(int)song*CARD_STEP,track_focused && f->song==song);
    fill(tft,198,CARD_FIRST_Y,108,OPTIONS_ENTRY_Y-CARD_FIRST_Y-5,panel);
    speed_bar(tft,f->speed,208,92);
    track_details(tft,f);
    options_entry(tft,!track_focused);
    fill(tft,198,OPTIONS_ENTRY_Y,108,OPTIONS_ENTRY_H,panel);
    text(tft,208,OPTIONS_ENTRY_Y+9,f->autoplay ? "AUTO ON" : "AUTO OFF",1,
         f->autoplay ? accent : muted);
}

static void menu_item(TftBus *tft,int y,const char *label,int selected) {
    fill(tft,ITEM_X,y,ITEM_W,ITEM_H,selected ? track : panel);
    if (selected) fill(tft,ITEM_X,y,3,ITEM_H,accent);
    centered(tft,y+5,label,1,selected ? accent : white);
}

static void update_menu_item(TftBus *tft,int y,const char *label,int selected) {
    begin_patch(ITEM_X,y,ITEM_W,ITEM_H);
    menu_item(tft,y,label,selected);
    send_patch(tft);
}

static int pause_item_y(unsigned row) { return PAUSE_ITEM_Y+PAUSE_ITEM_STEP*(int)row; }
static int result_item_y(unsigned row) { return RESULT_ITEM_Y+RESULT_ITEM_STEP*(int)row; }

static void autoplay_row(TftBus *tft,const GameFrame *f) {
    int selected=f->menu_cursor==OPTION_AUTOPLAY;
    fill(tft,ITEM_X,AUTO_ROW_Y,ITEM_W,AUTO_ROW_H,selected ? track : panel);
    if (selected) fill(tft,ITEM_X,AUTO_ROW_Y,3,AUTO_ROW_H,accent);
    text(tft,ITEM_X+13,AUTO_ROW_Y+6,"AUTO PLAY",2,white);
    text(tft,ITEM_X+ITEM_W-53,AUTO_ROW_Y+6,f->autoplay ? "ON" : "OFF",2,
         f->autoplay ? accent : muted);
}

static void volume_row(TftBus *tft,const GameFrame *f) {
    int selected=f->menu_cursor==OPTION_VOLUME;
    fill(tft,ITEM_X,VOLUME_ROW_Y,ITEM_W,VOLUME_ROW_H,selected ? track : panel);
    if (selected) fill(tft,ITEM_X,VOLUME_ROW_Y,3,VOLUME_ROW_H,accent);
    text(tft,ITEM_X+13,VOLUME_ROW_Y+6,"VOLUME",2,white);
    char level[5];
    digits(level,f->volume,3);
    level[3]='%';
    level[4]=0;
    const char *label=level;
    while (*label=='0' && label<level+2) ++label;
    text(tft,ITEM_X+ITEM_W-11-(int)text_width(label,2),VOLUME_ROW_Y+6,label,2,accent);
    for (unsigned segment=0;segment<GAME_VOLUME_LIMIT/GAME_VOLUME_STEP;segment++)
        fill(tft,ITEM_X+13+(int)segment*11,VOLUME_ROW_Y+22,8,2,
             segment<f->volume/GAME_VOLUME_STEP ? accent : muted);
}

static void timing_row(TftBus *tft,const GameFrame *f) {
    int selected=f->menu_cursor==OPTION_TIMING;
    fill(tft,ITEM_X,TIMING_ROW_Y,ITEM_W,TIMING_ROW_H,selected ? track : panel);
    if (selected) fill(tft,ITEM_X,TIMING_ROW_Y,3,TIMING_ROW_H,accent);
    text(tft,ITEM_X+13,TIMING_ROW_Y+6,"OFFSET",2,white);
    int ms=f->timing_ms;
    char value[]="+00MS";
    value[0]=ms<0 ? '-' : '+';
    digits(value+1,(unsigned)(ms<0 ? -ms : ms),2);
    value[3]='M';
    const char *label=value;
    if (value[1]=='0') {
        value[1]=value[0];
        label=ms ? value+1 : value+2;
    }
    text(tft,ITEM_X+ITEM_W-11-(int)text_width(label,2),TIMING_ROW_Y+6,label,2,accent);
}

static void scroll_speed_row(TftBus *tft,const GameFrame *f) {
    int selected=f->menu_cursor==OPTION_SPEED;
    fill(tft,ITEM_X,SPEED_ROW_Y,ITEM_W,SPEED_ROW_H,selected ? track : panel);
    if (selected) fill(tft,ITEM_X,SPEED_ROW_Y,3,SPEED_ROW_H,accent);
    text(tft,ITEM_X+13,SPEED_ROW_Y+4,"SCROLL SPEED",1,white);
    char level[]="01/15"; digits(level,f->speed,2); level[2]='/';
    const char *value=level+(f->speed<10u);
    text(tft,ITEM_X+ITEM_W-11-(int)text_width(value,2),SPEED_ROW_Y+5,value,2,accent);
    for (unsigned i=0;i<GAME_SPEED_LEVELS;i++)
        fill(tft,ITEM_X+13+(int)i*10,SPEED_ROW_Y+17,8,4,i<f->speed ? accent : muted);
}

static void options(TftBus *tft,const GameFrame *f) {
    for (int i=0;i<5;i++) {
        int y=AUTO_ROW_Y+i*33, h=i==4?ITEM_H:AUTO_ROW_H;
        fill(tft,ITEM_X+2,y+3,ITEM_W,h,RGB(0,0,0));
        fill(tft,ITEM_X,y-1,ITEM_W,1,RGB(54,67,89));
    }
    centered(tft,22,"OPTIONS",3,white);
    autoplay_row(tft,f);
    volume_row(tft,f);
    timing_row(tft,f);
    scroll_speed_row(tft,f);
    menu_item(tft,BACK_ROW_Y,"BACK",f->menu_cursor==OPTION_BACK);
}

static void pause_panel(TftBus *tft,const GameFrame *f) {
    fill(tft,52,40,216,144,panel);
    fill(tft,52,40,216,2,accent);
    centered(tft,53,"PAUSED",3,white);
    menu_item(tft,pause_item_y(0),"RESUME",f->menu_cursor==0);
    menu_item(tft,pause_item_y(1),"RETRY",f->menu_cursor==1);
    menu_item(tft,pause_item_y(2),"TRACK SELECT",f->menu_cursor==2);
    speed_bar(tft,f->speed,116,165);
    fill(tft,0,KEY_Y-2,TFT_WIDTH,TFT_HEIGHT-KEY_Y+2,bg);
}

static void result(TftBus *tft,const GameFrame *f) {
    uint16_t acc=f->accuracy;
    char rank[2]={acc>=950u ? 'S' : acc>=850u ? 'A' : acc>=700u ? 'B' : acc>=500u ? 'C' : 'D',0};
    char percent_label[7];
    digits(percent_label,acc/10u,3);
    percent_label[3]='.';
    percent_label[4]=(char)('0'+acc%10u);
    percent_label[5]='%'; percent_label[6]=0;
    centered(tft,14,"RESULT",3,white);
    if (f->autoplay) centered(tft,38,f->attract ? "DEMO PLAY" : "AUTO PLAY",1,accent);
    fill(tft,14,49,92,101,lane_shade[song_colors[f->song]]);
    text(tft,25,57,"RANK",1,muted);
    if (f->failed) centered_at(tft,60,88,"FAIL",3,lane_color[3]);
    else centered_at(tft,60,72,rank,6,lane_color[song_colors[f->song]]);
    const char *accuracy=percent_label;
    while (*accuracy=='0' && accuracy[1]!='.') accuracy++;
    centered_at(tft,60,124,accuracy,2,white);
    fill(tft,114,49,192,101,panel);
    text(tft,125,61,"SCORE",1,muted); number(tft,177,57,f->score,7,2,white);
    text(tft,125,82,"MAX COMBO",1,muted); number(tft,219,82,f->max_combo,5,1,white);
    text(tft,125,99,"BEST SCORE",1,muted); number(tft,219,99,f->best,7,1,white);
    if (!f->autoplay && !f->failed) {
        int32_t delta=(int32_t)f->score-(int32_t)f->previous_best;
        uint16_t color=delta>0 ? accent : delta<0 ? lane_color[3] : muted;
        text(tft,125,112,"VS PREVIOUS",1,muted);
        text(tft,213,112,delta<0 ? "-" : "+",1,color);
        number(tft,219,112,(uint32_t)(delta<0 ? -delta : delta),7,1,color);
    }
    text(tft,125,125,"P",1,accent); number(tft,137,125,f->perfect,4,1,white);
    text(tft,184,125,"G",1,lane_color[2]); number(tft,196,125,f->good,4,1,white);
    text(tft,243,125,"M",1,lane_color[3]); number(tft,255,125,f->miss,4,1,white);
    if (f->new_record)
        centered_at(tft,f->full_combo ? 112 : 160,153,"NEW RECORD",1,lane_color[2]);
    if (f->full_combo)
        centered_at(tft,f->new_record ? 208 : 160,153,
            f->perfect==f->note_count ? "ALL PERFECT" : "FULL COMBO",1,accent);
    menu_item(tft,result_item_y(0),"MUSIC SELECT",1);
}

static void action_hint(TftBus *tft,const GameFrame *f,unsigned changed) {
    int results=f->state==GAME_RESULT;
    int options=f->state==GAME_OPTIONS;
    int track_focused=f->state==GAME_MENU && f->menu_cursor<GAME_MENU_OPTIONS;
    int toggle=options && f->menu_cursor==OPTION_AUTOPLAY;
    int volume=options && f->menu_cursor==OPTION_VOLUME;
    int timing=options && f->menu_cursor==OPTION_TIMING;
    int speed=options && f->menu_cursor==OPTION_SPEED;
    uint16_t up=f->keys&GAME_KEY_A ? white : lane_color[0];
    uint16_t down=f->keys&GAME_KEY_B ? white : lane_color[1];
    uint16_t left=f->keys&GAME_KEY_C ? white : lane_color[2];
    uint16_t right=f->keys&GAME_KEY_D ? white : lane_color[3];
    uint16_t start=f->keys&GAME_KEY_START ? white : accent;
    if (results) {
        if (changed&GAME_KEY_START) text(tft,124,HINT_Y,"START SELECT",1,start);
        return;
    }
    if (changed&GAME_KEY_A) text(tft,results ? 72 : 16,HINT_Y,"A UP",1,up);
    if (changed&GAME_KEY_B) text(tft,results ? 107 : 53,HINT_Y,"B DOWN",1,down);
    if (track_focused || toggle || volume || timing || speed || f->state==GAME_PAUSE) {
        if (changed&GAME_KEY_C) text(tft,99,HINT_Y,timing ? "C -1MS" : toggle ? "C OFF" : volume ? "C LESS" : speed ? "C SLOW" : "C LEFT",1,left);
        if (changed&GAME_KEY_D) text(tft,145,HINT_Y,timing ? "D +1MS" : toggle ? "D ON" : volume ? "D MORE" : speed ? "D FAST" : "D RIGHT",1,right);
    }
    if (!volume && !speed && (changed&GAME_KEY_START))
        text(tft,results ? 175 : 233,HINT_Y,
             timing ? "START RESET" : track_focused ? "START PLAY" : toggle ? "START TOGGLE" : "START SELECT",1,start);
}

static void update_action_choice(TftBus *tft,const GameFrame *f) {
    fill(tft,99,HINT_Y,87,7,bg);
    fill(tft,233,HINT_Y,71,7,bg);
    action_hint(tft,f,GAME_KEY_C|GAME_KEY_D|GAME_KEY_START);
}

static void idle_glow(TftBus *tft,const GameFrame *f,unsigned phase) {
    if (f->state==GAME_MENU) return;
    unsigned pulse=phase<=GLOW_STEPS ? phase : 2*GLOW_STEPS-phase;
    uint16_t glow=color_mix(track,accent,pulse);
    if (f->state==GAME_MENU && f->menu_cursor==GAME_MENU_OPTIONS) {
        fill(tft,CARD_X,OPTIONS_ENTRY_Y,3,OPTIONS_ENTRY_H,glow);
    } else if (f->state==GAME_MENU) {
        int y=CARD_FIRST_Y+(int)f->song*CARD_STEP;
        uint16_t color=lane_color[song_colors[f->song]];
        int spark=CARD_X+9+(int)phase*10;
        fill(tft,CARD_X+4,y,CARD_W-4,2,color_mix(panel,color,pulse));
        fill(tft,spark,y,8,2,color_mix(color,white,5));
    } else {
        int y=result_item_y(f->menu_cursor), h=ITEM_H;
        if (f->state==GAME_PAUSE) y=pause_item_y(f->menu_cursor);
        else if (f->state==GAME_OPTIONS) {
            if (f->menu_cursor==OPTION_AUTOPLAY) { y=AUTO_ROW_Y; h=AUTO_ROW_H; }
            else if (f->menu_cursor==OPTION_VOLUME) { y=VOLUME_ROW_Y; h=VOLUME_ROW_H; }
            else if (f->menu_cursor==OPTION_TIMING) { y=TIMING_ROW_Y; h=TIMING_ROW_H; }
            else if (f->menu_cursor==OPTION_SPEED) { y=SPEED_ROW_Y; h=SPEED_ROW_H; }
            else y=BACK_ROW_Y;
        }
        fill(tft,ITEM_X,y,3,h,glow);
        if (f->state!=GAME_OPTIONS || (f->menu_cursor!=OPTION_VOLUME && f->menu_cursor!=OPTION_TIMING
            && f->menu_cursor!=OPTION_SPEED
            ))
            fill(tft,ITEM_X+ITEM_W-11,y+h/2-1,6,3,glow);
        if (f->state==GAME_RESULT) {
            uint16_t rank_glow=color_mix(lane_shade[song_colors[f->song]],lane_color[song_colors[f->song]],pulse);
            fill(tft,14,49,92,2,rank_glow);
            fill(tft,87,64,7,1,rank_glow);
            fill(tft,90,61,1,7,rank_glow);
            if (f->new_record)
                fill(tft,f->full_combo ? 83 : 131,161,58,1,color_mix(bg,lane_color[2],pulse));
            if (f->full_combo)
                fill(tft,f->new_record ? 179 : 131,161,58,1,color_mix(bg,accent,pulse));
        }
    }
    fill(tft,f->state==GAME_RESULT ? 124 : 233,230,71,2,glow);
}

static void play_chrome(TftBus *tft,const GameFrame *f) {
    (void)f;
    draw_lanes(tft);
    group_at(2,-motionSign);
    fill(tft,ALL_SONGS?221:229,0,2,240,track);
    fill(tft,221,0,2,51,RGB(255,30,128));
    fill(tft,HUD_X,51,HUD_W,1,track);
    fill(tft,HUD_X,101,HUD_W,1,track);
    fill(tft,HUD_X,206,HUD_W,1,track);
    text(tft,HUD_X,ALL_SONGS?5:17,"SCORE",ALL_SONGS?2:1,ALL_SONGS?accent:muted);
    text(tft,HUD_X,ALL_SONGS?55:62,"COMBO",ALL_SONGS?2:1,ALL_SONGS?white:muted);
    text(tft,HUD_X,174,"PROGRESS",1,muted);
    fill(tft,HUD_X,PROGRESS_Y,HUD_W,3,track);
    if(f->attract){
        centered_at(tft,HUD_CENTER,216,"EASY",2,accent);
        return;
    }
    text(tft,HUD_X,213,"START  STOP",1,muted);
    text(tft,HUD_X,226,"HOLD 2S RETRY",1,muted);
}

static unsigned beam_level(const GameFrame *f,int lane,int y) {
    if (y<BEAM_TOP || y>=HIT_LINE-LANE_TOP) return 0;
    unsigned strength=f->beam[lane];
    return beam_lut[strength>GLOW_STEPS?GLOW_STEPS:strength][y-BEAM_TOP];
}

static int dirty_note_row(const GameFrame *f,int lane,int y,int reset) {
    if (y==HIT_LINE-LANE_TOP || y==HIT_LINE-LANE_TOP+1) return 0;
    unsigned row=f->rows[lane][y];
    if(reset)return row || beam_level(f,lane,y);
    if(row!=previous.rows[lane][y])return 1;
    /* The main pass freezes beams. Skip the two gradients on stable rows. */
    if(f->beam[lane]==previous.beam[lane] || y<BEAM_TOP ||
       row==ROW_HEAD || row==ROW_HEAD_CAP || row==ROW_CHORD)return 0;
    unsigned a=beam_level(f,lane,y),b=beam_level(&previous,lane,y);
    return row==ROW_EMPTY ? a!=b : a/2!=b/2;
}

static int note_patch_width(const GameFrame *f,int lane,int y,int reset) {
    if (reset || beam_level(f,lane,y)/2!=beam_level(&previous,lane,y)/2) return NOTE_WIDTH;
    unsigned row=f->rows[lane][y], old=previous.rows[lane][y];
    int head=row==ROW_HEAD || row==ROW_HEAD_CAP;
    if (row==ROW_CHORD || old==ROW_CHORD) return NOTE_WIDTH;
    int old_head=old==ROW_HEAD || old==ROW_HEAD_CAP;
    return head==old_head ? NOTE_CAP_WIDTH : NOTE_WIDTH;
}

static unsigned accent_offset(unsigned elapsed,unsigned span);
static unsigned demo_edge, demo_hidden;
static unsigned prompt_hidden(unsigned ms) {
    return ms%1300u>=900u;
}
static void demo_borders(TftBus *tft) {
    fill(tft,93,107,134,2,RGB(0,245,246));
    fill(tft,93,131,134,2,RGB(251,23,112));
    fill(tft,93+demo_edge,107,22,2,white);
    fill(tft,205-demo_edge,131,22,2,white);
}
/* Paint into the same clipped patch as the moving notes, never over the HUD. */
static void demo_prompt(TftBus *tft) {
    if(canvas_y>=133 || canvas_y+canvas_h<=107)return;
    fill(tft,93,107,134,26,RGB(16,12,42));
    demo_borders(tft);
    centered(tft,113,"PRESS START",2,white);
}

/* Empty lanes have 9 glow levels. Heads/chords are opaque. Hold
   centres replace the beam, so only five outer shades are distinct. */
enum { ROW_VARIANTS=27 };
_Static_assert(GLOW_STEPS==8 && NOTE_WIDTH%2==0 && NOTE_CAP_WIDTH%2==0,"row layout");
static _Alignas(4) uint8_t lane_cache[4][ROW_VARIANTS][NOTE_WIDTH*2];
static unsigned row_key(unsigned row,unsigned level){
    if(row==ROW_EMPTY)return level;
    if(row==ROW_HEAD)return 9;
    if(row==ROW_HEAD_CAP)return 10;
    if(row==ROW_CHORD)return 11;
    return 12+(row-ROW_HOLD)*5+level/2;
}
static void paint_note_row(TftBus *tft,int lane,int x,int y,unsigned row,unsigned beam){
    int cap_x=x+(NOTE_WIDTH-NOTE_CAP_WIDTH)/2;
    int left=x,width=NOTE_WIDTH;
    int head=row==ROW_HEAD || row==ROW_HEAD_CAP;
    if (row==ROW_CHORD) {
        /* Twin dark bars distinguish chords from the amber third lane. */
        fill(tft,x,LANE_TOP+y,NOTE_WIDTH,1,RGB(255,241,32));
        fill(tft,cap_x+1,LANE_TOP+y,3,1,RGB(67,39,6));
        fill(tft,cap_x+8,LANE_TOP+y,3,1,RGB(67,39,6));
        return;
    }
    fill(tft,left,LANE_TOP+y,width,1,head ? lane_color[lane] :
         color_mix(lane_shade[lane],lane_color[lane],beam/2u));
    if (beam && !head)
        fill(tft,cap_x,LANE_TOP+y,NOTE_CAP_WIDTH,1,
             color_mix(lane_shade[lane],lane_color[lane],beam));
    if (row>=ROW_HOLD || row==ROW_HEAD_CAP) {
        uint16_t color=row==ROW_HEAD_CAP || row==ROW_TAIL ? white :
            color_mix(lane_shade[lane],lane_color[lane],row==ROW_HELD ? 8 : 5);
        fill(tft,cap_x,LANE_TOP+y,NOTE_CAP_WIDTH,1,color);
    }
}
static void init_lane_cache(TftBus *tft){
    for(int lane=0;lane<4;lane++){
        for(unsigned row=ROW_EMPTY;row<=ROW_CHORD;row++){
            for(unsigned level=0;level<=GLOW_STEPS;level++){
                begin_patch(0,LANE_TOP,NOTE_WIDTH,1);
                paint_note_row(tft,lane,0,0,row,level);
                uint8_t *dst=lane_cache[lane][row_key(row,level)];
                for(unsigned n=0;n<NOTE_WIDTH*2;n++)dst[n]=canvas[n];
            }
        }
    }
    canvas_h=0;
}
static void note_region(TftBus *tft,const GameFrame *f,int reset,int first,int limit) {
    int from=reset && canvas_y>LANE_TOP ? canvas_y-LANE_TOP : 0;
    int to=reset && canvas_y+canvas_h<LANE_TOP+LANE_HEIGHT
        ? canvas_y+canvas_h-LANE_TOP : LANE_HEIGHT;
    if (to>HIT_LINE+3-LANE_TOP) to=HIT_LINE+3-LANE_TOP; /* lower feedback strip */
    if(limit-first==1){from=BEAM_TOP;to=HIT_LINE-LANE_TOP;}
    for (int lane=first;lane<limit;lane++) {
        int x=PLAY_X+(LANE_W-NOTE_WIDTH)/2+lane*LANE_STEP;
        int cap_x=x+(NOTE_WIDTH-NOTE_CAP_WIDTH)/2;
        for (int y=from;y<to;) {
            if (!dirty_note_row(f,lane,y,reset)) { y++; continue; }
            int width=note_patch_width(f,lane,y,reset);
            int left=width==NOTE_WIDTH ? x : cap_x;
            int end=y+1;
            while (end<to && end-y<WIPE_ROWS && dirty_note_row(f,lane,end,reset) &&
                   note_patch_width(f,lane,end,reset)==width) ++end;
            if (!reset) begin_patch(left,LANE_TOP+y,width,end-y);
            for (;y<end;y++) {
                uint8_t row=f->rows[lane][y];
                unsigned level=beam_level(f,lane,y);
                if(reset){
                    paint_note_row(tft,lane,x,y,row,level);
                }else{
                    const uint8_t *src=lane_cache[lane][row_key(row,level)]+(left-x)*2;
                    uint8_t *dst=canvas+(LANE_TOP+y-canvas_y)*width*2;
                    /* Rows start on a word boundary. Caps start 26 bytes into the row. */
                    if(width==NOTE_WIDTH){
                        for(int n=0;n<NOTE_WIDTH*2;n+=4)
                            __builtin_memcpy(__builtin_assume_aligned(dst+n,4),__builtin_assume_aligned(src+n,4),4);
                    }else{
                        for(int n=0;n<NOTE_CAP_WIDTH*2;n+=2)
                            __builtin_memcpy(__builtin_assume_aligned(dst+n,2),__builtin_assume_aligned(src+n,2),2);
                    }
                }
            }
            if (!reset) {
                if(f->attract && !demo_hidden && left+width>93)demo_prompt(tft);
                send_patch(tft);
            }
        }
    }
}

static void draw_notes(TftBus *tft,const GameFrame *f,int reset){
    note_region(tft,f,reset,0,4);
}
static uint16_t combo_bar_color(uint16_t combo) {
    if (combo>=100u) return lane_color[3];
    if (combo>=50u) return lane_color[2];
    if (combo>=25u) return lane_color[1];
    if (combo>=10u) return lane_color[0];
    return track;
}

static void combo_bar(TftBus *tft,const GameFrame *f,int reset) {
    uint16_t color=combo_bar_color(f->combo);
    unsigned glow=f->combo_glow;
    if (!reset && glow==previous.combo_glow && color==combo_bar_color(previous.combo)) return;
    if (!reset) begin_patch(HUD_X,COMBO_BAR_Y,HUD_W,COMBO_BAR_H);
    fill(tft,HUD_X,COMBO_BAR_Y,HUD_W,COMBO_BAR_H,bg);
    fill(tft,HUD_X,COMBO_BAR_Y+1,HUD_W,2,color_mix(bg,color,4));
    if (glow) {
        int half=(GLOW_STEPS+1-(int)glow)*(HUD_W/2)/GLOW_STEPS;
        fill(tft,HUD_CENTER-half,COMBO_BAR_Y,2*half,COMBO_BAR_H,color_mix(color,white,glow));
    }
    if (!reset) send_patch(tft);
}

static int timing_ms(int samples) {
    unsigned magnitude=(unsigned)(samples<0 ? -samples : samples);
    int ms=(int)((magnitude*1000u+RG_SAMPLE_RATE/2u)/RG_SAMPLE_RATE);
    if (magnitude*1000u<20u*RG_SAMPLE_RATE) return 0;
    return samples<0 ? -ms : ms;
}

static void format_timing(char label[12],int ms) {
    char magnitude[4];
    const char *word=ms<0 ? "FAST" : "SLOW";
    for (unsigned i=0;i<4;i++) label[i]=word[i];
    label[4]=' ';
    label[5]=ms<0 ? '-' : '+';
    digits(magnitude,(unsigned)(ms<0 ? -ms : ms),3);
    const char *digit=magnitude;
    while (digit<magnitude+2 && *digit=='0') ++digit;
    unsigned cursor=6;
    while (*digit) label[cursor++]=*digit++;
    label[cursor++]='M';
    label[cursor++]='S';
    label[cursor]=0;
}
/* A quiet, fixed-height strip below the hit line: no note or key overlaps.
   Repaint only when the feedback envelope or timing text changes. */
enum { JUDGE_Y=197, JUDGE_H=18 };
static int judge_span(const GameFrame *f){
    if(!f->feedback || !f->feedback_glow || f->ready || f->countdown)return 0;
    int width=f->feedback==FEEDBACK_PERFECT?82:46;
    int ms=timing_ms(f->hit_offset);
    if(ms && f->feedback!=FEEDBACK_MISS){
        char label[12];format_timing(label,ms);
        width+=12+(int)text_width(label,1);
    }
    /* Include both centre pixels for odd-width timing labels. */
    return (width+1)&~1;
}
static void lane_judgment(TftBus *tft,const GameFrame *f,int reset) {
    int timing=timing_ms(f->hit_offset);
    if(!reset && !f->feedback_glow && !previous.feedback_glow)return;
    if (!reset && f->feedback==previous.feedback && f->feedback_glow==previous.feedback_glow &&
        timing==timing_ms(previous.hit_offset) && f->countdown==previous.countdown &&
        f->ready==previous.ready) return;
    if(!reset){
        int width=judge_span(f),old=judge_span(&previous);
        if(old>width)width=old;
        if(!width)return;
        begin_patch(PLAY_X+(PLAY_W-width)/2,JUDGE_Y+2,width,14);
    }
    fill(tft,PLAY_X,JUDGE_Y,PLAY_W,JUDGE_H,bg);
    if (!f->ready && !f->countdown && f->feedback_glow && f->feedback) {
        const char *name=f->feedback==FEEDBACK_PERFECT ? "PERFECT" :
            f->feedback==FEEDBACK_GOOD ? "GOOD" : "MISS";
        uint16_t color=f->feedback==FEEDBACK_PERFECT ? accent :
            f->feedback==FEEDBACK_GOOD ? lane_color[2] : lane_color[3];
        unsigned glow=(f->feedback_glow*8u+7u)/8u;
        if (glow>8u) glow=8u;
        char label[12];
        if (timing && f->feedback!=FEEDBACK_MISS) {
            format_timing(label,timing);
            int first=(int)text_width(name,2), second=(int)text_width(label,1);
            int x=PLAY_X+(PLAY_W-first-second-12)/2;
            text(tft,x,JUDGE_Y+2,name,2,color_mix(bg,color,glow));
            text(tft,x+first+12,JUDGE_Y+5,label,1,
                 color_mix(bg,timing<0 ? lane_color[0] : lane_color[3],glow));
        } else {
            centered_at(tft,PLAY_X+PLAY_W/2,JUDGE_Y+2,name,2,color_mix(bg,color,glow));
        }
    }
    if (!reset) send_patch(tft);
}

static void guide_panel(TftBus *tft,const GameFrame *f,int reset) {
    unsigned step=f->lesson-1;
    const char *title[]={"TAP","CHORD","HOLD"};
    const char *hint[]={"TAP ON LINE","YELLOW NOTES","PRESS ON LINE"};
    const char *hint2[]={"ONE KEY","AT ONCE","HOLD TO END"};
    const char *page[]={"GUIDE  1/3","GUIDE  2/3","GUIDE  3/3"};
    uint16_t ink=step==1 ? RGB(255,241,32) : accent;
    char target[8]={0}; unsigned n=0;
    for (int i=0;i<4;i++) if (f->target&(1u<<i)) {
        if (n) target[n++]='+';
        target[n++]='A'+i;
    }
    int changed=reset || previous.lesson!=f->lesson;
    if (changed || f->target!=previous.target || f->holding!=previous.holding) {
        for (int y=12;y<180;y+=14) {
            if (!reset && !changed && (y+14<=99 || y>=160)) continue;
            if (!reset) begin_patch(231,y,89,14);
            fill(tft,231,y,89,14,bg);
            centered_at(tft,275,18,page[step],1,muted);
            centered_at(tft,275,39,title[step],2,ink);
            centered_at(tft,275,68,hint[step],1,white);
            centered_at(tft,275,81,hint2[step],1,white);
            centered_at(tft,275,104,f->holding ? "KEEP HOLDING" : n ? "NEXT" : "STEP END",1,ink);
            if (n) centered_at(tft,275,125,target,4,white);
            if (!reset) send_patch(tft);
            else break;
        }
    }
    if (reset || f->progress!=previous.progress) {
        fill(tft,HUD_X,PROGRESS_Y,HUD_W,3,track);
        if (f->progress) fill(tft,HUD_X,PROGRESS_Y,f->progress,3,accent);
    }
    if (reset) centered_at(tft,275,208,"PRACTICE",1,muted);
}

static void play_ui(TftBus *tft,const GameFrame *f,int reset,GameFrame *pending);
static void play(TftBus *tft,const GameFrame *f,int reset) {
    if (reset) {
        if (f->lesson) draw_lanes(tft);
        else
        play_chrome(tft,f);
        if (f->autoplay) text(tft,HUD_X,199,f->attract ? "DEMO PLAY" : "AUTO PLAY",1,accent);
    }
    if(reset)group_at(1,motionSign);

    draw_notes(tft,f,reset);
    play_ui(tft,f,reset,0);
}

static void play_ui(TftBus *tft,const GameFrame *f,int reset,GameFrame *pending){

    if(reset && f->attract && !demo_hidden)demo_prompt(tft);
    lane_judgment(tft,f,reset);
    for (int lane=0;lane<4;lane++) {
        unsigned mask=1u<<lane;
        int x=PLAY_X+lane*LANE_STEP;
        int key_changed=reset || ((f->keys^previous.keys)&mask);
        if(pending && key_changed && !room((previous.ready || previous.countdown)?12200u:3100u,5u)){
            /* Delay only the key graphic. The ISR already judged the input. */
            pending->keys=(uint8_t)((pending->keys&~mask)|(previous.keys&mask));
            key_changed=0;
        }
        unsigned glow=f->hit_glow[lane];
        uint16_t key_glow=color_mix(panel,lane_color[lane],glow);
        if(key_changed && !reset){
            unsigned held=(f->keys&mask)!=0;
            wire_bytes+=11u+sizeof key_face[0][0];
            if(tft_ili9341_blit(tft,x,KEY_Y+2,LANE_W,KEY_FACE_H,key_face[lane][held]))paint_failed=1;
        }else if(reset){
            int held=(f->keys&mask)!=0;
            fill(tft,x,KEY_Y,LANE_W,KEY_H,bg);
            fill(tft,x+1,KEY_Y+2,LANE_W-2,KEY_H-2,lane_shade[lane]);
            fill(tft,x,KEY_Y,LANE_W,KEY_H-3,held ? white : lane_color[lane]);
            fill(tft,x,KEY_Y,LANE_W,2,lane_color[lane]);
            text(tft,x+(LANE_W-10)/2,KEY_Y+(KEY_H-14)/2,keys[lane],2,bg);
            fill(tft,x+4,KEY_Y+KEY_H-2,42,2,key_glow);
        }
        if (key_changed || glow!=previous.hit_glow[lane]) {
            uint16_t line=glow ? color_mix(lane_color[lane],white,glow) :
                ((f->keys&mask) ? lane_color[lane] : white);
            uint16_t spark=color_mix(lane_shade[lane],lane_color[lane],glow);
            fill(tft,x,HIT_LINE,LANE_W,2,line);
            fill(tft,x+1,HIT_LINE-7,2,7,spark);
            fill(tft,x+LANE_W-3,HIT_LINE-7,2,7,spark);
            if (!reset && glow!=previous.hit_glow[lane]) fill(tft,x+4,KEY_Y+KEY_H-2,42,2,key_glow);
        }
    }
    if(reset)group_at(2,-motionSign);
    if (f->lesson) { guide_panel(tft,f,reset); return; }
    if(pending && !previous.ready && !previous.countdown && !room(5400u,7u)){
        pending->score=previous.score;pending->combo=previous.combo;
        pending->combo_glow=previous.combo_glow;pending->progress=previous.progress;
        pending->perfect=previous.perfect;pending->good=previous.good;pending->miss=previous.miss;
        last_hud=0;
        return;
    }
    if(reset || f->score!=previous.score){
        char digits7[8],old7[8];digits(digits7,f->score,7);
        int first=0,last=6;
        if(!reset){
            digits(old7,previous.score,7);
            while(first<6 && digits7[first]==old7[first])++first;
            while(last>first && digits7[last]==old7[last])--last;
            draw_cached_digits(tft,HUD_X+2+first*12,24,digits7+first,last-first+1,3);
        }else{
            fill(tft,HUD_X,24,HUD_W,21,bg);
            for(int i=first;i<=last;i++)for(int r=0;r<7;r++)for(int k=0;k<5;k++)
                if(glyph[digits7[i]-'0'][r]&(16>>k))fill(tft,HUD_X+2+i*12+k*2,24+r*3,2,3,white);
        }
    }
    update_number(tft,HUD_X,74,f->combo,previous.combo,5,2,reset);
    combo_bar(tft,f,reset);
    if (reset || f->progress!=previous.progress) {
        unsigned old=reset ? 0u : previous.progress;
        if (f->progress<old) fill(tft,HUD_X+f->progress,PROGRESS_Y,(int)(old-f->progress),3,track);
        else if (f->progress>old) fill(tft,HUD_X+(int)old,PROGRESS_Y,(int)(f->progress-old),3,accent);
    }
    /* Keep judgement and timing in the strip below the hit line. */
    if(reset || f->ready!=previous.ready || f->countdown!=previous.countdown){
        {
            int counts_only=!reset && previous.countdown && f->countdown;
            if(!reset){
                /* 78 x 58 x 2 fits the existing 10240-byte canvas. */
                if(counts_only)begin_patch(HUD_CENTER-15,116,30,42);
                else begin_patch(HUD_X,108,78,58);
            }
            fill(tft,HUD_X,105,HUD_W,66,bg);
            if(f->countdown)centered_at(tft,HUD_CENTER,116,(char[]){'0'+f->countdown,0},6,accent);
            else if(f->ready)centered_at(tft,HUD_CENTER,129,"READY",2,accent);
            else{
                text(tft,HUD_X,108,"P",2,accent);
                text(tft,HUD_X,130,"G",2,lane_color[2]);
                text(tft,HUD_X,152,"M",2,lane_color[3]);
                number(tft,HUD_X+32,108,f->perfect,4,2,white);
                number(tft,HUD_X+32,130,f->good,4,2,white);
                number(tft,HUD_X+32,152,f->miss,4,2,white);
            }
            if(!reset)send_patch(tft);
        }
    }else if(!f->ready && !f->countdown){
        update_number(tft,HUD_X+32,108,f->perfect,previous.perfect,4,2,0);
        update_number(tft,HUD_X+32,130,f->good,previous.good,4,2,0);
        update_number(tft,HUD_X+32,152,f->miss,previous.miss,4,2,0);
    }
}

/* Upright TUNE wordmark masks. The renderer shears the rows for an italic silhouette. */
static const uint32_t title_letter[4][40]={
    {
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
        0x003ffc00u,0x003ffc00u,0x003ffc00u,0x003ffc00u,
    },
    {
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xffe007ffu,0xffe007ffu,0xffe007ffu,0xffe007ffu,
        0xfff007ffu,0xfff80fffu,0xfffc0fffu,0x7ffffffeu,
        0x3ffffffcu,0x1ffffff8u,0x0ffffff0u,0x0ffffff0u,
        0x07ffffe0u,0x03ffffc0u,0x01ffff80u,0x00ffff00u,
    },
    {
        0xffe007ffu,0xfff007ffu,0xfff007ffu,0xfff807ffu,
        0xfff807ffu,0xfffc07ffu,0xfffc07ffu,0xfffe07ffu,
        0xfffe07ffu,0xffff07ffu,0xffff07ffu,0xffff87ffu,
        0xffff87ffu,0xffffc7ffu,0xffffc7ffu,0xffffe7ffu,
        0xffffe7ffu,0xfffff7ffu,0xfffff7ffu,0xffffffffu,
        0xffffffffu,0xffefffffu,0xffefffffu,0xffe7ffffu,
        0xffe7ffffu,0xffe3ffffu,0xffe3ffffu,0xffe1ffffu,
        0xffe1ffffu,0xffe0ffffu,0xffe0ffffu,0xffe07fffu,
        0xffe07fffu,0xffe03fffu,0xffe03fffu,0xffe01fffu,
        0xffe01fffu,0xffe00fffu,0xffe00fffu,0xffe007ffu,
    },
    {
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0xffe00000u,0xffe00000u,
        0xffe00000u,0xffe00000u,0xffe00000u,0xffffffe0u,
        0xffffffe0u,0xffffffe0u,0xffffffe0u,0xffffffe0u,
        0xffffffe0u,0xffffffe0u,0xffffffe0u,0xffffffe0u,
        0xffffffe0u,0xffe00000u,0xffe00000u,0xffe00000u,
        0xffe00000u,0xffe00000u,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
        0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu,
    },
};

/* The animated bands and the prompt are smaller than the existing stripe buffer. */
enum { TITLE_PARTICLE_TOP=20, TITLE_PARTICLE_BOTTOM=210, TITLE_PARTICLE_H=14 };
static unsigned title_particle_phase;

static void title_particles(TftBus *tft,unsigned phase,int y) {
    fill(tft,0,y,TFT_WIDTH,TITLE_PARTICLE_H,bg);
    for (int i=0;i<16;i++) {
        int length=3+(i%5)*4;
        unsigned travel=phase*(unsigned)(2+i%4);
        int offset=(int)((i*47u+travel)%350u);
        int x=y==TITLE_PARTICLE_TOP ? offset-22 : TFT_WIDTH-offset;
        int row=y+2+(i*7)%10;
        unsigned strength=2u+(i%3u);
        uint16_t color=color_mix(bg,lane_color[i%4],strength);
        fill(tft,x,row,length,1,color);
        fill(tft,x+length-2,row,2,2,lane_color[i%4]);
        if (i%5==0) fill(tft,x+length-2,row-1,1,4,white);
    }
}

static void title_wordmark(TftBus *tft,int shadow) {
    for (int row=0;row<50;row++) {
        int y=(ALL_SONGS?85:70)+row+(ALL_SONGS && shadow==2?-3:shadow?3:0);
        if (canvas_h && (y<canvas_y || y>=canvas_y+canvas_h)) continue;
        int shear=(49-row)/3;
        uint16_t color=shadow ? RGB(22,65,105) :
            color_mix(lane_color[0],white,(unsigned)(49-row)*6u/49u+1u);
        color=shadow==2?RGB(0,236,234):shadow?RGB(255,24,128):0xffff;

        for (int letter=0;letter<4;letter++) {
            uint32_t mask=title_letter[letter][row*40/50];
            int x=(ALL_SONGS?41:48)+letter*54+shear+(ALL_SONGS?(shadow==2?-4:shadow?4:0):(shadow?-3:0));
            for (int col=0;col<32;) {
                if (!(mask&(0x80000000u>>col))) { col++; continue; }
                int first=col++;
                while (col<32 && (mask&(0x80000000u>>col))) col++;
                fill(tft,x+first*3/2,y,col*3/2-first*3/2,1,color);
            }
        }
    }
}

static void title_prompt(TftBus *tft,unsigned visible) {
    uint16_t edge=visible ? accent : track;
    fill(tft,69,170,182,28,bg);
    for (int row=0;row<28;row++) {
        int inset=row<6 ? 6-row : row>=22 ? row-21 : 0;
        fill(tft,69+inset,170+row,182-2*inset,1,panel);
    }
    fill(tft,75,170,170,2,edge);
    fill(tft,75,196,170,2,visible ? lane_color[1] : track);
    fill(tft,69,176,2,16,edge);
    fill(tft,249,176,2,16,edge);
    if (visible) {
        centered(tft,177,"PRESS START",2,white);
        for (int i=0;i<5;i++) {
            fill(tft,79+i,179+i,2,2,accent);
            fill(tft,239-i,179+i,2,2,accent);
        }
    }
}

static void title_screen(TftBus *tft) {
    /* Angular frame and speed lines sit behind the custom wordmark. */
    for (int row=38;row<159;row++) {
        int inset=(158-row)/4;
        uint16_t shade=color_mix(bg,RGB(25,47,76),(unsigned)(row-38)/24u);
        fill(tft,19+inset,row,282-2*inset,1,shade);
        if (row>=53 && row<147) {
            fill(tft,19+inset,row,2,1,track);
            fill(tft,299-inset,row,2,1,track);
        }
    }
    for (int lane=0;lane<4;lane++) {
        int x=22+lane*72;
        fill(tft,x,44+lane*3,56,2,lane_color[lane]);
        fill(tft,242-lane*72,150-lane*3,54,2,lane_color[lane]);
    }
    for (int i=0;i<5;i++) {
        uint16_t shade=color_mix(bg,lane_color[i%4],2);
        for (int row=0;row<22;row++) {
            fill(tft,9+i*5+row/2,69+row,2,1,shade);
            fill(tft,306-i*5-row/2,117-row,2,1,shade);
        }
    }
    title_wordmark(tft,1);
    title_wordmark(tft,0);
    fill(tft,44,127,232,1,color_mix(bg,lane_color[0],4));
    /* Four angled accents echo the playable lanes beneath the wordmark. */
    for (int lane=0;lane<4;lane++) {
        for (int row=0;row<5;row++)
            fill(tft,103+lane*28+(4-row),134+row,22,1,lane_color[lane]);
    }
    title_particles(tft,0,TITLE_PARTICLE_TOP);
    title_particles(tft,0,TITLE_PARTICLE_BOTTOM);
    title_prompt(tft,1);
}

static int celebrate_row;
static unsigned celebrate_phase;
static int celebrate_initial;
static const char *celebrate_name(unsigned tier) {
    return tier==CELEBRATE_ALL_PERFECT ? "ALL PERFECT" :
        tier==CELEBRATE_FULL_COMBO ? "FULL COMBO" : "CLEAR";
}
static void celebration_card(TftBus *tft,const GameFrame *f,unsigned time) {
    const unsigned tier=f->celebrate_tier;
    unsigned duration=game_app_celebration_duration(tier)/(RG_SAMPLE_RATE/1000u);
    unsigned light=8u;
    unsigned pulse=(time/45u)%16u;
    if (pulse>8u) pulse=16u-pulse;
    const uint16_t palette[]={lane_color[0],lane_color[1],lane_color[2],lane_color[3]};
    uint16_t tint=tier==CELEBRATE_CLEAR ? accent : tier==CELEBRATE_FULL_COMBO ? lane_color[2] :
        palette[(time/180u)%4u];
    fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,bg);
    /* Moving speed lines and sparkles grow in number with the tier. */
    for (unsigned n=0;n<18u+12u*tier;n++) {
        int x=(int)((n*73u+time*(tier+1u)/5u)%320u);
        int y=28+(int)((n*47u+time*(tier+1u)/13u)%184u);
        int length=3+(int)((n+tier)%9u);
        uint16_t c=tier==CELEBRATE_ALL_PERFECT ? palette[(n+time/90u)%4u] : tint;
        fill(tft,x,y,length,1,color_mix(bg,c,(light*(2u+(n%4u)))/8u));
        if (tier>=CELEBRATE_FULL_COMBO && n%4u==0) {
            fill(tft,x+length/2,y-2,1,5,color_mix(bg,c,light));
        }
    }
    /* Dark central plaque keeps the giant award readable. */
    group_at(1,1);
    fill(tft,16,64,288,109,color_mix(bg,panel,light));
    uint16_t edge=color_mix(bg,tint,light);
    fill(tft,16,64,288,2,edge); fill(tft,16,171,288,2,edge);
    fill(tft,16,64,2,109,edge); fill(tft,302,64,2,109,edge);
    unsigned sweep=(time/5u)%248u;
    fill(tft,36+(int)sweep,67,12,2,color_mix(bg,white,light));
    group_at(0,-1);
    centered(tft,39,"STAGE COMPLETE",2,color_mix(bg,muted,light));
    group_at(1,1);
    const char *name=celebrate_name(tier);
    int scale=tier==CELEBRATE_CLEAR ? 6 : 4;
    centered(tft,83,name,scale,color_mix(bg,white,light));
    centered(tft,124,tier==CELEBRATE_ALL_PERFECT ? "EVERY NOTE PERFECT" :
        tier==CELEBRATE_FULL_COMBO ? "NO MISSED NOTES" : "NICE PLAY",1,color_mix(bg,tint,light));
    char score_label[8]; digits(score_label,f->score,7);
    centered(tft,140,score_label,2,color_mix(bg,white,light));
    group_at(2,-1);
    if (tier>=CELEBRATE_FULL_COMBO) for (int i=0;i<7;i++) {
        unsigned a=(unsigned)(i*2)+pulse;
        int len=10+(int)((a%8u)*4u);
        fill(tft,27+i*38,184,len,2,color_mix(bg,tint,light));
        fill(tft,293-i*38-len,55,len,2,color_mix(bg,tint,light));
    }
    if (time<duration && !ALL_SONGS)
        fill(tft,40,219,(int)((duration-time)*240u/duration),2,edge);
}

static void splash_screen(TftBus *tft,const GameFrame *f) {
    const uint16_t black=RGB(0,0,0);
    fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,black);
    if (f->state==GAME_SPLASH_BOOT) {
        /* A simple original typographic mark rather than a copied crest. */
        group_at(0,1);
        fill(tft,142,58,36,3,accent);
        fill(tft,155,47,10,25,white);
        fill(tft,146,55,28,9,white);
        group_at(1,-1);
        centered(tft,93,"TUNE ARCADE",4,white);
        group_at(2,1);
        fill(tft,52,130,216,1,RGB(55,66,77));
        centered(tft,143,"PRESENTS",1,muted);
    } else {
        group_at(0,1);
        fill(tft,112,54,96,2,RGB(54,150,255));
        group_at(1,-1);
        centered(tft,75,"STM32",6,white);
        group_at(2,1);
        centered(tft,130,"GAME PROJECT",3,white);
        fill(tft,100,160,120,2,RGB(54,150,255));
        centered(tft,178,TUNE_BUILD_TIME,2,RGB(170,201,232));
    }
}

#include "duo_ui.inc"
static void draw_scene(TftBus *tft,const GameFrame *f) {
    if(f->state==GAME_MENU || f->state==GAME_TITLE || f->state==GAME_TRACK_SELECT) {
        duo_screen(tft,f);return;
    }
    if(f->state==GAME_CALIBRATION){calibration_screen(tft,f);return;}
    if(f->state==GAME_OPTIONS){signal_options(tft,f);return;}
    if(f->state==GAME_RESULT){signal_result(tft,f);return;}
    fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,bg);
    if(f->state==GAME_PLAY || f->state==GAME_PAUSE)group_at(1,motionSign);
    switch (f->state) {
    case GAME_TITLE: title_screen(tft); break;
    case GAME_MENU: menu(tft,f); break;
    case GAME_PLAY: play(tft,f,1); break;
    case GAME_PAUSE: play(tft,f,1);
        group_at(2,-1);
        pause_panel(tft,f); break;
    case GAME_RESULT: result(tft,f); break;
    case GAME_OPTIONS: options(tft,f); break;
    case GAME_INTRO: break;
    case GAME_CELEBRATE: celebration_card(tft,f,0); break;
    case GAME_SPLASH_BOOT:
    case GAME_SPLASH_PROJECT: splash_screen(tft,f); break;
    case GAME_TRACK_SELECT:
        pack_song_picker(tft,f);
        break;
    }
    if (f->state!=GAME_PLAY && f->state!=GAME_TITLE && f->state!=GAME_TRACK_SELECT &&
        f->state!=GAME_INTRO
        && f->state!=GAME_CELEBRATE && f->state!=GAME_SPLASH_BOOT && f->state!=GAME_SPLASH_PROJECT
        ) {
        action_hint(tft,f,UINT8_MAX);
        idle_glow(tft,f,0);
    }
}

static void wipe_scene(TftBus *tft) {
    int end=wipe_offset+WIPE_ROWS;
    if (end>TFT_HEIGHT) end=TFT_HEIGHT;
    int start=wipe_offset ? wipe_offset-WIPE_EDGE : 0;
    int top=wipe_up ? TFT_HEIGHT-end : start;
    int height=end-start;
    begin_patch(0,top,TFT_WIDTH,height);
    draw_scene(tft,&arrival);
    if (end<TFT_HEIGHT) {
        int edge=wipe_up ? top : top+height-WIPE_EDGE;
        uint16_t color=arrival.state==GAME_RESULT ? lane_color[song_colors[arrival.song]] : accent;
        fill(tft,0,edge,TFT_WIDTH,WIPE_EDGE,color);
    }
    send_patch(tft);
    if (!paint_failed) wipe_offset=end;
}

static void wipe_title_exit(TftBus *tft) {
    const int center=TFT_HEIGHT/2;
    int end=wipe_offset+WIPE_ROWS/2;
    if (end>center) end=center;
    int start=wipe_offset ? wipe_offset-WIPE_EDGE : 0;
    int height=end-start;
    for (unsigned side=0;side<2;side++) {
        int top=side ? center+start : center-end;
        begin_patch(0,top,TFT_WIDTH,height);
        draw_scene(tft,&arrival);
        if (end<center) {
            int edge=side ? top+height-WIPE_EDGE : top;
            fill(tft,0,edge,TFT_WIDTH,WIPE_EDGE,white);
            for (unsigned band=0;band<8;++band) {
                unsigned lane=(band+(unsigned)(end/7))%4u;
                fill(tft,(int)band*40,edge+(int)side,40,1,lane_color[lane]);
            }
        }
        send_patch(tft);
    }
    if (!paint_failed) wipe_offset=end==center ? TFT_HEIGHT : end;
}

static unsigned intro_rise(unsigned time,unsigned start,unsigned duration) {
    if (time<=start) return 0;
    if (time>=start+duration) return GLOW_STEPS;
    return (time-start)*GLOW_STEPS/duration;
}

static void intro_card(TftBus *tft,const GameFrame *f,unsigned time) {
    if(!f->lesson){intro_track(tft,f,time);return;}
    unsigned light=8;
    uint16_t fg=ink;
    candy(tft,0);
    for(unsigned j=0;j<20;j++) {
        int x=(j*67u+time/18u)%318u, y=8+j%4*6;
        uint16_t tint=indigo;
        fill(tft,x,y,2,2,color_mix(bg,tint,light));
        fill(tft,318-x,238-y,2,2,color_mix(bg,tint,light));
    }
    if(f->lesson){
        group_at(0,1);
        centered(tft,61,"TUTORIAL",2,fg);
        group_at(2,-1);
        card(tft,29,92,262,49,indigo);
        centered(tft,109,"PRESS START TO SKIP",2,paper);
        return;
    }
    return;
    const unsigned fade=1000u*GAME_INTRO_CARD_SAMPLES/RG_SAMPLE_RATE-600u;
    unsigned brightness=time<fade ? intro_rise(time,0,300) :
        GLOW_STEPS-intro_rise(time,fade,520);
    unsigned title=intro_rise(time,190,390);
    unsigned author=intro_rise(time,510,350);
    unsigned mode_alpha=intro_rise(time,790,350);
    if (time>=fade) title=author=mode_alpha=brightness;
    uint16_t tint=lane_color[f->song%4u];
    fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,bg);
    fill(tft,12,42,296,156,color_mix(bg,panel,brightness));
    unsigned pulse=time>=630u && time<1050u
        ? (1050u-time)*brightness/420u : 0u;
    for (int i=0;i<7;i++) {
        int length=24+i*6;
        int inset=i*5;
        uint16_t color=color_mix(bg,lane_color[(i+f->song)%4u],brightness/3u+pulse/2u);
        fill(tft,12+inset,63+3*i,length,2,color);
        fill(tft,308-inset-length,172-3*i,length,2,color);
    }
    for (int dot=0;dot<28;dot++) {
        int y=55+(dot*23)%129;
        int offset=(dot*71+(int)(time/9u))%118;
        int x=(dot&1) ? 20+offset : 297-offset;
        if (y>68 && y<173 && x>48 && x<272) continue;
        int length=(dot%5==0) ? 5 : 2;
        uint16_t color=color_mix(bg,lane_color[(dot/3+f->song)%4u],brightness/2u);
        fill(tft,x,y,length,1,color);
        if (length>2) fill(tft,x+2,y-2,1,5,color);
    }
    for (int lane=0;lane<4;lane++) {
        int x=24+lane*70;
        uint16_t color=lane_color[(lane+f->song)%4u];
        unsigned intensity=brightness;
        if (time<fade && (time/100u+lane)%5u!=0u) intensity=brightness*5u/8u;
        uint16_t line=color_mix(bg,color,intensity);
        fill(tft,x,49+lane*2,55,2,line);
        fill(tft,x,185-lane*2,55,2,line);
        int travel=(int)((time/10u+19u*(unsigned)lane)%49u);
        fill(tft,x+travel,47+lane*2,6,4,color_mix(bg,color,brightness));
        fill(tft,x+49-travel,185-lane*2,6,4,color_mix(bg,color,brightness));
        /* Angled accents frame the quiet space behind the title. */
        for (int step=0;step<6;step++) {
            int y=69+step*18;
            fill(tft,20+step*2,y,4+lane*2,2,color_mix(bg,color,intensity/2u));
            fill(tft,288-step*2-lane*2,y+5,4+lane*2,2,color_mix(bg,color,intensity/2u));
        }
    }
    const char *name=pack_title(f);
    int scale=text_width(name,4)<262 ? 4 :
              text_width(name,3)<274 ? 3 :
              text_width(name,2)<274 ? 2 : 1;
    int title_y=73+(int)(GLOW_STEPS-title);
    if (pulse) {
        int bar=120+(int)pulse*3;
        fill(tft,160-bar,65,bar*2,2,color_mix(bg,tint,pulse));
        fill(tft,160-bar,110,bar*2,2,color_mix(bg,tint,pulse));
    }
    int split=0;
    if (scale==1) {
        for (int i=0;name[i] && i<22;i++)
            if (name[i]==' ') split=i;
    }
    if (split && text_width(name+split+1,2)<274) {
        char first[23];
        for (int i=0;i<split;i++) first[i]=name[i];
        first[split]=0;
        int y=69+(int)(GLOW_STEPS-title)/3;
        centered(tft,y+1,first,2,color_mix(bg,tint,title/2u));
        centered(tft,y,first,2,color_mix(bg,white,title));
        centered(tft,y+18,name+split+1,2,color_mix(bg,white,title));
    } else {
        centered(tft,title_y+2,name,scale,color_mix(bg,tint,title/2u));
        centered(tft,title_y,name,scale,color_mix(bg,white,title));
    }
    int bar=18*(int)title;
    fill(tft,160-bar,106,2*bar,1,color_mix(bg,tint,title));
    if (pack_author(f,0)[0]) {
        const char *credit=pack_author(f,0);
        const char *second=pack_author(f,1);
        uint16_t color=color_mix(bg,muted,author);
        centered(tft,117+(int)(GLOW_STEPS-author),credit,*second ? 1 : 2,color);
        if (*second) centered(tft,128+(int)(GLOW_STEPS-author),second,1,color);
    }
    const char *mode=song_modes[f->song];
    unsigned bpm=game_tracks[f->track].bpm;
    char tempo[8];
    unsigned count=bpm>=100u ? 3u : bpm>=10u ? 2u : 1u;
    digits(tempo,bpm,count);
    tempo[count]=' ';
    tempo[count+1]='B';
    tempo[count+2]='P';
    tempo[count+3]='M';
    tempo[count+4]=0;
    int badge_y=146+(int)(GLOW_STEPS-mode_alpha);
    uint16_t badge_bg=color_mix(bg,track,mode_alpha);
    fill(tft,48,badge_y,108,24,badge_bg);
    fill(tft,164,badge_y,108,24,badge_bg);
    fill(tft,48,badge_y,108,2,color_mix(bg,tint,mode_alpha));
    fill(tft,164,badge_y,108,2,color_mix(bg,accent,mode_alpha));
    centered_at(tft,102,badge_y+6,mode,2,color_mix(bg,tint,mode_alpha));
    centered_at(tft,218,badge_y+6,tempo,2,color_mix(bg,white,mode_alpha));
}

static GameFrame departing;
static int flight;
static unsigned flightStep;
/* Scale fresh RGB565 strips, never previously dimmed pixels. No extra
   framebuffer or PWM pin. Keep the original game and audio clocks running. */
static void dim_strip(unsigned fade){
    if(!fade)return;
    unsigned gain=256u-fade-(fade>>7);
    for(int i=0;i<canvas_w*canvas_h*2;i+=2){
        unsigned c=((unsigned)canvas[i]<<8)|canvas[i+1];
        unsigned rb=((((c&0xf800u)*gain)>>8)&0xf800u) | (((c&31u)*gain)>>8);
        unsigned g=(((c&0x07e0u)*gain)>>8)&0x07e0u;
        canvas[i]=(uint8_t)((rb|g)>>8);
        canvas[i+1]=(uint8_t)(rb|g);
    }
}
static void restart_frame(TftBus*t,const GameFrame*f){
    for(int y=0;y<TFT_HEIGHT;y+=WIPE_ROWS){
        begin_patch(0,y,TFT_WIDTH,TFT_HEIGHT-y<WIPE_ROWS?TFT_HEIGHT-y:WIPE_ROWS);
        draw_scene(t,f);
        dim_strip(f->restart_fade);
        send_patch(t);
        if(paint_failed)return;
    }
}
static void fly_frame(TftBus*t,unsigned elapsed){
    unsigned step=elapsed>=512?16:elapsed/32;
    if(step>8 && flightStep<8)step=8;
    if(step==flightStep)return;
    int exitStage=step<8;
    const GameFrame *frame=exitStage?&departing:&arrival;
    motionEntering=!exitStage;
    motionTick=0;
    motionSign=(nav_reverse?-1:1)*(exitStage?1:-1);
    for(int y=0;y<240;y+=WIPE_ROWS){
        begin_patch(0,y,320,240-y<WIPE_ROWS?240-y:WIPE_ROWS);
        fill(t,0,y,320,canvas_h,bg);
        clipFlight=1;
        if(frame->state==GAME_INTRO)intro_card(t,frame,0);
        else if(frame->state==GAME_CELEBRATE)celebration_card(t,frame,480);
        else draw_scene(t,frame);
        canvas_x=0;clipFlight=0;
        unsigned fade=(exitStage?step:16u-step)*255u/8u;
        if(frame->state==GAME_PLAY && frame->restart_fade>fade)fade=frame->restart_fade;
        dim_strip(fade);
        send_patch(t);if(paint_failed)return;
    }
    flightStep=step;
    if(step==16){flight=0;wipe_offset=320;previous=arrival;}
}
static void wipe_navigation(TftBus *tft,uint32_t elapsed_ms) {
    /* Advance on wall time so the 60 Hz and 120 Hz presets feel the same. */
    const int step=16, overlap=5;
    int target=(1+(int)(elapsed_ms/(play_reveal ? 37u : 17u)))*step;
    for (int stripe=0;stripe<2 && wipe_offset<TFT_WIDTH && wipe_offset<target;stripe++) {
        int end=wipe_offset+step;
        if (end>TFT_WIDTH) end=TFT_WIDTH;
        int start=wipe_offset ? wipe_offset-overlap : 0;
        int x=nav_reverse ? TFT_WIDTH-end : start;
        int w=end-start;
        begin_patch(x,0,w,TFT_HEIGHT);
        draw_scene(tft,&arrival);
        if (play_reveal && end<TFT_WIDTH) {
            for (int y=0;y<TFT_HEIGHT;y++) for (int col=w-5;col<w;col++) {
                uint8_t *pixel=&canvas[(y*w+col)*2];
                unsigned shade=(unsigned)(w-col);
                uint16_t value=color_mix(bg,(uint16_t)(pixel[0]*256u+pixel[1]),shade);
                pixel[0]=(uint8_t)(value>>8);
                pixel[1]=(uint8_t)value;
            }
        } else if (end<TFT_WIDTH) {
            /* Feather the new scene against an indigo separator. */
            for(int y=0;y<TFT_HEIGHT;y++)for(int k=0;k<5;k++){
                int col=nav_reverse?k:w-1-k;
                uint8_t *pixel=&canvas[(y*w+col)*2];
                uint16_t value=color_mix(indigo,(uint16_t)(pixel[0]*256u+pixel[1]),(unsigned)k+3u);
                pixel[0]=(uint8_t)(value>>8);pixel[1]=(uint8_t)value;
            }
        }
        send_patch(tft);
        if (paint_failed) return;
        wipe_offset=end;
    }
}

static void update_menu(TftBus *tft,const GameFrame *f,unsigned phase) {
    if (f->state==GAME_MENU) {
        update_pack_menu(tft,f);
        return;
    }
    int song_changed=f->song!=previous.song;
    int cursor_changed=f->menu_cursor!=previous.menu_cursor;
    int track_focused=f->menu_cursor!=GAME_MENU_OPTIONS;
    int focus_changed=track_focused!=(previous.menu_cursor!=GAME_MENU_OPTIONS);
    if (f->state==GAME_MENU && (song_changed || focus_changed)) {
        if (previous.menu_cursor!=GAME_MENU_OPTIONS)
            track_selected(tft,previous.song,CARD_FIRST_Y+(int)previous.song*CARD_STEP,0);
        if (track_focused)
            track_selected(tft,f->song,CARD_FIRST_Y+(int)f->song*CARD_STEP,1);
        if (f->note_count!=previous.note_count) {
            begin_patch(208,105,23,7);
            fill(tft,208,105,23,7,panel);
            number(tft,208,105,f->note_count,f->note_count>999u ? 4 : 3,1,white);
            send_patch(tft);
        }
        if (song_changed) {
            begin_patch(204,116,96,44);
            difficulty_rating(tft,f);
            send_patch(tft);
        }
        if (focus_changed) {
            begin_patch(CARD_X,OPTIONS_ENTRY_Y,CARD_W,OPTIONS_ENTRY_H);
            options_entry(tft,!track_focused);
            send_patch(tft);
            update_action_choice(tft,f);
        }
    }
    if (f->state==GAME_OPTIONS) {
        unsigned old=previous.menu_cursor, selected=f->menu_cursor;
        if (f->autoplay!=previous.autoplay ||
            (old==OPTION_AUTOPLAY)!=(selected==OPTION_AUTOPLAY)) {
            begin_patch(ITEM_X,AUTO_ROW_Y,ITEM_W,AUTO_ROW_H);
            autoplay_row(tft,f);
            send_patch(tft);
        }
        if (f->volume!=previous.volume || (old==OPTION_VOLUME)!=(selected==OPTION_VOLUME)) {
            begin_patch(ITEM_X,VOLUME_ROW_Y,ITEM_W,VOLUME_ROW_H);
            volume_row(tft,f);
            send_patch(tft);
        }
        if (f->timing_ms!=previous.timing_ms || (old==OPTION_TIMING)!=(selected==OPTION_TIMING)) {
            begin_patch(ITEM_X,TIMING_ROW_Y,ITEM_W,TIMING_ROW_H);
            timing_row(tft,f);
            send_patch(tft);
        }
        if (f->speed!=previous.speed || (old==OPTION_SPEED)!=(selected==OPTION_SPEED)) {
            begin_patch(ITEM_X,SPEED_ROW_Y,ITEM_W,SPEED_ROW_H);
            scroll_speed_row(tft,f);
            send_patch(tft);
        }
        if ((old==OPTION_BACK)!=(selected==OPTION_BACK))
            update_menu_item(tft,BACK_ROW_Y,"BACK",selected==OPTION_BACK);
        if (cursor_changed) update_action_choice(tft,f);
    }
    if (f->state==GAME_MENU && f->speed!=previous.speed) speed_bar(tft,f->speed,208,92);
    if (f->state==GAME_PAUSE) {
        if (cursor_changed) {
            static const char *const labels[]={"RESUME","RETRY","TRACK SELECT"};
            unsigned old=previous.menu_cursor, selected=f->menu_cursor;
            update_menu_item(tft,pause_item_y(old),labels[old],0);
            update_menu_item(tft,pause_item_y(selected),labels[selected],1);
        }
        if (f->speed!=previous.speed) speed_bar(tft,f->speed,116,165);
    }
    if (f->keys!=previous.keys) action_hint(tft,f,f->keys^previous.keys);
    if (phase!=last_phase || song_changed || cursor_changed || f->keys!=previous.keys) idle_glow(tft,f,phase);
}

/* Keep the committed frame separate from the live input/score snapshot.
   Deferred effects must compare against what actually reached the screen. */
static void live_play(TftBus *tft,const GameFrame *f,uint32_t now){
    static GameFrame shown;
    shown=*f;
    for(unsigned i=0;i<4;i++)shown.beam[i]=previous.beam[i];
    if(now-last_hud<32u && !previous.ready && !previous.countdown){
        shown.score=previous.score;shown.combo=previous.combo;
        shown.combo_glow=previous.combo_glow;
        shown.perfect=previous.perfect;shown.good=previous.good;shown.miss=previous.miss;
        if(f->feedback==previous.feedback && f->feedback_glow<=previous.feedback_glow &&
           f->hit_offset==previous.hit_offset)shown.feedback_glow=previous.feedback_glow;
    }else last_hud=now;
    if(now-last_progress<100u)shown.progress=previous.progress;
    else last_progress=now;
    draw_notes(tft,&shown,0);
    play_ui(tft,&shown,0,&shown);
    previous=shown;
    if(f->attract && room(7100u,9u)){
        unsigned elapsed=now-scene_started;
        unsigned hide=prompt_hidden(elapsed>512u?elapsed-512u:0);
        if(hide!=demo_hidden){
            demo_hidden=hide;demo_edge=0;
            for(int y=107;y<133;y+=WIPE_ROWS){
                begin_patch(93,y,134,133-y<WIPE_ROWS?133-y:WIPE_ROWS);
                draw_scene(tft,&previous);
                send_patch(tft);
            }
        }
    }
    /* Update complete beam regions in round-robin order; never split a lane
       across deadlines. 48 rows * 38 pixels * 2 bytes plus window overhead. */
    unsigned start=beam_cursor;
    for(unsigned j=0;j<4 && !paint_failed;j++){
        unsigned i=(start+j)%4u;
        if(previous.beam[i]==f->beam[i] || now-last_beam[i]<32u)continue;
        if(!room(4200u,6u))break;
        shown.beam[i]=f->beam[i];
        note_region(tft,&shown,0,i,i+1);
        previous.beam[i]=shown.beam[i];
        last_beam[i]=now;beam_cursor=(i+1u)%4u;
    }
}
/* Repair a single narrow slice of the moving-note area in spare time.
   Recompose from committed state so holds, hit lines and demo text survive. */
void display_repair(TftBus *tft){
    if(previous.state!=GAME_PLAY || previous.ready || previous.opening_ready ||
       previous.restart_fade || previous.lesson || paint_failed ||
       display_transition_active(&previous) || !room(1100,5))return;
    enum { STRIPS=(HIT_LINE+3-LANE_TOP+WIPE_ROWS-1)/WIPE_ROWS };
    unsigned lane=repair_index%4u;
    int y=LANE_TOP+(int)(repair_index/4u)*WIPE_ROWS;
    int h=HIT_LINE+3-y;if(h>WIPE_ROWS)h=WIPE_ROWS;
    begin_patch(PLAY_X+lane*LANE_STEP+(LANE_W-NOTE_WIDTH)/2,y,NOTE_WIDTH,h);
    draw_scene(tft,&previous);
    send_patch(tft);
    if(tft_finish(tft))paint_failed=1;
    if(paint_failed)arrival.state=UINT8_MAX;
    else repair_index=(repair_index+1u)%(STRIPS*4u);
}

static void render_frame(TftBus *tft,const GameFrame *f,uint32_t now_ms) {
    paint_failed=0;wire_bytes=0;
    if (f->state!=arrival.state ||
        (f->state==GAME_RESULT && f->detail!=arrival.detail) ||
        ((f->state==GAME_PLAY || f->state==GAME_INTRO) && f->run_id!=arrival.run_id)) {
        play_reveal=f->state==GAME_PLAY && arrival.state==GAME_INTRO;
        nav_wipe=play_reveal || f->state==GAME_TRACK_SELECT ||
            (f->state==GAME_MENU && (arrival.state==GAME_TRACK_SELECT || arrival.state==GAME_OPTIONS)) ||
            (f->state==GAME_OPTIONS && arrival.state==GAME_MENU) ||
            (f->state==GAME_TITLE && arrival.state==GAME_TRACK_SELECT);
        if(arrival.state!=UINT8_MAX && f->state!=GAME_INTRO && f->state!=GAME_CELEBRATE &&
           f->state!=GAME_SPLASH_BOOT && f->state!=GAME_SPLASH_PROJECT)nav_wipe=1;
        if(!flight || flightStep>8)
        nav_reverse=f->state==GAME_TITLE || (f->state==GAME_TRACK_SELECT && arrival.state!=GAME_TITLE) ||
            (f->state==GAME_MENU && arrival.state==GAME_OPTIONS);
        title_exit=arrival.state==GAME_TITLE && f->state==GAME_MENU;
        wipe_up=f->state==GAME_PAUSE || (f->state==GAME_MENU && arrival.state!=UINT8_MAX);
        focus_reset();
        if(f->state==GAME_TITLE)title_shift=title_hidden=0;
        if(f->state==GAME_PLAY && f->attract)demo_hidden=0;
        /* A second press during exit only retargets the incoming screen. */
        int restarting=f->state==GAME_INTRO && arrival.state==GAME_PLAY && f->run_id!=arrival.run_id;
        int retarget=flight && arrival.state!=UINT8_MAX && flightStep<=8;
        if(!retarget)departing=(flight || arrival.state==GAME_INTRO || arrival.state==GAME_CELEBRATE ||
                   previous.state!=arrival.state)?arrival:previous;
        flight=arrival.state!=UINT8_MAX;
        if(!retarget)flightStep=0;
        if(!flight){
            /* A failed patch invalidates the cached framebuffer. Redraw in
               full on the next tick, without replaying a navigation wipe. */
            flight=1;
            flightStep=7;
        }
        arrival=*f;
        wipe_offset=0;
        if(!retarget)
        scene_started=now_ms;
        if(!retarget && flightStep==7)scene_started-=256;
        if(!retarget && flightStep==15)scene_started-=512;
        last_phase=0;
        title_particle_phase=0;
        if (f->state==GAME_CELEBRATE) {
            celebrate_row=0; celebrate_phase=1; celebrate_initial=1;
            last_phase=UINT32_MAX;
        }
        if (f->state==GAME_INTRO) {
            intro_row=0;
            intro_initial=1;
            intro_phase=0;
            last_phase=UINT32_MAX;
        }
        if(restarting){
            /* Restart from black even if a slow TFT skipped the last fade step.
               Skip the outgoing animation so the bright playfield cannot flash. */
            fill(tft,0,0,TFT_WIDTH,TFT_HEIGHT,0);
            if(!paint_failed){flightStep=8;scene_started=now_ms-256u;}
            else arrival.state=UINT8_MAX;
            return;
        }
    }
    if(flight){
        /* Keep the incoming scene in sync with input during the slide. */
        arrival=*f;
        fly_frame(tft,now_ms-scene_started);return;
    }
    if(f->state==GAME_CALIBRATION){
        if((f->cal_count==CAL_TAPS)!=(previous.cal_count==CAL_TAPS))
            focus_redraw(tft,f,0,32,320,190);
        else{
            if(f->cal_ready!=previous.cal_ready)focus_redraw(tft,f,0,40,320,128);
            else if(f->cal_pulse!=previous.cal_pulse)focus_redraw(tft,f,48,78,224,128);
            if(f->cal_count!=previous.cal_count)focus_redraw(tft,f,30,140,260,175);
        }
        if(paint_failed)arrival.state=UINT8_MAX;
        else previous=*f;
        return;
    }
    if(f->state==GAME_PLAY && (f->restart_fade || previous.restart_fade)){
        restart_frame(tft,f);
        if(paint_failed)arrival.state=UINT8_MAX;
        else previous=*f;
        return;
    }
    if (f->state==GAME_CELEBRATE) {
        celebrate_initial=0;return;
        unsigned phase=f->celebrate_samples/(RG_SAMPLE_RATE/10u);
        if (!celebrate_initial && celebrate_row>=TFT_HEIGHT && phase!=last_phase) {
            celebrate_row=0;
            celebrate_phase=phase;
        }
        for (unsigned stripe=0;stripe<2 && celebrate_row<TFT_HEIGHT;stripe++) {
            int h=TFT_HEIGHT-celebrate_row<WIPE_ROWS ? TFT_HEIGHT-celebrate_row : WIPE_ROWS;
            begin_patch(0,celebrate_row,TFT_WIDTH,h);
            celebration_card(tft,f,celebrate_phase*100u);
            send_patch(tft);
            if (paint_failed) break;
            celebrate_row+=h;
        }
        if (celebrate_row>=TFT_HEIGHT) {
            celebrate_initial=0;
            last_phase=celebrate_phase;
        }
        return;
    }
    if (f->state==GAME_INTRO) {
        unsigned phase=0;
        if(!f->lesson){
            if(phase!=last_phase){
                intro_motion(tft,phase*80u);
                if(!paint_failed)last_phase=phase;
            }
            return;
        }
        if (ALL_SONGS && !intro_initial && intro_row>=240 && phase!=last_phase) {
            intro_row=0;intro_phase=phase;
        } else if (!ALL_SONGS && !intro_initial && intro_row>=198 && phase!=last_phase) {
            intro_row=42;
            intro_phase=phase;
        }
        int end=(ALL_SONGS || intro_initial) ? TFT_HEIGHT : 198;
        int x=(ALL_SONGS || intro_initial) ? 0 : 12;
        int width=(ALL_SONGS || intro_initial) ? TFT_WIDTH : 296;
        for (int stripe=0;stripe<(ALL_SONGS?4:2) && intro_row<end;stripe++) {
            int h=end-intro_row<WIPE_ROWS ? end-intro_row : WIPE_ROWS;
            begin_patch(x,intro_row,width,h);
            intro_card(tft,f,intro_phase*80u);
            send_patch(tft);
            if (paint_failed) break;
            intro_row+=h;
        }
        if (intro_row>=end) {
            intro_initial=0;
            intro_row=ALL_SONGS?240:198;
            last_phase=intro_phase;
        }
        return;
    }
    if (nav_wipe && wipe_offset<TFT_WIDTH) {
        wipe_navigation(tft,now_ms-scene_started);
        if (wipe_offset==TFT_WIDTH) previous=arrival;
        return;
    }
    if (f->state==GAME_TRACK_SELECT) {
        if(f->track!=previous.track)refresh_picker(tft,f);
        arrival=*f;
        if(!paint_failed)focus_sweep(tft,f,now_ms-scene_started);
        if(paint_failed){
            arrival.state=UINT8_MAX;
            return;
        }
        previous=*f;
        return;
    }
    if (wipe_offset<TFT_HEIGHT) {
        if (title_exit) wipe_title_exit(tft);
        else wipe_scene(tft);
        if (wipe_offset==TFT_HEIGHT) previous=arrival;
        return;
    }
    if (f->state==GAME_SPLASH_BOOT || f->state==GAME_SPLASH_PROJECT) return;
    if(f->state==GAME_OPTIONS || f->state==GAME_MENU || f->state==GAME_RESULT || f->state==GAME_TITLE){
        if(f->state==GAME_RESULT){
            if(f->detail!=previous.detail){
                focus_redraw(tft,f,0,55,320,240);
                sweep_phase=~0u;
            }
            focus_sweep(tft,f,now_ms-scene_started);
        }
        else if(f->state==GAME_TITLE)title_motion(tft,now_ms-scene_started);
        else focus_update(tft,f,now_ms);
        if(paint_failed)arrival.state=UINT8_MAX;
        else previous=*f;
        return;
    }
    unsigned phase=(unsigned)((now_ms-scene_started)/64u)%(2u*GLOW_STEPS);
    if (f->state==GAME_TITLE) {
        unsigned particles=(unsigned)((now_ms-scene_started)/80u);
        if (particles!=title_particle_phase) {
            for (int y=TITLE_PARTICLE_TOP;y<=TITLE_PARTICLE_BOTTOM;y+=TITLE_PARTICLE_BOTTOM-TITLE_PARTICLE_TOP) {
                begin_patch(0,y,TFT_WIDTH,TITLE_PARTICLE_H);
                title_particles(tft,particles,y);
                send_patch(tft);
            }
            if (!paint_failed) title_particle_phase=particles;
        }
        phase=(unsigned)((now_ms-scene_started)/420u)&1u;
        if (phase!=last_phase) {
            begin_patch(69,170,182,28);
            title_prompt(tft,!phase);
            send_patch(tft);
        }
    } else if (f->state==GAME_PLAY) {
        if(!f->opening_ready && !f->ready && !f->lesson){
            live_play(tft,f,now_ms);
            if(paint_failed)arrival.state=UINT8_MAX;
            return;
        }
        play(tft,f,0);
    }
    else update_menu(tft,f,phase);
    if (paint_failed) arrival.state=UINT8_MAX;
    last_phase=phase;
    previous=*f;
}

void display_frame(TftBus *tft,const GameFrame *f,uint32_t now_ms) {
    render_frame(tft,f,now_ms);
    if(tft_finish(tft))paint_failed=1;
    if(paint_failed)arrival.state=UINT8_MAX;
    return;
    static unsigned prior;
    unsigned phase=now_ms/80u;
    if (f->state==GAME_PLAY || f->state==GAME_MENU || f->state==GAME_TITLE || f->state==GAME_TRACK_SELECT || display_transition_active(f) || paint_failed || prior==phase || f->state==GAME_OPTIONS || f->state==GAME_RESULT ||
        f->state==GAME_CELEBRATE || f->state==GAME_CALIBRATION || f->state==GAME_INTRO) return;
    prior=phase;
    int light=f->state==GAME_TITLE || f->state==GAME_MENU || f->state==GAME_TRACK_SELECT;
    int splash=f->state==GAME_SPLASH_BOOT || f->state==GAME_SPLASH_PROJECT;
    /* Sparse moving pinpoints in the margins, never over a lane or label. */
    for(unsigned i=0;i<16;i++){
        int x=5+i*20, y=i%2 ? 233 : 1;
        if (f->state==GAME_TITLE || splash) y=i%2 ? 225+(i*3)%7 : 2+(i*7)%8;
        if(f->state==GAME_TRACK_SELECT && i%2) y=190+(i*5)%8;
        unsigned k=(phase+i*11u)%32u;
        unsigned q=(k<16?k:31-k)/2;
        int px=x+2+(int)(k/3u),py=y+3;
        begin_patch(x,y,16,7);
        if(f->state==GAME_TITLE) wash(tft,0,0,320,240,8,0);
        else if(light) signal_background(tft);
        else fill(tft,x,y,16,7,splash?0:bg);
        uint16_t base=light?paper:splash?0:bg;
        uint16_t col=color_mix(base,light?indigo:lane_color[(i+i/4)%4],light?2u+q/2u:q);
        if(q>1)fill(tft,px,py,2,2,col);
        if(q>=5 && i%3==0){
            fill(tft,px-2,py,5,1,col);
            fill(tft,px,py-2,1,5,col);
        }
        send_patch(tft);
    }
}
int display_game_revealed(void) {
    return arrival.state==GAME_PLAY && wipe_offset>=(nav_wipe ? TFT_WIDTH : TFT_HEIGHT);
}

static void oled_scaled(uint8_t *pixels,const char *word,int x,int y,int scale,int sy) {
    for (;*word;word++,x+=6*scale) {
        unsigned ch=(unsigned char)*word;
        unsigned idx=ch>='0' && ch<='9' ? ch-'0' : ch>='A' && ch<='Z' ? ch-'A'+10u : 36u;
        const uint8_t *bits=ch=='%' ? percent : ch=='.' ? decimal : ch==':' ? colon : ch=='+' ? plus :
            ch=='-' ? minus : ch=='/' ? slash : glyph[idx];
        for (int row=0;row<7;row++) {
            for (int col=0;col<5;col++) {
                if (!(bits[row]&(16u>>col))) continue;
                for (int dy=0;dy<sy;dy++) {
                    unsigned line=(unsigned)(y+row*sy+dy);
                    for (int dx=0;dx<scale;dx++) {
                        unsigned column=(unsigned)(x+col*scale+dx);
                        if (column<OLED_COLUMNS && line<OLED_PAGES*8u)
                            pixels[line/8u*OLED_COLUMNS+column]|=(uint8_t)(1u<<(line%8u));
                    }
                }
            }
        }
    }
}

static void oled_letters(uint8_t *p,const char *word,int x,int y,int scale){
    oled_scaled(p,word,x,y,scale,scale);
}
static void oled_center(uint8_t *p,const char *label,int y,int scale) {
    oled_letters(p,label,(OLED_COLUMNS-(int)text_width(label,(unsigned)scale))/2,y,scale);
}
static void oled_line(uint8_t *p,unsigned x,unsigned y,unsigned length) {
    if (y>=OLED_PAGES*8u || x>=OLED_COLUMNS) return;
    for (unsigned i=x;i<OLED_COLUMNS && i<x+length;i++)
        p[y/8u*OLED_COLUMNS+i]|=(uint8_t)(1u<<(y%8u));
}
#include "oled_large.inc"
void oled_play_title(uint8_t *p,unsigned track){
    for(unsigned i=0;i<OLED_COLUMNS*OLED_PAGES;i++)p[i]=0;
    large_title(p,track,48);
}
unsigned oled_scene_key(const GameFrame *f,int transitioning) {
    transitioning=0; /* OLED is independent of TFT transitions. */
    if(f->lesson && f->state==GAME_INTRO)return OLED_SCENE_STATUS+79;
    if (f->lesson) return OLED_SCENE_STATUS+80u+f->lesson;
    if (f->state==GAME_CELEBRATE) return OLED_SCENE_STATUS+GAME_CELEBRATE;
    if(f->opening_ready)return OLED_SCENE_READY;
    if(!transitioning && f->state==GAME_TRACK_SELECT)return OLED_SCENE_TITLE+8u*f->track;
    if(!transitioning && f->state==GAME_MENU)return OLED_SCENE_STATUS+GAME_MENU;
    if (f->opening_ready) return f->countdown ? OLED_SCENE_BLANK : OLED_SCENE_READY;
    if (transitioning) return OLED_SCENE_BLANK;
    if (f->state==GAME_PLAY) return f->ready ? OLED_SCENE_READY : OLED_SCENE_TITLE+8u*f->track;
    if (f->state==GAME_TRACK_SELECT ||
        (f->state==GAME_MENU && f->menu_cursor<GAME_MENU_OPTIONS))
        return OLED_SCENE_TITLE+f->track*8u+f->song;
    return OLED_SCENE_STATUS+f->state;
}

void oled_status_render(uint8_t p[OLED_COLUMNS*OLED_PAGES],const GameFrame *f,uint32_t elapsed) {
    for (unsigned i=0;i<OLED_COLUMNS*OLED_PAGES;i++) p[i]=0;
    (void)elapsed;large_status(p,f,0);
}

void oled_title_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES],unsigned track_index,unsigned song,uint32_t elapsed_ms) {
    for (unsigned i=0;i<OLED_COLUMNS*OLED_PAGES;i++) pixels[i]=0;
    (void)song;
    large_title(pixels,track_index,64);
    (void)elapsed_ms;
}

void oled_ready_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES],uint32_t elapsed_ms) {
    for (unsigned i=0;i<OLED_COLUMNS*OLED_PAGES;i++) pixels[i]=0;
    (void)elapsed_ms;
    oled_center(pixels,"READY",22,3);
}

/* Called before drawing: includes a newly requested scene and any unfinished wipe. */
int display_transition_active(const GameFrame *f) {
    if (f->state!=arrival.state ||
        (f->state==GAME_RESULT && f->detail!=arrival.detail) ||
        ((f->state==GAME_PLAY || f->state==GAME_INTRO) && f->run_id!=arrival.run_id))
        return 1;
    if(flight)return 1;
    if (f->state==GAME_INTRO) return 0;
    if (f->state==GAME_CELEBRATE) return 0;
    if (nav_wipe) return wipe_offset<TFT_WIDTH;
    return wipe_offset<TFT_HEIGHT;
}

void oled_prompt_render(uint8_t *p,const GameFrame *f,uint32_t ms){
    if(!f->countdown){oled_ready_render(p,ms);return;}
    for(unsigned i=0;i<OLED_COLUMNS*OLED_PAGES;i++)p[i]=0;
    char n[2]={'0'+f->countdown,0};
    oled_center(p,n,4,8);
}

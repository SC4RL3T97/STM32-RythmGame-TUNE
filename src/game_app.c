#include "game_app.h"
#include "board.h"

#ifndef HARD_AUTOPLAY_SONG
#define HARD_AUTOPLAY_SONG 1
#endif

static void start_song(GameApp *app);
static void select_track(GameApp *app,unsigned track);

static unsigned pack_bpm(const GameApp *app) {
    if (app->tutorial) return 120;
    return game_tracks[app->track].bpm;
}

void game_app_init(GameApp *app, const RgSong *const songs[GAME_SONG_COUNT], uint8_t *judged) {
    static const uint8_t initial_speed[GAME_SONG_COUNT]= {3,5,ALL_SONGS ? 6 : 5,6,6};
    *app = (GameApp){0};
    app->volume=GAME_VOLUME_DEFAULT;
    for (unsigned i=0;i<GAME_SONG_COUNT;i++) {
        app->songs[i]=songs[i];
        app->speed[i]=initial_speed[i];
    }
    app->selected = app->menu_cursor =
        0;
    app->judged = judged;
    app->state=GAME_SPLASH_BOOT;
    rg_start(&app->game, songs[app->selected], judged);
    ui_audio_enter(&app->ui_audio,UI_BGM_MENU);
}

static void start_song(GameApp *app) {
    rg_start(&app->game, app->songs[app->selected], app->judged);
    app->game.automatic=(uint8_t)game_app_autoplay(app);
    if (!app->game.automatic)
        app->game.timing_samples=(int16_t)(app->timing_ms*(int)(RG_SAMPLE_RATE/1000u));
    app->resume_samples = app->feedback_until = app->combo_pulse_until = 0;
    app->next_auto_note=0;
    app->result_wait_samples=0;
    app->failed=0;
    app->celebrate_tier=app->celebrate_samples=app->stray_input=0;
    app->pre_roll=0;
    app->result_detail=0;
    app->fast=app->slow=app->timed_hits=0;
    app->timing_sum=0;
    app->feedback = FEEDBACK_NONE;
    for (unsigned lane=0;lane<4;lane++) app->hit_until[lane]=0;
    ++app->run_id;
    app->intro_samples=0;
    app->intro_delay=RG_SAMPLE_RATE;
    unsigned bpm=pack_bpm(app);
    app->count_beat_samples=(uint16_t)((60u*RG_SAMPLE_RATE+bpm/2u)/bpm);
    app->waiting_reveal=1;
    app->state=GAME_INTRO;
}

unsigned game_app_celebration_duration(unsigned tier) {
    return (2200u+(tier>CELEBRATE_CLEAR ? (tier-1u)*600u : 0u))*(RG_SAMPLE_RATE/1000u);
}

static void finish_celebration(GameApp *app) {
    app->state=GAME_RESULT;
    app->menu_cursor=0;
    app->result_wait_samples=app->shortcut_autoplay ? 10u*RG_SAMPLE_RATE : 0;
    app->celebrate_samples=0;
}

void game_app_reveal_complete(GameApp *app) {
    if (app->state==GAME_PLAY) app->waiting_reveal=0;
}

/* MIDI timestamps stay unsigned. Extra lead time at low scroll speeds
   runs before sample zero and cannot advance synthesis or judgment. */
static void count_begin(GameApp *app){
    int32_t entry=(int32_t)app->game.song->chart[0].start-(int32_t)game_app_lookahead(app);
    int32_t origin=entry-4*app->count_beat_samples;
    app->count_origin=origin;
    app->pre_roll=origin<0 ? (uint32_t)-origin : 0;
    app->game.sample=origin>0 ? (uint32_t)origin : 0;
}
static uint32_t count_elapsed(const GameApp *app){
    return (uint32_t)((int32_t)app->game.sample-(int32_t)app->pre_roll-app->count_origin);
}

unsigned game_app_count_in(const GameApp *app) {
    if (app->state==GAME_PLAY && !app->waiting_reveal && !app->intro_delay &&
        app->count_beat_samples && count_elapsed(app)<4u*app->count_beat_samples)
        return 4u-count_elapsed(app)/app->count_beat_samples;
    return 0;
}

uint8_t game_app_count_led(const GameApp *app) {
    if (game_app_count_in(app)) {
        unsigned within=count_elapsed(app)%app->count_beat_samples;
        const unsigned pulse=RG_SAMPLE_RATE*110u/1000u;
        if (within<pulse) return (uint8_t)(255u*(pulse-within)/pulse);
    }
    return 0;
}

int game_app_spectrum_allowed(const GameApp *app) {
    (void)app;
    return 0;
}

static void change_speed(GameApp *app, uint8_t pressed) {
    uint8_t *speed = &app->speed[app->selected];
    if ((pressed & GAME_KEY_C) && *speed > 1u) --*speed;
    else if ((pressed & GAME_KEY_D) && *speed < GAME_SPEED_LEVELS) ++*speed;
}

static void move_cursor(uint8_t *cursor,uint8_t pressed,uint8_t last) {
    if ((pressed & GAME_KEY_A) && *cursor>0u) --*cursor;
    else if ((pressed & GAME_KEY_B) && *cursor<last) ++*cursor;
}

static void menu_buttons(GameApp *app,uint8_t *cursor,uint8_t last,
                         uint8_t pressed,int adjust_speed) {
    uint8_t previous=*cursor;
    move_cursor(cursor,pressed,last);
    if (app->state==GAME_MENU && *cursor!=GAME_MENU_OPTIONS) app->selected=*cursor;
    uint8_t speed=app->speed[app->selected];
    if (adjust_speed && (app->state!=GAME_MENU || *cursor!=GAME_MENU_OPTIONS))
        change_speed(app,pressed);
    uint8_t changed_speed=app->speed[app->selected];

    if (changed_speed!=speed)
        ui_audio_trigger(&app->ui_audio,changed_speed>speed ? UI_SFX_SPEED_UP : UI_SFX_SPEED_DOWN);
    else if (*cursor!=previous) ui_audio_trigger(&app->ui_audio,UI_SFX_MOVE);
    else if (pressed&(GAME_KEY_A|GAME_KEY_B|(adjust_speed ? (GAME_KEY_C|GAME_KEY_D) : 0)))
        ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
}

static void queue_play(GameApp *app) {
    app->start_after_cue=1;
    ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
}

static void return_to_menu(GameApp *app) {
    app->state=GAME_MENU;
    app->shortcut_autoplay=0;
    app->attract=0;
    app->menu_idle_samples=app->menu_focus_samples=0;
    app->start_after_cue=0;
    app->menu_cursor=app->selected;
    ui_audio_enter(&app->ui_audio,UI_BGM_MENU);
    ui_audio_trigger(&app->ui_audio,UI_SFX_BACK);
}

static void return_to_track_select(GameApp *app) {
    return_to_menu(app);
    app->state=GAME_TRACK_SELECT;
}

static const RgChart practice_chart[]={
    {3*RG_SAMPLE_RATE,0,0,0},{4*RG_SAMPLE_RATE,0,0,1},
    {5*RG_SAMPLE_RATE,0,0,2},{6*RG_SAMPLE_RATE,0,0,3},
    {7*RG_SAMPLE_RATE,0,0,1},{8*RG_SAMPLE_RATE,0,0,2},
    {12*RG_SAMPLE_RATE,0,0,0},{12*RG_SAMPLE_RATE,0,0,3},
    {14*RG_SAMPLE_RATE,0,0,1},{14*RG_SAMPLE_RATE,0,0,2},
    {16*RG_SAMPLE_RATE,0,0,0},{16*RG_SAMPLE_RATE,0,0,2},
    {18*RG_SAMPLE_RATE,0,0,1},{18*RG_SAMPLE_RATE,0,0,3},
    {22*RG_SAMPLE_RATE,0,RG_HOLD_NOTE,0},{24*RG_SAMPLE_RATE,0,RG_HOLD_NOTE,1},
    {26*RG_SAMPLE_RATE,0,RG_HOLD_NOTE,2},{28*RG_SAMPLE_RATE,0,RG_HOLD_NOTE,3}
};
static const uint16_t practice_length[]={RG_SAMPLE_RATE};
static const RgSong practice={.chart=practice_chart,.ids=practice_length,
    .chart_count=sizeof practice_chart/sizeof *practice_chart,.end_sample=30u*RG_SAMPLE_RATE};

static void begin_lesson(GameApp *app) {
    app->tutorial=1;
    app->shortcut_autoplay=app->attract=app->start_after_cue=0;
    start_song(app);
    rg_start(&app->game,&practice,app->judged);
    app->game.timing_samples=app->timing_ms*(int)(RG_SAMPLE_RATE/1000u);
    app->count_beat_samples=app->intro_delay=0;
    app->state=GAME_INTRO;
    ui_audio_enter(&app->ui_audio,UI_BGM_LESSON);
}
static void finish_lesson(GameApp *app) {
    app->tutorial=app->waiting_reveal=app->stray_input=0;
    app->feedback_until=app->combo_pulse_until=0;
    app->game.hold_mask=0;
    return_to_track_select(app);
    ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
}

static void return_to_title(GameApp *app) {
    if(app->attract){
        select_track(app,app->demo_return_track);
        app->selected=app->demo_return_mode;
    }
    app->tutorial=0;
    app->state=GAME_TITLE;
    app->shortcut_autoplay=app->attract=app->start_after_cue=0;
    app->menu_idle_samples=app->menu_focus_samples=app->result_wait_samples=0;
    app->resume_samples=app->feedback_until=app->combo_pulse_until=0;
    app->intro_delay=app->waiting_reveal=app->failed=0;
    app->celebrate_tier=app->celebrate_samples=0;
    app->splash_samples=0;
    app->menu_cursor=app->selected;
    ui_audio_enter(&app->ui_audio,UI_BGM_TITLE);
}

uint8_t game_app_filter_start(GameApp *app,uint8_t pressed,uint32_t now) {
    app->restart_fade=0;
    int splash=app->state==GAME_SPLASH_BOOT || app->state==GAME_SPLASH_PROJECT;
    unsigned any_held=pressed;
    for (unsigned i=0;i<BUTTON_COUNT;i++) any_held|=app->buttons[i].stable;
    if(app->state==GAME_TITLE && any_held)app->menu_idle_samples=0;
    if (!app->idle_initialized || any_held || app->state==GAME_TITLE || splash) {
        app->idle_initialized=1;
        app->last_input_ms=now;
    } else if (now-app->last_input_ms>=GAME_IDLE_TITLE_MS) {
        return_to_title(app);
        return 0;
    }
    const unsigned held=app->buttons[4].stable;
    if (held && !app->start_hold_active) {
        app->start_hold_active=1;
        app->start_hold_fired=0;
        app->start_hold_at=now;
        app->start_hold_state=(uint8_t)app->state;
        app->start_hold_short_sent=(uint8_t)(app->state!=GAME_PLAY || app->attract || app->tutorial);
        if (app->start_hold_short_sent) return pressed;
    }
    if (app->start_hold_active) {
        uint32_t elapsed=now-app->start_hold_at;
        pressed&=(uint8_t)~GAME_KEY_START;
        if (!held) app->start_hold_active=0;
        if (!app->start_hold_fired && elapsed>=10000u) {
            app->start_hold_fired=1;
            return_to_title(app);
            return 0;
        }
        if (!app->start_hold_fired && !app->start_hold_short_sent &&
            app->state==app->start_hold_state) {
            /* Consume the short action, keeping the global ten-second hold live. */
            if (!app->tutorial && app->state==GAME_PLAY) {
                if (elapsed>=GAME_RESTART_HOLD_MS) {
                    app->start_hold_short_sent=1;
                    start_song(app);
                    return 0;
                }
                if (held && elapsed>GAME_RESTART_FADE_MS)
                    app->restart_fade=(uint8_t)(((elapsed-GAME_RESTART_FADE_MS)*255u+
                        (GAME_RESTART_HOLD_MS-GAME_RESTART_FADE_MS)/2u)/
                        (GAME_RESTART_HOLD_MS-GAME_RESTART_FADE_MS));
            }
            if (!held) pressed|=GAME_KEY_START;
        }
    }
    return pressed;
}

static void calibration_input(GameApp *app,uint8_t pressed){
    Calibration *c=&app->cal;
    int done=c->count==CAL_TAPS;
    if((pressed&GAME_KEY_C) || (done && !c->unstable && (pressed&GAME_KEY_START))){
        if(!(pressed&GAME_KEY_C))app->timing_ms=c->suggested;
        app->state=GAME_OPTIONS;
        app->menu_cursor=OPTION_CALIBRATE;
        ui_audio_enter(&app->ui_audio,UI_BGM_MENU);
        return;
    }
    if(pressed&GAME_KEY_D){*c=(Calibration){0};return;}
    if(done || !(pressed&(GAME_KEY_A|GAME_KEY_B)) || c->clock<CAL_TARGET-CAL_WINDOW)return;
    uint32_t beat=(c->clock+CAL_PERIOD/2)/CAL_PERIOD;
    int delta=(int)c->clock-(int)(beat*CAL_PERIOD);
    if(beat==c->last_beat || delta < -CAL_WINDOW || delta>CAL_WINDOW)return;
    c->last_beat=beat;
    unsigned pos=c->count++;
    while(pos && c->offsets[pos-1]>delta){
        c->offsets[pos]=c->offsets[pos-1];--pos;
    }
    c->offsets[pos]=(int16_t)delta;
    if(c->count<CAL_TAPS)return;
    /* Raw timing relative to the audible beat, independent of old offset. */
    int median=(c->offsets[CAL_TAPS/2-1]+c->offsets[CAL_TAPS/2])/2;
    enum { SAMPLE_HZ=RG_SAMPLE_RATE };
    int consistent=0;
    for(unsigned i=0;i<CAL_TAPS;i++){
        int d=c->offsets[i]-median;
        if(d>=-SAMPLE_HZ/25 && d<=SAMPLE_HZ/25)++consistent;
    }
    c->unstable=consistent<10;
    int ms=(median*1000+(median<0?-SAMPLE_HZ/2:SAMPLE_HZ/2))/SAMPLE_HZ;
    if(ms>RG_TIMING_LIMIT_MS){ms=RG_TIMING_LIMIT_MS;c->limited=1;}
    if(ms< -RG_TIMING_LIMIT_MS){ms= -RG_TIMING_LIMIT_MS;c->limited=1;}
    c->suggested=(int8_t)ms;
}

static void options_buttons(GameApp *app,uint8_t pressed) {
    menu_buttons(app,&app->menu_cursor,OPTION_BACK,pressed,0);
    if (app->menu_cursor==OPTION_BACK) {
        if (pressed&GAME_KEY_START) {
            return_to_menu(app);
            app->menu_cursor=GAME_MENU_OPTIONS;
        }
        return;
    }
    if(app->menu_cursor==OPTION_LIMITER){
        if(pressed&GAME_KEY_START)app->limiter_off^=1u;
        else if(pressed&GAME_KEY_C)app->limiter_off=1;
        else if(pressed&GAME_KEY_D)app->limiter_off=0;
        else return;
        ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
        return;
    }
    if (app->menu_cursor==OPTION_VOLUME) {
        if (pressed&GAME_KEY_C) {
            if (app->volume>0) {
                app->volume-=GAME_VOLUME_STEP;
                ui_audio_trigger(&app->ui_audio,UI_SFX_SPEED_DOWN);
            } else ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
        } else if (pressed&GAME_KEY_D) {
            if (app->volume<GAME_VOLUME_LIMIT) {
                app->volume+=GAME_VOLUME_STEP;
                ui_audio_trigger(&app->ui_audio,UI_SFX_SPEED_UP);
            } else ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
        }
        return;
    }
    if (app->menu_cursor==OPTION_TIMING) {
        int step=(pressed&GAME_KEY_C) ? -1 : (pressed&GAME_KEY_D) ? 1 : 0;
        int timing=(pressed&GAME_KEY_START) ? 0 : app->timing_ms+step;
        if (timing < -RG_TIMING_LIMIT_MS || timing > RG_TIMING_LIMIT_MS) {
            ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
        } else if (timing!=app->timing_ms) {
            ui_audio_trigger(&app->ui_audio,timing>app->timing_ms ? UI_SFX_SPEED_UP : UI_SFX_SPEED_DOWN);
            app->timing_ms=(int8_t)timing;
        }
        return;
    }
    if(app->menu_cursor==OPTION_CALIBRATE){
        if(pressed&GAME_KEY_START){
            if(!app->volume){ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);return;}
            app->cal=(Calibration){0};
            app->state=GAME_CALIBRATION;
        }
        return;
    }
    if (app->menu_cursor==OPTION_SPEED) {
        uint8_t before=app->speed[app->selected];
        change_speed(app,pressed);
        uint8_t after=app->speed[app->selected];
        /* OPTIONS is a global speed preset; difficulty-screen C/D can
           still fine-tune an individual chart afterwards. */
        if (pressed&(GAME_KEY_C|GAME_KEY_D)) {
            for (unsigned i=0;i<GAME_SONG_COUNT;i++) app->speed[i]=after;
            for (unsigned track=0;track<GAME_TRACK_COUNT;track++)
                for (unsigned mode=0;mode<4;mode++) app->track_speed[track][mode]=after;
        }
        if (after!=before)
            ui_audio_trigger(&app->ui_audio,after>before ? UI_SFX_SPEED_UP : UI_SFX_SPEED_DOWN);
        else if (pressed&(GAME_KEY_C|GAME_KEY_D)) ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
        return;
    }
    unsigned enabled=app->autoplay;
    if (pressed&GAME_KEY_START) enabled^=1u;
    else if (pressed&GAME_KEY_C) enabled=0;
    else if (pressed&GAME_KEY_D) enabled=1;
    if (enabled!=app->autoplay) {
        app->autoplay=(uint8_t)enabled;
        ui_audio_trigger(&app->ui_audio,enabled ? UI_SFX_SPEED_UP : UI_SFX_SPEED_DOWN);
    } else if (pressed&(GAME_KEY_C|GAME_KEY_D)) {
        ui_audio_trigger(&app->ui_audio,UI_SFX_LIMIT);
    }
}

static int play_lane(GameApp *app,uint8_t lane) {
    uint16_t old_combo=app->game.combo;
    app->hit_until[lane]=app->game.sample+GAME_HIT_GLOW_SAMPLES;
    int judgement=rg_press(&app->game,lane);
    if (judgement) {
        /* Count each accepted head once, even if its hold later breaks. */
        if(!app->tutorial && !game_app_autoplay(app)){
            int error=app->game.hit_offset;
            app->timing_sum+=error;
            ++app->timed_hits;
            int threshold=(int)RG_SAMPLE_RATE/50;
            if(error<=-threshold)++app->fast;
            else if(error>=threshold)++app->slow;
        }
        app->feedback=(uint8_t)judgement;
        app->feedback_until=app->game.sample+GAME_FEEDBACK_SAMPLES;
        uint16_t combo=app->game.combo;
        if (combo!=old_combo && (combo==10u || combo==25u || (combo>=50u && combo%50u==0u)))
            app->combo_pulse_until=app->game.sample+GAME_COMBO_PULSE_SAMPLES;
    }
    return judgement;
}

static void play_manual_keys(GameApp *app,uint8_t pressed) {
    uint16_t max_before=app->game.max_combo;
    unsigned stray=0;
    for (uint8_t lane=0;lane<4;lane++) {
        if (!(pressed&(1u<<lane))) continue;
        int judgement=play_lane(app,lane);
        if (!judgement) stray=1;
    }
    /* Score valid lanes; an extra key breaks combo regardless of lane order.
       Extra presses do not inflate the chart note miss denominator. */
    if (stray) {
        app->stray_input=1;
        app->game.combo=0;
        app->game.max_combo=max_before;
        app->game.hit_offset=0;
        app->combo_pulse_until=0;
        app->feedback=FEEDBACK_MISS;
        app->feedback_until=app->game.sample+GAME_FEEDBACK_SAMPLES;
    }
}

/* Shared track switch preserves the active chart records and speeds. */
static void select_track(GameApp *app,unsigned track) {
    unsigned old=app->track;
    if (old==track) return;
    static const uint8_t defaults[]={3,5,6,5};
    for (unsigned i=0;i<4;i++) {
        app->track_best[old][i]=app->best_score[i];
        app->track_speed[old][i]=app->speed[i];
        app->best_score[i]=app->track_best[track][i];
        uint8_t speed=app->track_speed[track][i];
        app->speed[i]=speed ? speed : defaults[i];
    }
    app->track=(uint8_t)track;
    for (unsigned i=0;i<GAME_SONG_COUNT;i++)
        app->songs[i]=game_tracks[track].modes[i];
    app->selected=0;
    app->menu_focus_samples=0;
}

static void start_shortcut_autoplay(GameApp *app,uint8_t song) {
    app->selected=app->menu_cursor=song;
    app->shortcut_autoplay=1;
    app->start_after_cue=0;
    start_song(app);
}

static void start_next_test_song(GameApp *app) {
    select_track(app,GAME_TRACK_USER_TEST);
    uint8_t song=2u; /* catalog EXPERT */
    start_shortcut_autoplay(app,song);
}

void game_app_press(GameApp *app, uint8_t pressed) {
    if(pressed && app->state==GAME_TITLE)app->menu_idle_samples=0;
    if (app->tutorial) {
        if (pressed & GAME_KEY_START) {
            finish_lesson(app);
            return;
        }
        if (!app->waiting_reveal && (pressed&15u)) {
            uint16_t before=app->game.combo;
            play_manual_keys(app,pressed&15u);
            if (app->game.combo>before || app->game.hold_mask)
                ui_audio_trigger(&app->ui_audio,UI_SFX_MOVE);
        }
        return;
    }
    if(pressed && app->attract){
        return_to_title(app);
        if((pressed&GAME_KEY_START) || !(pressed&GAME_KEY_USER))return;
    }
    if (pressed & GAME_KEY_USER) {
        app->attract=0;
        start_next_test_song(app);
        return;
    }
    if (pressed && app->attract) {
        return_to_menu(app);
        return;
    }
    if (!pressed || app->start_after_cue) return;
    switch (app->state) {
    case GAME_INTRO:
        break;
    case GAME_SPLASH_BOOT:
    case GAME_SPLASH_PROJECT:
        if (pressed&GAME_KEY_START) return_to_title(app);
        break;
    case GAME_TITLE:
        if (pressed & GAME_KEY_START) {
            begin_lesson(app);
            ui_audio_trigger(&app->ui_audio,UI_SFX_TITLE);
        }
        break;
    case GAME_TRACK_SELECT:
        {
            uint8_t track=app->track;
            if (pressed&GAME_KEY_A) track=track ? track-1 : GAME_TRACK_COUNT-1;
            else if (pressed&GAME_KEY_B) track=track+1==GAME_TRACK_COUNT ? 0 : track+1;
            if (track!=app->track) {
                select_track(app,track);
                ui_audio_trigger(&app->ui_audio,UI_SFX_MOVE);
            }
        }
        if (pressed&GAME_KEY_START) {
            return_to_menu(app);
            ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
        } else if (pressed&GAME_KEY_C) {
            return_to_title(app);
            ui_audio_trigger(&app->ui_audio,UI_SFX_BACK);
        }
        break;
    case GAME_MENU: {
        unsigned cursor=app->menu_cursor;
        app->menu_idle_samples=0;
        move_cursor(&app->menu_cursor,pressed,GAME_MENU_BACK);
        if (app->menu_cursor<GAME_MENU_OPTIONS) {
            app->selected=app->menu_cursor;
            change_speed(app,pressed);
        }
        if (app->menu_cursor!=cursor) ui_audio_trigger(&app->ui_audio,UI_SFX_MOVE);
        if (pressed & GAME_KEY_START) {
            if (app->menu_cursor==GAME_MENU_OPTIONS) {
                app->state=GAME_OPTIONS;
                app->menu_cursor=OPTION_AUTOPLAY;
                ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
            }
            else if (app->menu_cursor==GAME_MENU_BACK) return_to_track_select(app);
            else queue_play(app);
        }
        break;
    }
    case GAME_CALIBRATION:
        calibration_input(app,pressed);
        break;
    case GAME_OPTIONS:
        options_buttons(app,pressed);
        break;
    case GAME_PLAY:
        if (app->waiting_reveal || app->intro_delay) break;
        if (pressed & GAME_KEY_START) {
            app->failed=FAIL_STOPPED;
            app->result_previous_best=app->best_score[app->selected];
            app->result_wait_samples=0;
            app->attract=0;
            app->menu_cursor=0;
            app->combo_pulse_until=0;
            app->state=GAME_RESULT;
            ui_audio_enter(&app->ui_audio,UI_BGM_RESULT);
            return;
        }
        if (game_app_count_in(app)) {
            int32_t first=(int32_t)app->game.song->chart[0].start;
            if (!game_app_autoplay(app) &&
                rg_judgment_sample(&app->game)>=first-(int32_t)RG_GOOD_SAMPLES)
                play_manual_keys(app,pressed);
            break;
        }
        if (pressed & GAME_KEY_START) {
            app->menu_cursor = 0;
            app->state = GAME_PAUSE;
            app->combo_pulse_until=0;
            ui_audio_enter(&app->ui_audio,UI_BGM_PAUSE);
            ui_audio_trigger(&app->ui_audio,UI_SFX_PAUSE);
        } else if (!app->resume_samples && !game_app_autoplay(app)) {
            play_manual_keys(app,pressed);
        }
        break;
    case GAME_PAUSE:
        menu_buttons(app,&app->menu_cursor,2u,pressed,1);
        if (pressed & GAME_KEY_START) {
            if (app->menu_cursor<=1u) queue_play(app);
            else return_to_track_select(app);
        }
        break;
    case GAME_CELEBRATE:
        if (pressed&GAME_KEY_START) finish_celebration(app);
        break;
    case GAME_RESULT:
        if (pressed&GAME_KEY_START) {
            app->result_wait_samples=0;
            return_to_track_select(app);
        }else if(pressed&GAME_KEY_D){
            app->result_wait_samples=0;
            queue_play(app);
        }else if((pressed&GAME_KEY_C) && !game_app_autoplay(app)){
            app->result_detail^=1u;
            ui_audio_trigger(&app->ui_audio,UI_SFX_MOVE);
        }
        break;
    }
}

static uint32_t preview_offset(GameApp *app) {
    const GameTrack *track=&game_tracks[app->track];
    const unsigned minute=60u*RG_SAMPLE_RATE;
    if (app->state==GAME_TRACK_SELECT) {
        const RgSong *song=app->songs[app->selected];
        unsigned beat=(28u*track->bpm+59u)/60u;
        unsigned start=2u*RG_SAMPLE_RATE+(beat*minute+track->bpm-1u)/track->bpm;
        app->preview_length=GAME_PREVIEW_LENGTH;
        return song->end_sample<start+GAME_PREVIEW_LENGTH ? song->chart[0].start : start;
    }
    app->preview_length=(track->highlight_beats*minute+track->bpm/2u)/track->bpm;
    /* Include note attacks rounded slightly before the beat by MIDI conversion. */
    return 2u*RG_SAMPLE_RATE+track->highlight_beat*minute/track->bpm-4u;
}
static int menu_audio(GameApp *app,int16_t *melody,int16_t *backing) {
    const int loop=app->state==GAME_MENU;
    uint32_t age=app->menu_focus_samples++;
    const unsigned delay=loop ? 0 : GAME_PREVIEW_DELAY;
    if (age<delay || (!loop && age>=delay+GAME_PREVIEW_LENGTH)) return 0;
    if (age==delay) {
        const RgSong *song=app->songs[app->selected];
        rg_preview_start(&app->preview,song,preview_offset(app));
    }
    if (app->preview.sample>=app->preview.song->end_sample) return 0;

    rg_audio(&app->preview,melody,backing);
    const unsigned fade=loop ? RG_SAMPLE_RATE/250u : RG_SAMPLE_RATE/8u;
    uint32_t elapsed=age-delay;
    uint32_t remaining=app->preview_length-elapsed;
    if (loop && remaining==1u) app->menu_focus_samples=0;
    uint32_t gain=elapsed<remaining ? elapsed : remaining;
    if (gain>fade) gain=fade;
    /* Preserve full song level between fades. Split the cue across the mono mix. */
    int32_t cue=ui_audio_cue_sample(&app->ui_audio);
    int32_t l=(int32_t)*melody*(int32_t)gain/(int32_t)fade+cue/2;
    int32_t r=(int32_t)*backing*(int32_t)gain/(int32_t)fade+(cue-cue/2);
    *melody=(int16_t)(l>32767?32767:l< -32768?-32768:l);
    *backing=(int16_t)(r>32767?32767:r< -32768?-32768:r);
    return 1;
}

static int32_t opening_tone(unsigned position,unsigned hz) {
    unsigned phase=position*hz%RG_SAMPLE_RATE;
    return (int32_t)(phase<RG_SAMPLE_RATE/2u ? phase : RG_SAMPLE_RATE-phase)-4000;
}

static void opening_jingle(unsigned sample,int16_t *melody,int16_t *backing) {
    enum { STEP=RG_SAMPLE_RATE*145u/1000u, PICKUP=RG_SAMPLE_RATE*120u/1000u,
           RESOLVE=4u*STEP, TAIL=RG_SAMPLE_RATE*610u/1000u };
    static const uint16_t rising[]={440,523,659,784};
    *melody=*backing=0;
    if (sample<PICKUP || sample>=PICKUP+RESOLVE+TAIL) return;
    unsigned elapsed=sample-PICKUP;
    if (elapsed<RESOLVE) {
        unsigned age=elapsed%STEP;
        unsigned env=age<96u ? age*(STEP-96u)/96u : STEP-age;
        *melody=(int16_t)(opening_tone(age,rising[elapsed/STEP])*(int32_t)env/(int32_t)STEP);
    } else {
        unsigned age=elapsed-RESOLVE;
        unsigned env=age<112u ? age*(TAIL-112u)/112u : TAIL-age;
        int32_t lead=opening_tone(age,880)*4+opening_tone(age,1047)+opening_tone(age,1319);
        int32_t bass=opening_tone(age,220)+opening_tone(age,330);
        *melody=(int16_t)(lead*(int32_t)env/(5*TAIL));
        *backing=(int16_t)(bass*(int32_t)env/(3*TAIL));
    }
}

static unsigned demo_track(GameApp *app) {
    /* xorshift32, with a one-based previous pick so zero means no history. */
    uint32_t x=app->demo_rng ^ app->last_input_ms;
    if(!x)x=0x9e3779b9u;
    x^=x<<13; x^=x>>17; x^=x<<5;
    app->demo_rng=x;
    unsigned skip=GAME_TRACK_COUNT>1 && app->demo_last_plus_one;
    unsigned pick=x%(GAME_TRACK_COUNT-skip);
    if(skip && pick+1u>=app->demo_last_plus_one)++pick;
    app->demo_last_plus_one=(uint8_t)(pick+1u);
    return pick;
}

void game_app_sample(GameApp *app, int16_t *melody, int16_t *backing) {
    if(app->state==GAME_TITLE && ++app->menu_idle_samples>=GAME_ATTRACT_DELAY){
        app->demo_return_track=app->track;
        app->demo_return_mode=app->selected;
        app->attract=1;
        select_track(app,demo_track(app));
        start_shortcut_autoplay(app,0); /* EASY */
        *melody=*backing=0;
        return;
    }
    if(app->state==GAME_CALIBRATION){
        Calibration *c=&app->cal;
        *melody=*backing=0;
        if(c->count==CAL_TAPS)return;
        unsigned time=c->clock++, phase=time%CAL_PERIOD;
        enum { LENGTH=RG_SAMPLE_RATE/25 };
        if(time>=CAL_FIRST && phase<LENGTH){
            unsigned angle=phase*1000u%RG_SAMPLE_RATE;
            int wave=(int)(angle<RG_SAMPLE_RATE/2 ? angle : RG_SAMPLE_RATE-angle)-RG_SAMPLE_RATE/4;
            int gain=phase<32 ? phase*(LENGTH-32)/32 : LENGTH-phase;
            *melody=(int16_t)(wave*gain/LENGTH);
        }
        return;
    }
    if (app->state==GAME_SPLASH_BOOT || app->state==GAME_SPLASH_PROJECT) {
        *melody=*backing=0;
        if (++app->splash_samples>=GAME_SPLASH_SAMPLES) {
            if (app->state==GAME_SPLASH_BOOT) {
                app->state=GAME_SPLASH_PROJECT;
                app->splash_samples=0;
            } else return_to_title(app);
        }
        return;
    }
    if (app->state==GAME_CELEBRATE) {
        int16_t ui=ui_audio_sample(&app->ui_audio);
        *melody=(int16_t)(ui/2); *backing=(int16_t)(ui-*melody);
        if (++app->celebrate_samples>=game_app_celebration_duration(app->celebrate_tier))
            finish_celebration(app);
        return;
    }
    if (app->state==GAME_INTRO || (app->state==GAME_PLAY && app->waiting_reveal)) {
        *melody=*backing=0;
        if (app->state==GAME_INTRO) {
            if (app->tutorial) {
                if (++app->intro_samples>=GAME_GUIDE_NOTICE) app->state=GAME_PLAY;
                return;
            }
            opening_jingle(app->intro_samples,melody,backing);
            if (++app->intro_samples>=GAME_INTRO_CARD_SAMPLES) {
                count_begin(app);
                app->state=GAME_PLAY;
            }
        }
        return;
    }
    if (app->state==GAME_PLAY && app->intro_delay) {
        --app->intro_delay;
        *melody=*backing=0;
        return;
    }
    if (game_app_count_in(app)) {
        enum { BEEP_LENGTH=RG_SAMPLE_RATE*55u/1000u };
        unsigned elapsed=count_elapsed(app);
        unsigned within=elapsed%app->count_beat_samples;
        int beep=0;
        if (within<BEEP_LENGTH) {
            unsigned hz=elapsed<app->count_beat_samples ? 1200u : 900u;
            unsigned phase=within*hz%RG_SAMPLE_RATE;
            int wave=(int)(phase<RG_SAMPLE_RATE/2u ? phase : RG_SAMPLE_RATE-phase)-4000;
            unsigned envelope=within<64u ? within*(BEEP_LENGTH-64u)/64u : BEEP_LENGTH-within;
            beep=wave*(int)envelope/(int)BEEP_LENGTH;
        }
        if(app->pre_roll){
            --app->pre_roll;
            *melody=*backing=(int16_t)beep;
            return;
        }
        /* A legitimate early hit must sound and its hold must be tracked during beat four. */
        uint8_t held=0;
        for (unsigned lane=0;lane<4;lane++) held|=(uint8_t)(app->buttons[lane].stable<<lane);
        if (app->game.hold_mask) {
            uint16_t misses=app->game.miss;
            rg_update_holds(&app->game,held);
            if (app->game.miss!=misses) {
                app->feedback=FEEDBACK_MISS;
                app->feedback_until=app->game.sample+GAME_FEEDBACK_SAMPLES;
            }
        }
        rg_audio(&app->game,melody,backing);
        *melody=(int16_t)(*melody+beep);
        *backing=(int16_t)(*backing+beep);
        return;
    }
    if(app->state==GAME_PLAY && app->pre_roll){
        --app->pre_roll;
        *melody=*backing=0;
        return;
    }
    if (app->state != GAME_PLAY) {
        if ((app->state==GAME_MENU || app->state==GAME_TRACK_SELECT) &&
            !app->start_after_cue && menu_audio(app,melody,backing)) return;
        if (app->state==GAME_RESULT && app->attract && --app->result_wait_samples==0u) {
            return_to_menu(app);
            *melody=*backing=0;
            return;
        }
        int16_t ui=ui_audio_sample(&app->ui_audio);
        if (app->state==GAME_RESULT && !app->attract && app->result_wait_samples && --app->result_wait_samples==0u) {
            return_to_track_select(app);
            *melody=*backing=0;
            return;
        }
        /* Finish the confirmation before starting or unfreezing the song clock. */
        if (app->start_after_cue && !app->ui_audio.cue) {
            app->start_after_cue=0;
            ui=0;
            if (app->state==GAME_PAUSE && app->menu_cursor==0u) {
                app->resume_samples=RG_SAMPLE_RATE;
                app->state=GAME_PLAY;
            } else start_song(app);
        }
        *melody=(int16_t)(ui/2);
        *backing=(int16_t)(ui-*melody);
        return;
    }
    if (app->resume_samples) {
        *melody = *backing = 0;
        --app->resume_samples;
        return;
    }
    if (game_app_autoplay(app)) {
        const RgSong *song=app->game.song;
        while (app->next_auto_note<song->chart_count) {
            const RgChart *note=&song->chart[app->next_auto_note];
            if (note->start>app->game.sample) break;
            if (note->lane<4) play_lane(app,note->lane);
            ++app->next_auto_note;
        }
    }
    uint16_t missed=app->game.miss;
    if (app->game.hold_mask) {
        uint8_t held=15u;
        if (!game_app_autoplay(app)) {
            held=0;
            for (unsigned lane=0;lane<4;lane++)
                held|=(uint8_t)(app->buttons[lane].stable<<lane);
        }
        uint16_t before=app->game.combo;
        uint8_t completed=rg_update_holds(&app->game,held);
        if (app->tutorial && completed) {
            app->feedback=(completed&app->game.hold_perfect) ? FEEDBACK_PERFECT : FEEDBACK_GOOD;
            app->feedback_until=app->game.sample+GAME_FEEDBACK_SAMPLES;
            ui_audio_trigger(&app->ui_audio,UI_SFX_CONFIRM);
        }
        for (unsigned lane=0;lane<4;lane++)
            if (completed&(1u<<lane)) app->hit_until[lane]=app->game.sample+GAME_HIT_GLOW_SAMPLES;
        uint16_t combo=app->game.combo;
        if (combo>before && ((before<10u && combo>=10u) || (before<25u && combo>=25u) ||
                             combo/50u>before/50u))
            app->combo_pulse_until=app->game.sample+GAME_COMBO_PULSE_SAMPLES;
    }
    rg_audio(&app->game, melody, backing);
    if (missed!=app->game.miss) {
        app->combo_pulse_until=0;
        app->feedback=FEEDBACK_MISS;
        app->feedback_until=app->game.sample+GAME_FEEDBACK_SAMPLES;
    }
    if (app->tutorial) {
        unsigned left=practice.end_sample-app->game.sample;
        int ui=ui_audio_sample(&app->ui_audio);
        if (left<4000u) ui=ui*(int)left/4000;
        *melody=ui/2; *backing=ui-*melody;
        if (!left) finish_lesson(app);
        return;
    }
    if(app->attract){
        unsigned end=app->game.song->chart[0].start+GAME_DEMO_LENGTH;
        if(end>app->game.song->end_sample)end=app->game.song->end_sample;
        if(app->game.sample>=end){
            return_to_title(app);
            *melody=*backing=0;
            return;
        }
        int fade=RG_SAMPLE_RATE/2, left=(int)(end-app->game.sample);
        if(left<fade){
            *melody=(int16_t)((int)*melody*left/fade);
            *backing=(int16_t)((int)*backing*left/fade);
        }
        return;
    }
    if (app->game.sample >= app->game.song->end_sample) {
        uint32_t *best = &app->best_score[app->selected];
        app->result_previous_best=*best;
        /* Compare the score before rounding to the visible tenth of a percent. */
        unsigned count=app->game.song->chart_count;
        if (!count || app->game.score < GAME_CLEAR_PERCENT*count) {
            app->failed=FAIL_ACCURACY;
            app->celebrate_tier=0;
            app->combo_pulse_until=0;
            finish_celebration(app);
            ui_audio_enter(&app->ui_audio,UI_BGM_RESULT);
            return;
        }
        if (!game_app_autoplay(app) && app->game.score > *best) *best = app->game.score;
        app->menu_cursor=0;
        app->state=GAME_CELEBRATE;
        app->celebrate_tier=!app->stray_input && count && app->game.perfect==count ? CELEBRATE_ALL_PERFECT :
            !app->stray_input && count && app->game.max_combo==count ? CELEBRATE_FULL_COMBO : CELEBRATE_CLEAR;
        app->celebrate_samples=0;
        app->result_wait_samples=0;
        ui_audio_enter(&app->ui_audio,UI_BGM_RESULT);
        ui_audio_trigger(&app->ui_audio,app->celebrate_tier==CELEBRATE_ALL_PERFECT ? UI_SFX_ALL_PERFECT :
            app->celebrate_tier==CELEBRATE_FULL_COMBO ? UI_SFX_FULL_COMBO : UI_SFX_CLEAR);
    }
}

/* Brief crest, smooth decay, then a quiet interval before the next beat.
   Phase in thousandths. The crest survives 32 ms LED sampling at high BPM. */
static unsigned beat_envelope(unsigned phase){
    if(phase>=998u)return 1000u;
    if(phase>=920u)return (phase-920u)*1000u/78u;
    if(phase<=140u)return 1000u;
    if(phase>=500u)return 0;
    unsigned t=(500u-phase)*1000u/360u;
    return t*t*(3000u-2u*t)/1000000u;
}

uint16_t game_app_beat_led(const GameApp *app) {
    const uint16_t bpm=(uint16_t)pack_bpm(app);
    const uint32_t lead_in=2u*RG_SAMPLE_RATE, minute=60u*RG_SAMPLE_RATE;
    if (app->state!=GAME_PLAY || app->resume_samples || app->game.sample<lead_in) return 0;
    /* Quarter-note pulses on the song clock, with a stronger downbeat.
       Reduce before multiplying to keep the phase valid on long songs. */
    unsigned bar=((app->game.sample-lead_in)%(4u*minute))*bpm%(4u*minute);
    unsigned phase=bar%minute;
    unsigned smooth=beat_envelope(phase/(minute/1000u));
    unsigned peak=(bar<minute/2u || bar>=minute*3u+minute/2u)?1000u:880u;
    return (uint16_t)(smooth*peak/1000u);
}

uint16_t game_app_menu_beat_led(const GameApp *app) {
    if(app->state==GAME_TITLE || app->state==GAME_OPTIONS || app->state==GAME_RESULT ||
       app->state==GAME_PAUSE || app->state==GAME_CELEBRATE || app->start_after_cue ||
       (app->state==GAME_TRACK_SELECT && (app->menu_focus_samples<GAME_PREVIEW_DELAY ||
        app->menu_focus_samples>=GAME_PREVIEW_DELAY+GAME_PREVIEW_LENGTH)))
        return (uint16_t)beat_envelope(ui_beat_phase(&app->ui_audio));
    if (app->state==GAME_TRACK_SELECT || app->state==GAME_MENU) {
        const unsigned minute=60u*RG_SAMPLE_RATE;
        unsigned age=app->menu_focus_samples;
        if(app->state==GAME_TRACK_SELECT){
            if(age<GAME_PREVIEW_DELAY || age>=GAME_PREVIEW_DELAY+GAME_PREVIEW_LENGTH)return 0;
            age-=GAME_PREVIEW_DELAY;
        }
        unsigned phase=(age%minute)*pack_bpm(app)%minute;
        return (uint16_t)beat_envelope(phase/(minute/1000u));
    }
    return 0;
}

uint32_t game_app_lookahead(const GameApp *app) {
    if (app->tutorial) return 2u*RG_SAMPLE_RATE;
    static const uint16_t milliseconds[GAME_SPEED_LEVELS] = {2800,2400,2000,1700,1400,1150,950
        ,800,650,500,460,420,380,340,300
    };
    return (RG_SAMPLE_RATE/1000u)*milliseconds[app->speed[app->selected]-1u];
}

uint16_t game_app_accuracy(const GameApp *app) {
    uint32_t count = app->game.song->chart_count;
    if (!count) return 0;
    uint32_t rounded=(app->game.score*10u+count/2u)/count;
    /* Do not round up across a rank boundary. */
    unsigned boundary=app->game.score<80u*count ? 80u : app->game.score<85u*count ? 85u : app->game.score<95u*count ? 95u : 101u;
    if(rounded>=boundary*10u)rounded=boundary*10u-1u;
    return (uint16_t)rounded;
}

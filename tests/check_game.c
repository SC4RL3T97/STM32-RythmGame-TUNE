#include "game_app.h"
#include "save_store.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t judged[8192];

static void advance(GameApp *app,uint32_t count) {
    int16_t melody,backing;
    while (count--) game_app_sample(app,&melody,&backing);
}

static void finish_guide(GameApp *app) {
    assert(app->tutorial && app->state==GAME_INTRO);
    advance(app,GAME_GUIDE_NOTICE-1);
    assert(app->state==GAME_INTRO && !app->game.sample);
    advance(app,1);
    assert(app->tutorial && app->state==GAME_PLAY && app->waiting_reveal);
    game_app_reveal_complete(app);
    advance(app,30u*RG_SAMPLE_RATE);
    assert(!app->tutorial && app->state==GAME_TRACK_SELECT);
}
static void prepare(GameApp *app,unsigned track,unsigned mode,int automatic) {
    game_app_init(app,game_tracks[0].modes,judged);
    game_app_press(app,GAME_KEY_START); /* skip splash */
    game_app_press(app,GAME_KEY_START);
    finish_guide(app);
    for (unsigned i=0;i<track;i++) game_app_press(app,GAME_KEY_B);
    assert(app->track==track);
    game_app_press(app,GAME_KEY_START);
    for (unsigned i=0;i<mode;i++) game_app_press(app,GAME_KEY_B);
    assert(app->selected==mode);
    app->autoplay=(uint8_t)automatic;
    game_app_press(app,GAME_KEY_START);
    for (unsigned i=0;app->state!=GAME_INTRO && i<RG_SAMPLE_RATE;i++) advance(app,1);
    assert(app->state==GAME_INTRO && app->game.song==game_tracks[track].modes[mode]);
    advance(app,GAME_INTRO_CARD_SAMPLES);
    assert(app->state==GAME_PLAY && app->waiting_reveal);
    assert(game_app_count_led(app)==0 && !game_app_spectrum_allowed(app));
    game_app_reveal_complete(app);
    assert(game_app_count_led(app)==0 && !game_app_spectrum_allowed(app));
    advance(app,RG_SAMPLE_RATE);
    assert(game_app_count_in(app)==4);
}

static void autoplay(void) {
    for (unsigned track=0;track<GAME_TRACK_COUNT;track++)
        for (unsigned mode=0;mode<GAME_MENU_OPTIONS;mode++) {
            GameApp app;
            prepare(&app,track,mode,1);
            const RgSong *song=app.game.song;
            uint32_t last=0;
            for(unsigned n=0;n<song->note_count;n++){
                uint32_t end=song->notes[n].start+song->notes[n].length;
                if(end>last)last=end;
            }
            for(unsigned i=0;i<song->chart_count;i++){
                const RgChart *c=&song->chart[i];
                uint32_t tail=c->start+rg_hold_length(song,c);
                if(tail>last)last=tail;
            }
            assert(song->end_sample==last+RG_SAMPLE_RATE*2/5);
            for (unsigned beat=4;beat;beat--) {
                assert(game_app_count_in(&app)==beat);
                assert(game_app_count_led(&app)==255u && !game_app_spectrum_allowed(&app));
                unsigned pulse=RG_SAMPLE_RATE*110u/1000u;
                advance(&app,pulse/2u);
                assert(game_app_count_led(&app)==127u);
                advance(&app,pulse-pulse/2u);
                assert(game_app_count_led(&app)==0);
                advance(&app,app.count_beat_samples-pulse);
            }
            assert(game_app_count_in(&app)==0 && game_app_count_led(&app)==0);
            assert(app.game.sample+game_app_lookahead(&app)==song->chart[0].start+app.pre_roll);
            advance(&app,app.pre_roll);
            if(app.game.sample<2u*RG_SAMPLE_RATE)advance(&app,2u*RG_SAMPLE_RATE-app.game.sample);
            assert(!game_app_spectrum_allowed(&app));
            advance(&app,app.pre_roll+app.game.song->end_sample-app.game.sample);
            assert(app.state==GAME_CELEBRATE && app.celebrate_tier==CELEBRATE_ALL_PERFECT && !app.game.miss);
            advance(&app,game_app_celebration_duration(app.celebrate_tier));
            assert(app.state==GAME_RESULT && !app.game.miss);
            assert(app.game.perfect==app.game.song->chart_count);
            assert(!app.best_score[mode]);
        }
}
static void manual(void) {
    unsigned early_charts=0;
    for(unsigned track=0;track<GAME_TRACK_COUNT;track++)
        for(unsigned mode=0;mode<GAME_MENU_OPTIONS;mode++) {
            GameApp app;
            prepare(&app,track,mode,0);
            const RgSong *song=app.game.song;
            uint32_t release[4]={0};
            unsigned next=0;
            int early=song->chart[0].start==2u*RG_SAMPLE_RATE;
            if (early) ++early_charts;
            const uint32_t first=song->chart[0].start;
            advance(&app,app.pre_roll+first-(early ? 800u : 0u)-app.game.sample);
            while (app.state==GAME_PLAY) {
                uint8_t hits=0;
                uint32_t t=app.game.sample;
                for (unsigned lane=0;lane<4;lane++)
                    app.buttons[lane].stable=t<release[lane];
                while (next<song->chart_count) {
                    const RgChart *c=&song->chart[next];
                    uint32_t target=c->start-(early && c->start==first ? 800u : 0u);
                    if (target!=t) break;
                    ++next;
                    hits|=1u<<c->lane;
                    unsigned hold=rg_hold_length(song,c);
                    release[c->lane]=hold ? c->start+hold : t+1;
                    app.buttons[c->lane].stable=1;
                }
                if (hits) game_app_press(&app,hits);
                advance(&app,1);
            }
            assert(next==song->chart_count && app.state==GAME_CELEBRATE);
            assert(app.celebrate_tier==CELEBRATE_ALL_PERFECT);
            advance(&app,game_app_celebration_duration(app.celebrate_tier));
            assert(app.state==GAME_RESULT);
            assert(!app.game.miss && app.game.perfect==song->chart_count);
            assert(app.best_score[mode]==100u*song->chart_count);
        }

    printf("PASS: %u manual charts, including %u early first-note charts\n",GAME_TRACK_COUNT*GAME_MENU_OPTIONS,early_charts);
}
int main(void){autoplay();manual();return 0;}

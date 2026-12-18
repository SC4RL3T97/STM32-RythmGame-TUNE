#ifndef DISPLAY_H
#define DISPLAY_H
#include "game_app.h"
#include "tft_ili9341.h"
#include "oled_ssd1306.h"
#define LANE_TOP 0
#define LANE_HEIGHT 207
#define HIT_LINE 194
#define FFT_SAMPLES 128

typedef struct {
    uint8_t rows[4][LANE_HEIGHT];
    uint8_t beam[4], hit_glow[4], feedback_glow, combo_glow, judgement_light;
    uint8_t keys, state, song, speed, ready, countdown, feedback, progress, menu_cursor;
    uint8_t autoplay, attract, volume, limiter_off, new_record, full_combo, failed;
    int8_t timing_ms;
    uint8_t stars;
    uint8_t track;
    uint8_t detail;
    char best_rank[3];
    uint16_t fast, slow, timed_hits;
    int16_t mean_ms;
    uint8_t cal_count, cal_pulse, cal_ready, cal_unstable, cal_limited;
    int8_t cal_suggested;
    uint8_t lesson, target, holding, restart_fade;
    uint32_t focus_samples;
    uint8_t opening_ready, count_led; /* 0–112: sample-clock white count-in pulse */
    uint16_t intro_samples, celebrate_samples, splash_samples;
    uint8_t celebrate_tier;
    int16_t hit_offset;
    uint32_t score, best, previous_best;
    uint16_t note_count;
    uint16_t run_id, combo, max_combo, perfect, good, miss, accuracy;
} GameFrame;

void game_frame(GameFrame *frame, const GameApp *app);
void display_budget(uint32_t (*clock_ms)(void),uint32_t deadline,unsigned pressure);
void display_repair(TftBus *tft);
void display_init(TftBus *tft);
void display_frame(TftBus *tft, const GameFrame *frame, uint32_t now_ms);
int display_game_revealed(void);
int display_transition_active(const GameFrame *frame);
enum { OLED_SCENE_BLANK=0, OLED_SCENE_READY=1, OLED_SCENE_SPECTRUM=2,
       OLED_SCENE_STATUS=256, OLED_SCENE_TITLE=512 };
unsigned oled_scene_key(const GameFrame *frame,int transitioning);
void oled_status_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES],const GameFrame *frame,uint32_t elapsed_ms);
void oled_play_title(uint8_t *p,unsigned track);
void oled_title_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES],unsigned track,unsigned song,uint32_t elapsed_ms);
void oled_prompt_render(uint8_t *p,const GameFrame *f,uint32_t ms);
void oled_ready_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES],uint32_t elapsed_ms);
void spectrum_reset(void);
void spectrum_render(uint8_t pixels[OLED_COLUMNS*OLED_PAGES], const int16_t samples[FFT_SAMPLES]);
#endif

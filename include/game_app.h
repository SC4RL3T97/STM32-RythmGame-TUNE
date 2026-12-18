#ifndef GAME_APP_H
#define GAME_APP_H
#include "rhythm.h"
#include "buttons.h"
#include "ui_audio.h"

typedef enum { GAME_MENU, GAME_PLAY, GAME_PAUSE, GAME_RESULT, GAME_OPTIONS, GAME_TITLE, GAME_TRACK_SELECT, GAME_INTRO
    , GAME_CELEBRATE, GAME_SPLASH_BOOT, GAME_SPLASH_PROJECT, GAME_CALIBRATION
} GameState;
enum { GAME_SONG_COUNT=5,
       GAME_MENU_OPTIONS=
       ALL_SONGS ? 3 : 4
};
enum { GAME_MENU_BACK=GAME_MENU_OPTIONS+1 };
enum { CAL_TAPS=16, CAL_PERIOD=RG_SAMPLE_RATE/2, CAL_FIRST=RG_SAMPLE_RATE,
       CAL_TARGET=CAL_FIRST+4*CAL_PERIOD, CAL_WINDOW=RG_SAMPLE_RATE*15/100 };
typedef struct {
    uint32_t clock, last_beat;
    int16_t offsets[CAL_TAPS];
    int8_t suggested;
    uint8_t count, unstable, limited;
} Calibration;
#include "catalog_generated.h"
typedef struct {
    const char *title,*author,*author2;
    uint16_t bpm, highlight_beat, highlight_beats;
    const RgSong *modes[GAME_SONG_COUNT];
} GameTrack;
extern const GameTrack game_tracks[GAME_TRACK_COUNT];
enum { OPTION_AUTOPLAY, OPTION_VOLUME, OPTION_TIMING,
       OPTION_SPEED, OPTION_CALIBRATE, OPTION_LIMITER,
       OPTION_BACK };
enum { GAME_VOLUME_STEP=10, GAME_VOLUME_DEFAULT=50, GAME_VOLUME_MAX=100,
       GAME_VOLUME_LIMIT=GAME_VOLUME_MAX
};
enum { GAME_KEY_A=1u, GAME_KEY_B=2u, GAME_KEY_C=4u, GAME_KEY_D=8u, GAME_KEY_START=16u, GAME_KEY_USER=32u };
enum { FEEDBACK_NONE, FEEDBACK_GOOD, FEEDBACK_PERFECT, FEEDBACK_MISS };
enum { FAIL_STOPPED=1, FAIL_ACCURACY=2 };
#define GAME_CLEAR_PERCENT 80u
enum { CELEBRATE_CLEAR=1, CELEBRATE_FULL_COMBO, CELEBRATE_ALL_PERFECT };
#define GAME_FEEDBACK_SAMPLES (RG_SAMPLE_RATE / 2u)
#define GAME_HIT_GLOW_SAMPLES (RG_SAMPLE_RATE / 6u)
#define GAME_COMBO_PULSE_SAMPLES (RG_SAMPLE_RATE * 2u / 5u)
#define GAME_PREVIEW_DELAY (RG_SAMPLE_RATE * 3u / 4u)
#define GAME_PREVIEW_LENGTH (RG_SAMPLE_RATE * 12u)
#define GAME_GUIDE_NOTICE (RG_SAMPLE_RATE * 3u / 2u)
#define GAME_ATTRACT_DELAY (RG_SAMPLE_RATE * 30u)
#define GAME_DEMO_LENGTH (RG_SAMPLE_RATE * 30u)
#define GAME_ATTRACT_RESULT (RG_SAMPLE_RATE * 5u)
#define GAME_SPEED_LEVELS 15u
#define GAME_INTRO_CARD_SAMPLES (RG_SAMPLE_RATE*3u)
#define GAME_SPLASH_SAMPLES (RG_SAMPLE_RATE*3u)
#define GAME_IDLE_TITLE_MS 300000u
#define GAME_RESTART_FADE_MS 1000u
#define GAME_RESTART_HOLD_MS 2000u

typedef struct {
    RgGame game, preview;
    UiAudio ui_audio;
    ButtonState buttons[BUTTON_COUNT];
    const RgSong *songs[GAME_SONG_COUNT];
    uint8_t *judged;
    uint32_t best_score[GAME_SONG_COUNT], resume_samples, feedback_until;
    uint32_t preview_length, menu_idle_samples, menu_focus_samples, result_previous_best;
    uint32_t hit_until[4], combo_pulse_until, result_wait_samples;
    uint16_t next_auto_note, run_id;
    GameState state;
    uint8_t selected, speed[GAME_SONG_COUNT], feedback, menu_cursor, start_after_cue;
    uint8_t autoplay, shortcut_autoplay, attract, volume, limiter_off;
    int8_t timing_ms;
    uint16_t intro_samples, intro_delay;
    uint16_t count_beat_samples;
    int32_t count_origin;
    uint32_t pre_roll;
    uint32_t track_best[GAME_SLOT_COUNT][4];
    uint8_t track_speed[GAME_SLOT_COUNT][4];
    uint32_t demo_rng;
    uint8_t demo_last_plus_one, demo_return_track, demo_return_mode, result_detail;
    uint16_t fast, slow, timed_hits;
    int32_t timing_sum;
    uint8_t slot_revision[GAME_SLOT_COUNT];
    uint8_t track;
    Calibration cal;
    uint8_t waiting_reveal, failed;
    uint16_t celebrate_samples, splash_samples;
    uint8_t celebrate_tier, stray_input;
    uint8_t tutorial;
    uint32_t start_hold_at, last_input_ms;
    uint8_t idle_initialized, restart_fade;
    uint8_t start_hold_active, start_hold_fired, start_hold_short_sent, start_hold_state;
} GameApp;

static inline unsigned game_output_volume(const GameApp *app) {
    return app->volume;
}

static inline int game_app_autoplay(const GameApp *app) {
    if (app->tutorial) return 0;
    return app->autoplay || app->shortcut_autoplay;
}

void game_app_init(GameApp *app, const RgSong *const songs[GAME_SONG_COUNT], uint8_t *judged);
/* The audio backend owns the mutable app state. */
void game_app_press(GameApp *app, uint8_t pressed);
/* Called after debouncing; handles START short/long without affecting lane input. */
uint8_t game_app_filter_start(GameApp *app,uint8_t pressed,uint32_t now);
void game_app_sample(GameApp *app, int16_t *melody, int16_t *backing);
void game_app_reveal_complete(GameApp *app);
unsigned game_app_celebration_duration(unsigned tier);
unsigned game_app_count_in(const GameApp *app);
/* White LED envelope on the exact sample clock of the four audio ticks. */
uint8_t game_app_count_led(const GameApp *app);
int game_app_spectrum_allowed(const GameApp *app);
uint32_t game_app_lookahead(const GameApp *app);
uint16_t game_app_beat_led(const GameApp *app);
uint16_t game_app_menu_beat_led(const GameApp *app);
/* Weighted accuracy in tenths of a percent, 0–1000. */
uint16_t game_app_accuracy(const GameApp *app);
#endif

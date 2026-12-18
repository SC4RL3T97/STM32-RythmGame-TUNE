#ifndef UI_AUDIO_H
#define UI_AUDIO_H
#include <stdint.h>

typedef enum { UI_BGM_MENU, UI_BGM_PAUSE, UI_BGM_RESULT, UI_BGM_TITLE, UI_BGM_LESSON } UiBgm;
typedef enum {
    UI_SFX_NONE, UI_SFX_MOVE, UI_SFX_SPEED_DOWN, UI_SFX_SPEED_UP, UI_SFX_LIMIT,
    UI_SFX_CONFIRM, UI_SFX_PAUSE, UI_SFX_BACK, UI_SFX_TITLE,
    UI_SFX_CLEAR, UI_SFX_FULL_COMBO, UI_SFX_ALL_PERFECT
} UiSfx;

typedef struct {
    uint32_t phase, increment;
    uint16_t elapsed, remaining;
} UiTone;

typedef struct {
    UiTone lead, bass, harmony, effect;
    uint16_t ticks_left, music_gain;
    uint8_t music_step, effect_step;
    uint8_t percussion_kind;
    uint32_t percussion_phase, percussion_noise;
    UiBgm track;
    UiSfx cue;
} UiAudio;

unsigned ui_beat_phase(const UiAudio *audio);
void ui_audio_enter(UiAudio *audio, UiBgm track);
void ui_audio_trigger(UiAudio *audio, UiSfx cue);
int16_t ui_audio_sample(UiAudio *audio);
int16_t ui_audio_cue_sample(UiAudio *audio);
#endif

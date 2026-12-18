#ifndef RHYTHM_H
#define RHYTHM_H
#include <stdint.h>
#include <stddef.h>
#define RG_SAMPLE_RATE 16000u
#define RG_LEAD_VOICES 8u
#define RG_BASS_VOICES 3u
#define RG_DRUM_VOICES 5u
#define RG_VOICES (RG_LEAD_VOICES+RG_BASS_VOICES+RG_DRUM_VOICES)
#define RG_PENDING_NOTES 32u
#define RG_TIMED_NOTES 0x8000u
#define RG_HOLD_NOTE 0x4000u
#define RG_NOTE_COUNT_MASK 0x3fffu

#define RG_MANUAL_NOTE 0x80u
#define RG_DRUM_DYNAMIC 0x80u /* velocity byte, not part byte */
#define RG_AUTO_MELODY 3u
#define RG_PERFECT_SAMPLES 1120u
#define RG_GOOD_SAMPLES 1600u /* exclusive: +/-100 ms is MISS */
#define RG_TIMING_LIMIT_MS 50
#define RG_TAP_COOLDOWN_SAMPLES (RG_SAMPLE_RATE*55u/1000u)
#define RG_STRAY_COOLDOWN_SAMPLES RG_GOOD_SAMPLES
#define RG_MASH_COOLDOWN_SAMPLES (RG_SAMPLE_RATE*180u/1000u)

/* Song data is immutable; all supported start times and lengths fit exactly. */
typedef struct {
    uint32_t start:22, pitch:7, part:3;
    uint32_t length:24, velocity:8;
    uint32_t step;
} RgNote;
_Static_assert(sizeof(RgNote)==12,"packed song record");
typedef struct { uint32_t start; uint16_t first, count; uint8_t lane; } RgChart;
typedef struct { const RgNote *notes; uint16_t note_count; const RgChart *chart; uint16_t chart_count; const uint16_t *ids; uint32_t end_sample; const uint8_t *manual_notes; uint8_t stars; } RgSong;
typedef struct { uint32_t phase, step, end, age, noise; uint8_t part, pitch, used, gain; int16_t last, bridge; } RgVoice;
typedef struct { const RgSong *song; uint32_t sample, score; uint16_t combo, max_combo, perfect, good, miss, next_bg, next_miss; uint32_t active; RgVoice voice[RG_VOICES]; uint8_t *judged;
    struct { uint32_t sample; uint16_t note; } pending[RG_PENDING_NOTES];
    uint32_t hold_end[4], hold_pass[4], lane_accept_after[4];
    uint8_t hold_mask, hold_perfect;
    unsigned pending_count; int16_t hit_offset, timing_samples; uint8_t preview, automatic; uint16_t reduction; } RgGame;
static inline int32_t rg_judgment_sample(const RgGame *g) {
    return (int32_t)g->sample-g->timing_samples;
}
/* All calls, including audio, need serialization by the integration layer. */
void rg_start(RgGame *g, const RgSong *song, uint8_t *judged);
void rg_preview_start(RgGame *g,const RgSong *song,uint32_t sample);
static inline unsigned rg_hold_length(const RgSong *song,const RgChart *note) {
    return note->count&RG_HOLD_NOTE ? song->ids[note->first+(note->count&RG_NOTE_COUNT_MASK)] : 0u;
}
int rg_can_press(const RgGame *g,uint8_t lane);
void rg_reject_press(RgGame *g,uint8_t lane);
int rg_press(RgGame *g, uint8_t lane);
uint8_t rg_update_holds(RgGame *g,uint8_t held);
void rg_audio(RgGame *g, int16_t *melody, int16_t *backing);
int16_t rg_mix_mono(int16_t melody,int16_t backing);
#endif

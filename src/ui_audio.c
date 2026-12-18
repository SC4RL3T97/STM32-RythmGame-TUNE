#include "ui_audio.h"
#include "rhythm.h"

typedef struct { uint8_t lead, bass, harmony; } MusicStep;
typedef struct {
    const MusicStep *steps;
    uint16_t period;
    uint8_t count;
    uint16_t lead_volume, bass_volume, harmony_volume;
} MusicTrack;
typedef struct { uint8_t pitch, ms; } CueNote;

/* Original arcade synth loops: 16th-note arpeggios, sustained chord voices,
   octave bass and a separate procedural drum groove. No song recordings. */
/* 15 bars at 120 BPM. One five-bar phrase per exercise. */
static const MusicStep lesson_music[]={
    {72,48,64},{0,0,0},{0,0,0},{0,0,0},{76,55,67},{0,0,0},{0,0,0},{0,0,0},{79,48,64},{0,0,0},{0,0,0},{0,0,0},{84,55,67},{0,0,0},{79,0,0},{0,0,0},
    {67,43,59},{0,0,0},{0,0,0},{0,0,0},{71,50,62},{0,0,0},{0,0,0},{0,0,0},{74,43,59},{0,0,0},{0,0,0},{0,0,0},{79,50,62},{0,0,0},{74,0,0},{0,0,0},
    {69,45,60},{0,0,0},{0,0,0},{0,0,0},{72,52,64},{0,0,0},{0,0,0},{0,0,0},{76,45,60},{0,0,0},{0,0,0},{0,0,0},{81,52,64},{0,0,0},{76,0,0},{0,0,0},
    {65,41,57},{0,0,0},{0,0,0},{0,0,0},{69,48,60},{0,0,0},{0,0,0},{0,0,0},{72,41,57},{0,0,0},{0,0,0},{0,0,0},{77,48,60},{0,0,0},{72,0,0},{0,0,0},
    {67,43,59},{0,0,0},{0,0,0},{0,0,0},{71,50,62},{0,0,0},{0,0,0},{0,0,0},{74,43,59},{0,0,0},{0,0,0},{0,0,0},{79,50,62},{0,0,0},{74,0,0},{0,0,0},
    {84,48,64},{0,0,0},{79,0,0},{0,0,0},{76,55,67},{0,0,0},{79,0,0},{0,0,0},{84,48,64},{0,0,0},{0,0,0},{0,0,0},{86,55,67},{0,0,0},{84,0,0},{0,0,0},
    {81,45,60},{0,0,0},{76,0,0},{0,0,0},{72,52,64},{0,0,0},{76,0,0},{0,0,0},{81,45,60},{0,0,0},{0,0,0},{0,0,0},{83,52,64},{0,0,0},{81,0,0},{0,0,0},
    {77,41,57},{0,0,0},{72,0,0},{0,0,0},{69,48,60},{0,0,0},{72,0,0},{0,0,0},{77,41,57},{0,0,0},{0,0,0},{0,0,0},{79,48,60},{0,0,0},{77,0,0},{0,0,0},
    {79,43,59},{0,0,0},{74,0,0},{0,0,0},{71,50,62},{0,0,0},{74,0,0},{0,0,0},{79,43,59},{0,0,0},{0,0,0},{0,0,0},{81,50,62},{0,0,0},{79,0,0},{0,0,0},
    {84,48,64},{0,0,0},{79,0,0},{0,0,0},{76,55,67},{0,0,0},{79,0,0},{0,0,0},{84,48,64},{0,0,0},{0,0,0},{0,0,0},{86,55,67},{0,0,0},{84,0,0},{0,0,0},
    {77,41,57},{0,0,0},{0,0,0},{0,0,0},{0,48,60},{0,0,0},{72,0,0},{0,0,0},{74,41,57},{0,0,0},{0,0,0},{0,0,0},{72,48,60},{0,0,0},{0,0,0},{0,0,0},
    {79,43,59},{0,0,0},{0,0,0},{0,0,0},{0,50,62},{0,0,0},{74,0,0},{0,0,0},{76,43,59},{0,0,0},{0,0,0},{0,0,0},{74,50,62},{0,0,0},{0,0,0},{0,0,0},
    {81,45,60},{0,0,0},{0,0,0},{0,0,0},{0,52,64},{0,0,0},{76,0,0},{0,0,0},{78,45,60},{0,0,0},{0,0,0},{0,0,0},{76,52,64},{0,0,0},{0,0,0},{0,0,0},
    {79,43,59},{0,0,0},{0,0,0},{0,0,0},{0,50,62},{0,0,0},{74,0,0},{0,0,0},{76,43,59},{0,0,0},{0,0,0},{0,0,0},{74,50,62},{0,0,0},{0,0,0},{0,0,0},
    {79,48,64},{0,0,0},{81,0,0},{0,0,0},{84,55,67},{0,0,0},{86,0,0},{0,0,0},{84,48,64},{0,0,0},{0,0,0},{0,0,0},{0,55,67},{0,0,0},{0,0,0},{0,0,0}
};
_Static_assert(sizeof lesson_music/sizeof *lesson_music==240,"lesson duration");
static const MusicStep title_music[] = {
    {69,45,60},{76,0,0},{81,0,0},{88,52,0},{84,0,64},{79,0,0},{81,57,0},{76,0,67},
    {88,41,57},{81,0,0},{76,0,0},{69,48,0},{77,0,60},{72,0,0},{76,53,0},{81,0,64},
    {84,48,64},{79,0,0},{72,0,0},{79,55,0},{84,0,67},{88,0,0},{79,60,0},{83,0,71},
    {77,43,59},{83,0,0},{0,0,0},{86,50,0},{79,0,62},{74,0,0},{71,55,0},{67,0,65},
    {62,38,53},{74,0,0},{81,0,0},{84,45,0},{77,0,57},{84,0,0},{81,50,0},{74,0,60},
    {72,41,57},{69,0,0},{76,0,0},{81,48,0},{77,0,60},{84,0,0},{77,53,0},{72,0,64},
    {86,43,59},{77,0,0},{83,0,0},{77,50,0},{79,0,62},{74,0,0},{71,55,0},{67,0,65},
    {71,40,56},{76,0,0},{83,0,0},{86,47,0},{0,0,59},{80,0,0},{74,52,0},{0,0,62},
    {69,45,60},{76,0,0},{81,0,0},{88,52,0},{84,0,64},{79,0,0},{81,57,0},{76,0,67},
    {88,41,57},{81,0,0},{76,0,0},{69,48,0},{77,0,60},{72,0,0},{76,53,0},{81,0,64},
    {84,48,64},{79,0,0},{72,0,0},{79,55,0},{84,0,67},{88,0,0},{79,60,0},{83,0,71},
    {77,43,59},{83,0,0},{0,0,0},{86,50,0},{79,0,62},{74,0,0},{71,55,0},{67,0,65},
    {62,38,53},{74,0,0},{81,0,0},{84,45,0},{77,0,57},{84,0,0},{81,50,0},{74,0,60},
    {72,41,57},{69,0,0},{76,0,0},{81,48,0},{77,0,60},{84,0,0},{77,53,0},{72,0,64},
    {86,43,59},{77,0,0},{83,0,0},{77,50,0},{79,0,62},{74,0,0},{71,55,0},{67,0,65},
    {71,40,56},{76,0,0},{83,0,0},{86,47,0},{0,0,59},{80,0,0},{74,52,0},{0,0,62}
};
static const MusicStep menu_music[] = {
    {69,38,53},{0,0,0},{74,0,0},{72,45,0},{77,0,57},{0,0,0},{69,50,0},{74,0,60},
    {81,41,57},{77,0,0},{0,0,0},{72,48,0},{65,0,60},{72,0,0},{69,53,0},{76,0,64},
    {69,45,60},{0,0,0},{76,0,0},{81,52,0},{79,0,64},{84,0,0},{0,57,0},{81,0,67},
    {77,43,59},{74,0,0},{0,0,0},{71,50,0},{67,0,62},{74,0,0},{79,55,0},{83,0,65},
    {83,40,56},{0,0,0},{80,0,0},{76,47,0},{71,0,59},{0,0,0},{74,52,0},{68,0,62},
    {77,41,57},{81,0,0},{0,0,0},{76,48,0},{84,0,60},{77,0,0},{72,53,0},{65,0,64},
    {76,45,60},{0,0,0},{81,0,0},{88,52,0},{84,0,64},{0,0,0},{81,57,0},{76,0,67},
    {74,46,62},{81,0,0},{77,0,0},{82,53,0},{81,0,65},{86,0,0},{77,58,0},{0,0,69},
    {69,38,53},{0,0,0},{74,0,0},{72,45,0},{77,0,57},{0,0,0},{69,50,0},{74,0,60},
    {81,41,57},{77,0,0},{0,0,0},{72,48,0},{65,0,60},{72,0,0},{69,53,0},{76,0,64},
    {72,48,64},{0,0,0},{79,0,0},{84,55,0},{83,0,67},{88,0,0},{0,60,0},{84,0,71},
    {77,43,59},{74,0,0},{0,0,0},{71,50,0},{67,0,62},{74,0,0},{79,55,0},{83,0,65},
    {84,41,57},{0,0,0},{81,0,0},{77,48,0},{72,0,60},{0,0,0},{76,53,0},{69,0,64},
    {82,46,62},{86,0,0},{0,0,0},{81,53,0},{77,0,65},{82,0,0},{77,58,0},{70,0,69},
    {74,43,59},{0,0,0},{79,0,0},{86,50,0},{83,0,62},{0,0,0},{79,55,0},{74,0,65},
    {68,40,56},{74,0,0},{71,0,0},{76,47,0},{74,0,59},{80,0,0},{83,52,0},{0,0,62}
};
static const MusicStep pause_music[] = {
    {69,45,60},{0,0,0},{0,0,0},{0,0,0},{76,0,64},{0,0,0},{81,0,0},{0,0,67},
    {81,41,57},{0,0,0},{77,0,0},{0,0,0},{72,0,60},{0,0,0},{0,0,0},{0,0,64},
    {77,43,59},{0,0,0},{0,0,0},{0,0,0},{71,0,62},{0,0,0},{74,0,0},{0,0,65},
    {84,48,64},{0,0,0},{79,0,0},{0,0,0},{72,0,67},{0,0,0},{0,0,0},{0,0,71},
    {62,38,53},{0,0,0},{0,0,0},{0,0,0},{69,0,57},{0,0,0},{74,0,0},{0,0,60},
    {81,41,57},{0,0,0},{77,0,0},{0,0,0},{72,0,60},{0,0,0},{0,0,0},{0,0,64},
    {77,43,59},{0,0,0},{0,0,0},{0,0,0},{71,0,62},{0,0,0},{74,0,0},{0,0,65},
    {76,40,56},{0,0,0},{71,0,0},{0,0,0},{64,0,59},{0,0,0},{0,0,0},{0,0,62}
};
static const MusicStep result_music[] = {
    {84,48,64},{0,0,0},{84,0,0},{79,55,0},{83,0,67},{0,0,0},{88,60,0},{84,0,71},
    {74,43,59},{0,0,0},{79,0,0},{77,50,0},{83,0,62},{0,0,0},{79,55,0},{74,0,65},
    {88,45,60},{79,0,0},{0,0,0},{84,52,0},{81,0,64},{88,0,0},{81,57,0},{76,0,67},
    {69,41,57},{0,0,0},{72,0,0},{76,48,0},{77,0,60},{0,0,0},{81,53,0},{0,0,64},
    {84,48,64},{88,0,0},{83,0,0},{0,55,0},{79,0,67},{88,0,0},{84,60,0},{79,0,71},
    {77,41,57},{0,0,0},{72,0,0},{77,48,0},{76,0,60},{0,0,0},{72,53,0},{69,0,64},
    {67,43,59},{74,0,0},{79,0,0},{83,50,0},{86,0,62},{77,0,0},{86,55,0},{83,0,65},
    {79,43,59},{0,0,0},{0,0,0},{0,50,0},{74,0,62},{0,0,0},{0,55,0},{0,0,65},
    {84,48,64},{0,0,0},{84,0,0},{79,55,0},{83,0,67},{0,0,0},{88,60,0},{84,0,71},
    {72,41,57},{0,0,0},{77,0,0},{76,48,0},{81,0,60},{0,0,0},{77,53,0},{72,0,64},
    {88,45,60},{79,0,0},{0,0,0},{84,52,0},{81,0,64},{88,0,0},{81,57,0},{76,0,67},
    {71,43,59},{0,0,0},{74,0,0},{77,50,0},{79,0,62},{0,0,0},{83,55,0},{0,0,65},
    {74,38,53},{77,0,0},{84,0,0},{0,45,0},{81,0,57},{77,0,0},{74,50,0},{69,0,60},
    {77,41,57},{0,0,0},{72,0,0},{77,48,0},{76,0,60},{0,0,0},{72,53,0},{69,0,64},
    {67,43,59},{74,0,0},{79,0,0},{83,50,0},{86,0,62},{77,0,0},{86,55,0},{83,0,65},
    {84,48,64},{0,0,0},{0,0,0},{0,55,0},{79,0,67},{0,0,0},{0,60,0},{0,0,71}
};

#define STEPS(a) (sizeof(a)/sizeof((a)[0]))
#define SAMPLES(ms) ((ms)*(RG_SAMPLE_RATE/1000u))
static const MusicTrack tracks[] = {
    [UI_BGM_LESSON] = {lesson_music,SAMPLES(125),STEPS(lesson_music),4200,3600,2400},
    [UI_BGM_MENU] = {menu_music,SAMPLES(108),STEPS(menu_music),4300,4100,2500},
    [UI_BGM_PAUSE] = {pause_music,SAMPLES(165),STEPS(pause_music),2500,2300,1500},
    [UI_BGM_RESULT] = {result_music,SAMPLES(119),STEPS(result_music),4300,3500,2700},
    [UI_BGM_TITLE] = {title_music,SAMPLES(100),STEPS(title_music),4800,4200,2800},
};
static const CueNote cues[][4] = {
    [UI_SFX_MOVE] = {{81,36}},
    [UI_SFX_SPEED_DOWN] = {{79,24},{74,37}},
    [UI_SFX_SPEED_UP] = {{74,24},{79,37}},
    [UI_SFX_LIMIT] = {{60,45}},
    [UI_SFX_CONFIRM] = {{79,46},{88,64}},
    [UI_SFX_PAUSE] = {{76,48},{69,68}},
    [UI_SFX_BACK] = {{76,38},{72,60}},
    [UI_SFX_TITLE] = {{45,72},{62,80},{77,180}},
    [UI_SFX_CLEAR] = {{72,75},{76,85},{79,150}},
    [UI_SFX_FULL_COMBO] = {{72,65},{79,80},{84,190}},
    [UI_SFX_ALL_PERFECT] = {{76,60},{84,75},{88,220}},
};

/* round(2^32 * MIDI frequency / 16000) for MIDI pitches 36 through 88. */
_Static_assert(RG_SAMPLE_RATE == 16000u, "Update the UI pitch table for a different sample rate");
static const uint32_t pitch_increments[] = {
    17557394u, 18601411u, 19707509u, 20879378u, 22120931u, 23436310u,
    24829905u, 26306368u, 27870626u, 29527900u, 31283720u, 33143947u,
    35114789u, 37202823u, 39415018u, 41758757u, 44241862u, 46872620u,
    49659811u, 52612737u, 55741253u, 59055800u, 62567441u, 66287895u,
    70229578u, 74405646u, 78830036u, 83517514u, 88483724u, 93745240u,
    99319622u, 105225474u, 111482506u, 118111601u, 125134882u, 132575789u,
    140459156u, 148811292u, 157660072u, 167035027u, 176967447u, 187490479u,
    198639243u, 210450947u, 222965012u, 236223201u, 250269764u, 265151578u,
    280918312u, 297622584u, 315320144u, 334070055u, 353934894u,
};

static void tone_start(UiTone *tone, unsigned pitch, uint16_t duration) {
    tone->phase=0;
    tone->elapsed=0;
    tone->remaining=pitch ? duration : 0;
    tone->increment=pitch ? pitch_increments[pitch-36] : 0;
}

static int32_t tone_shape(UiTone *tone, unsigned volume,unsigned bright) {
    if (!tone->remaining) return 0;
    /* Smooth the note edges so short UI sounds do not click on the speaker. */
    unsigned gain=tone->elapsed<64 ? (unsigned)tone->elapsed*4 : 256;
    if (tone->remaining<gain) gain=tone->remaining;
    uint32_t ramp=tone->phase>>23;
    int32_t wave=(int32_t)(ramp<256 ? ramp : 511-ramp)-128;
    if (bright) wave=(wave*3+(ramp<256 ? 110 : -110))/4;
    tone->phase+=tone->increment;
    ++tone->elapsed;
    --tone->remaining;
    return wave*(int32_t)(gain*volume)/32768;
}

static int32_t tone_sample(UiTone *tone,unsigned volume) { return tone_shape(tone,volume,0); }
static int32_t percussion(UiAudio *a,unsigned age) {
    unsigned kind=a->percussion_kind;
    unsigned length=kind==1u ? SAMPLES(77) : kind==2u ? SAMPLES(53) : SAMPLES(30);
    if (!kind || age>=length) return 0;
    unsigned gain=(length-age)*256u/length;
    if (kind==1u) {
        a->percussion_phase+=15000000u+(length-age)*17000u;
        unsigned r=a->percussion_phase>>23;
        int32_t w=(int32_t)(r<256u ? r : 511u-r)-128;
        return w*(int32_t)gain*2500/32768;
    }
    uint32_t noise=a->percussion_noise;
    noise^=noise<<13; noise^=noise>>17; noise^=noise<<5;
    a->percussion_noise=noise;
    int32_t w=(int32_t)((noise>>24)&255u)-128;
    return w*(int32_t)gain*(kind==2u?1800:900)/32768;
}

/* Read the sequencer on the foreground snapshot only. Four steps per beat. */
unsigned ui_beat_phase(const UiAudio *audio){
    const MusicTrack *t=&tracks[audio->track];
    unsigned step=audio->music_step?audio->music_step:t->count;
    unsigned elapsed=((step-1u)%4u+1u)*t->period-audio->ticks_left;
    return (elapsed*1000u/(4u*t->period))%1000u;
}

void ui_audio_enter(UiAudio *audio, UiBgm track) {
    *audio=(UiAudio){0};
    audio->track=track;
    audio->percussion_noise=0x781529cdu;
}

static void cue_next(UiAudio *audio) {
    CueNote note=cues[audio->cue][audio->effect_step++];
    if (note.ms) tone_start(&audio->effect,note.pitch,SAMPLES(note.ms));
    else audio->cue=UI_SFX_NONE;
}

void ui_audio_trigger(UiAudio *audio, UiSfx cue) {
    audio->cue=cue;
    audio->effect_step=0;
    cue_next(audio);
}

int16_t ui_audio_cue_sample(UiAudio *audio) {
    const unsigned gain=5000u; /* Original cue level, master applied downstream. */
    int16_t effect=(int16_t)tone_sample(&audio->effect,gain);
    if (audio->cue && !audio->effect.remaining) cue_next(audio);
    return effect;
}

int16_t ui_audio_sample(UiAudio *audio) {
    const MusicTrack *track=&tracks[audio->track];
    if (!audio->ticks_left) {
        unsigned step_index=audio->music_step;
        unsigned beat=step_index%16u;
        /* Backbeat, syncopated kicks and a turnaround every four bars. */
        unsigned kicks=(audio->track==UI_BGM_TITLE || audio->track==UI_BGM_LESSON) ? 0x1111u :
                       audio->track==UI_BGM_MENU ? 0x0549u : 0x4181u;
        audio->percussion_kind=audio->track==UI_BGM_PAUSE ? 0u :
            (beat==4u || beat==12u || (step_index%64u>=61u)) ? 2u :
            ((kicks>>beat)&1u) ? 1u : 3u;
        audio->percussion_phase=0;
        MusicStep step=track->steps[audio->music_step++];
        if (audio->music_step==track->count) audio->music_step=0;
        tone_start(&audio->lead,step.lead,track->period*3/4);
        /* Sustain bass across the following step when it is a bass rest. */
        if (step.bass) tone_start(&audio->bass,step.bass,track->period*15/4);
        if (step.harmony) tone_start(&audio->harmony,step.harmony,track->period*15/4);
        audio->ticks_left=track->period;
    }
    --audio->ticks_left;
    unsigned target=256u; /* No BGM ducking for navigation or success cues. */
    if (audio->music_gain<target) audio->music_gain+=4;
    if (audio->music_gain>target) audio->music_gain-=4;
    int32_t music=tone_shape(&audio->lead,track->lead_volume,1)+tone_shape(&audio->bass,track->bass_volume,1)
                  +tone_sample(&audio->harmony,track->harmony_volume)
                  +percussion(audio,track->period-audio->ticks_left-1u);
    return (int16_t)(music*audio->music_gain/256+ui_audio_cue_sample(audio));
}

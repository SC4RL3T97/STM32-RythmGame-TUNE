#include "rhythm.h"
static void clear_bytes(void *ptr, size_t n) {
    unsigned char *p=(unsigned char *)ptr;
    while(n--) *p++=0;
}

void rg_start(RgGame *g, const RgSong *song, uint8_t *judged) {
    clear_bytes(g,sizeof(*g)); g->song=song; g->judged=judged;
    clear_bytes(judged,song->chart_count);
}
void rg_preview_start(RgGame *g,const RgSong *song,uint32_t sample) {
    clear_bytes(g,sizeof(*g));
    g->song=song;
    g->sample=sample;
    g->preview=1;
    while (g->next_bg<song->note_count && song->notes[g->next_bg].start<sample) ++g->next_bg;
}

static void voice_start(RgGame *g, const RgNote *n) {
    unsigned part=n->part&~RG_MANUAL_NOTE;
    unsigned first=0, end=RG_LEAD_VOICES;
    if (part==1u) {
        first=RG_LEAD_VOICES;
        end=first+RG_BASS_VOICES;
    } else if (part==2u) {
        end=RG_VOICES;
        first=end-RG_DRUM_VOICES;
    }
    unsigned i=first;
    while (i<end && g->voice[i].used && g->voice[i].age<g->voice[i].end) ++i;
    if (i==end) {
        i=first;
        if (part==RG_AUTO_MELODY && !g->automatic && !g->preview) {
            while (i<end && g->voice[i].part!=RG_AUTO_MELODY) ++i;
            if (i==end) return; /* Chart taps take precedence over automatic fills. */
        }
        for (unsigned j=i+1; j<end; ++j) {
            if (g->voice[j].part==RG_AUTO_MELODY && part==0u) {
                if (g->voice[i].part!=RG_AUTO_MELODY || g->voice[j].age>g->voice[i].age) i=j;
            } else if (g->voice[j].part==g->voice[i].part && g->voice[j].age>g->voice[i].age) {
                i=j;
            }
        }
    }
    RgVoice *v=&g->voice[i];
    /* Only a stolen bass/drum voice needs a bridge. Carry the last output
       through simultaneous replacements and blend into the next 2 ms. */
    int16_t tail=(part==1u || part==2u) && v->used && v->age<v->end ? v->last : 0;
    clear_bytes(v,sizeof(*v));
    v->last=v->bridge=tail;
    g->active|=1u<<i;
    v->used=1; v->part=(uint8_t)part; v->pitch=n->pitch;
    v->gain=(part==2u && (n->velocity&RG_DRUM_DYNAMIC)) ? n->velocity&127u : 127u;
    v->step=n->step; v->end=n->length; v->noise=0x1234567u ^ (uint32_t)n->pitch*2654435761u;
}
static void schedule_note(RgGame *g, uint16_t note, uint32_t offset) {
    if (offset==0u) {
        voice_start(g,&g->song->notes[note]);
        return;
    }
    if (g->pending_count>=RG_PENDING_NOTES) return;
    uint32_t sample=g->sample+offset;
    unsigned i=g->pending_count++;
    while (i && g->pending[i-1].sample>sample) {
        g->pending[i]=g->pending[i-1];
        --i;
    }
    g->pending[i].sample=sample;
    g->pending[i].note=note;
}

static int score_hit(RgGame *g,int perfect) {
    ++g->combo;
    if (g->combo>g->max_combo) g->max_combo=g->combo;
    if (perfect) {
        ++g->perfect;
        g->score+=100;
        return 2;
    }
    ++g->good;
    g->score+=50;
    return 1;
}

uint8_t rg_update_holds(RgGame *g,uint8_t held) {
    if (!g->hold_mask) return 0;
    uint8_t completed=0;
    int32_t now=rg_judgment_sample(g);
    for (unsigned lane=0;lane<4;lane++) {
        unsigned mask=1u<<lane;
        if (!(g->hold_mask&mask)) continue;
        int32_t end=(int32_t)g->hold_end[lane];
        if (now<end && (held&mask)) continue;
        if (now>=(int32_t)g->hold_pass[lane]) {
            score_hit(g,(g->hold_perfect&mask)!=0);
            completed|=(uint8_t)mask;
        } else {
            ++g->miss;
            g->combo=0;
        }
        g->hold_mask&=(uint8_t)~mask;
    }
    return completed;
}

static int find_hit(const RgGame *g,uint8_t lane) {
    if (lane>=4 || (g->hold_mask&(1u<<lane)) ||
        (!g->automatic && g->sample<g->lane_accept_after[lane])) return -1;
    const RgSong *s=g->song; uint32_t best=RG_GOOD_SAMPLES; int found=-1;
    int32_t now=rg_judgment_sample(g);
    for(uint16_t i=g->next_miss;i<s->chart_count;i++) {
        const RgChart *c=&s->chart[i];
        int32_t offset=now-(int32_t)c->start;
        if (offset <= -(int32_t)RG_GOOD_SAMPLES) break;
        uint32_t delta=(uint32_t)(offset<0 ? -offset : offset);
        if(!g->judged[i] && c->lane==lane && delta<best) { best=delta; found=i; }
    }
    return found;
}

int rg_can_press(const RgGame *g,uint8_t lane) { return find_hit(g,lane)>=0; }

void rg_reject_press(RgGame *g,uint8_t lane) {
    if (lane<4 && !g->automatic) {
        /* A single early miss can recover on beat. Repeated presses extend the lock. */
        uint32_t delay=g->sample<g->lane_accept_after[lane] ?
            RG_MASH_COOLDOWN_SAMPLES : RG_STRAY_COOLDOWN_SAMPLES;
        g->lane_accept_after[lane]=g->sample+delay;
    }
}

int rg_press(RgGame *g, uint8_t lane) {
    int found=find_hit(g,lane);
    if(found<0) { rg_reject_press(g,lane); return 0; }
    if (!g->automatic) g->lane_accept_after[lane]=g->sample+RG_TAP_COOLDOWN_SAMPLES;
    const RgSong *s=g->song;
    int32_t now=rg_judgment_sample(g);
    int32_t error=now-(int32_t)s->chart[found].start;
    uint32_t best=(uint32_t)(error<0 ? -error : error);
    const RgChart *c=&s->chart[found]; g->judged[found]=1;
    uint16_t count=c->count&RG_NOTE_COUNT_MASK;
    for (uint16_t j=0;!g->automatic && j<count;j++) {
        uint16_t index=s->ids[c->first+j];
        uint32_t offset=c->count&RG_TIMED_NOTES ? s->notes[index].start-c->start : 0;
        schedule_note(g,index,offset);
    }
    g->hit_offset=(int16_t)(now-(int32_t)c->start);
    int perfect=best<=RG_PERFECT_SAMPLES;
    unsigned length=rg_hold_length(s,c);
    if (length) {
        uint8_t mask=(uint8_t)(1u<<lane);
        g->hold_end[lane]=c->start+length;
        /* Round up to the first sample at or beyond 80% of the note. */
        g->hold_pass[lane]=c->start+(length*4u+4u)/5u;
        g->hold_mask|=mask;
        g->hold_perfect=(uint8_t)((g->hold_perfect&~mask)|(perfect ? mask : 0u));
        return perfect ? 2 : 1;
    }
    return score_hit(g,perfect);
}
static int16_t clamp16(int32_t x) { return x>32767?32767:x< -32768?-32768:(int16_t)x; }
void rg_audio(RgGame *g, int16_t *melody, int16_t *backing) {
    const RgSong *s=g->song;
    unsigned played=0;
    while (played<g->pending_count && g->pending[played].sample<=g->sample) {
        voice_start(g,&s->notes[g->pending[played].note]);
        ++played;
    }
    if (played) {
        g->pending_count-=played;
        for (unsigned i=0;i<g->pending_count;i++) g->pending[i]=g->pending[i+played];
    }
    while(g->next_bg<s->note_count && s->notes[g->next_bg].start<=g->sample) {
        unsigned index=g->next_bg++;
        const RgNote *n=&s->notes[index];
        if (g->preview || g->automatic) voice_start(g,n);
        else if (s->manual_notes) {
            if (!(s->manual_notes[index/8u]&(1u<<(index%8u)))) {
                RgNote backing=*n;
                if (!backing.part) backing.part=RG_AUTO_MELODY;
                voice_start(g,&backing);
            }
        } else if (n->part && !(n->part&RG_MANUAL_NOTE)) voice_start(g,n);
    }
    int32_t now=rg_judgment_sample(g);
    while(!g->preview && g->next_miss<s->chart_count &&
          (int32_t)(s->chart[g->next_miss].start+RG_GOOD_SAMPLES)<=now) {
        if(!g->judged[g->next_miss]) {g->judged[g->next_miss]=1;g->miss++;g->combo=0;} g->next_miss++;
    }
    /* Main melody, bass, drums, and automatic melody fills, respectively. */
    static const uint8_t attenuation[]={11,12,9,12};
    int32_t hi=0, bg=0;
    unsigned voices=0;
    _Static_assert(RG_VOICES<=32,"voice mask");
    for(uint32_t live=g->active;live;live&=live-1u) {
        unsigned i=(unsigned)__builtin_ctz(live);
        RgVoice *v=&g->voice[i];
        if(v->age>=v->end) {v->used=0;g->active&=~(1u<<i);continue;}
        int32_t x;
        if(v->part==2) {
            /* Small integer-only approximation; tones and envelope are portable. */
            v->noise ^= v->noise<<13; v->noise ^= v->noise>>17; v->noise ^= v->noise<<5;
            int32_t noise=(int32_t)(v->noise & 65535u)-32768;
            uint32_t remain=v->end-v->age; int32_t env=(int32_t)((remain*256u)/v->end);
            if(v->pitch==35 || v->pitch==36) {v->phase+=v->step; x=(((v->phase>>31)?-24000:24000)+noise/8)*env/256;}
            else if(v->pitch==38 || v->pitch==40) {v->phase+=v->step; x=(noise/2+((v->phase>>31)?-10000:10000))*env/256;}
            else x=(noise*env)/256;
            if (v->gain!=127u) x=x*(int32_t)v->gain/127;
        } else {
            v->phase+=v->step;
            x=(v->phase>>31)?-24000:24000;
            if (v->end>128u) {
                unsigned gain=v->age+1u;
                unsigned remaining=v->end-v->age;
                if (remaining<gain) gain=remaining;
                if (gain<32u) x=x*(int32_t)gain/32;
            }
        }
        unsigned part=v->part;
        if ((g->automatic || g->preview) && part==RG_AUTO_MELODY) part=0;
        ++voices;
        x/=attenuation[part];
        if(v->bridge && v->age<32u){
            int32_t t=(int32_t)v->age;
            x=(v->bridge*(32-t)+x*t)/32;
        }
        v->last=(int16_t)x;
        if (part==0) hi+=x; else bg+=x;
        v->age++;
    }
    /* Basis points of attenuation. Full attack 3.125 ms, release 43.75 ms.
       State belongs to the synth, so preview and gameplay never share it. */
    unsigned target=voices<=3?0:voices==4?500:voices<=6?1200:voices<=8?2000:2800;
    unsigned cut=g->reduction;
    if(cut<target)cut=target-cut>56u?cut+56u:target;
    else if(cut>target)cut=cut-target>4u?cut-4u:target;
    g->reduction=(uint16_t)cut;
    if(cut){
        int32_t gain=10000-(int32_t)cut;
        hi=hi*gain/10000;
        bg=bg*gain/10000;
    }
    *melody=clamp16(hi); *backing=clamp16(bg); g->sample++;
}


int16_t rg_mix_mono(int16_t melody,int16_t backing) {
    enum { KNEE=24000 };
    int32_t mix=(int32_t)melody+backing;
    /* Compress close peaks before volume scaling, with no signed wrap. */
    if (mix>KNEE) mix=KNEE+(mix-KNEE)/3;
    if (mix<-KNEE) mix=-KNEE+(mix+KNEE)/3;
    return clamp16(mix);
}

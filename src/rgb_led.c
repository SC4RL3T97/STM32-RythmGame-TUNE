#include "rgb_led.h"

static RgbLed scale(RgbLed c,unsigned value) {
    if (value>255u) value=255u;
    return (RgbLed){c.r*value/255u,c.g*value/255u,c.b*value/255u};
}
static RgbLed mix(RgbLed a,RgbLed b,unsigned amount) {
    if (amount>255u) amount=255u;
    unsigned rest=255u-amount;
    return (RgbLed){(a.r*rest+b.r*amount)/255u,
                    (a.g*rest+b.g*amount)/255u,
                    (a.b*rest+b.b*amount)/255u};
}
static unsigned wave(unsigned phase) {
    phase &= 511u;
    return phase<=255u ? phase : 511u-phase;
}
static RgbLed hue(unsigned phase) {
    phase%=768u;
    unsigned x=phase&255u;
    if (phase<256u) return (RgbLed){255u-x,x,0};
    if (phase<512u) return (RgbLed){0,255u-x,x};
    return (RgbLed){x,0,255u-x};
}
/* Each 8-pixel bar is symmetric about its midpoint. A reversed second
   bar therefore needs no change to its wiring or to the driver. */
static RgbLed theme(unsigned edge,unsigned phase){
    unsigned q=wave(phase+edge*48u);
    const RgbLed cyan={0,236,234},violet={116,32,241},pink={251,27,127};
    return q<128u ? mix(cyan,violet,q*2u) : mix(violet,pink,(q-128u)*2u);
}

void rgb_led_render(RgbLed p[RGB_LED_COUNT],const GameFrame *f,uint16_t beat,uint32_t ms) {
    if(beat>1000u)beat=1000u;
    const unsigned pulse=48u+144u*beat/1000u;
    const RgbLed cyan={35,210,255}, gold={255,190,25}, red={255,15,25}, green={45,255,100};

    for (unsigned i=0;i<RGB_LED_COUNT;i++) {
        unsigned pos=i%8u,edge=pos<4u?pos:7u-pos;
        RgbLed c={0,0,0};
        switch (f->state) {
        case GAME_CALIBRATION:
            c=scale(theme(edge,ms/12u),f->cal_pulse ? 210u : 90u);
            break;
        case GAME_SPLASH_BOOT:
        case GAME_SPLASH_PROJECT:
            c=scale(theme(edge,ms/12u),130u+wave(ms/8u)/4u);
            break;
        case GAME_TITLE:
        case GAME_OPTIONS:
            c=scale(theme(edge,ms/12u),pulse);
            break;
        case GAME_MENU:
            if(f->menu_cursor<3){
                static const RgbLed difficulty[3]={{0,173,132},{225,21,90},{129,55,230}};
                c=scale(difficulty[f->menu_cursor],48u+152u*beat/1000u);
            }else c=scale(theme(edge,ms/12u),pulse);
            break;
        case GAME_TRACK_SELECT:
            c=scale(theme(edge,ms/12u),48u+142u*beat/1000u);
            break;
        case GAME_INTRO: {
            unsigned time=f->intro_samples/(RG_SAMPLE_RATE/1000u);
            unsigned light=time<200u ? time*180u/200u : 180u;
            if(time>=2400u)light=time>=2920u ? 0u : (2920u-time)*180u/520u;
            c=scale(theme(edge,ms/12u),light);
            break;
        }
        case GAME_PLAY:
            if (f->opening_ready || f->ready) {
                /* Loading/reveal and the pre-tick delay stay pitch black.
                   Every count tick illuminates all sixteen LEDs identically. */
                c=(RgbLed){f->count_led,f->count_led,f->count_led};
                break;
            }
            /* Keep the white pulse additive even during a judgement.
               The centre reserves 174 PWM levels above the 81-level beat. */
            {
                static const uint8_t weight[4]={0,0,84,174};
                uint8_t white=(uint8_t)(4u+77u*beat/1000u);
                c=(RgbLed){white,white,white};
                if(weight[edge] && f->judgement_light && f->feedback!=FEEDBACK_NONE){
                    RgbLed hue=f->feedback==FEEDBACK_PERFECT ? (RgbLed){25,255,196} :
                               f->feedback==FEEDBACK_GOOD ? (RgbLed){159,42,255} :
                               (RgbLed){255,32,20};
                    unsigned intensity=(weight[edge]*f->judgement_light+127u)/255u;
                    RgbLed tint=scale(hue,intensity);
                    c.r+=tint.r;c.g+=tint.g;c.b+=tint.b;
                }
            }
            break;
        case GAME_CELEBRATE: {
            unsigned time=f->celebrate_samples/(RG_SAMPLE_RATE/1000u);
            unsigned duration=game_app_celebration_duration(f->celebrate_tier)/(RG_SAMPLE_RATE/1000u);
            unsigned gain=time+380u>=duration ? (time>=duration ? 0u : (duration-time)*255u/380u) : 255u;
            unsigned sparkle=wave(time/2u+edge*42u);
            if (f->celebrate_tier==CELEBRATE_ALL_PERFECT)
                c=scale(hue(time/2u+edge*48u),90u+sparkle*165u/255u);
            else if (f->celebrate_tier==CELEBRATE_FULL_COMBO)
                c=scale(mix(gold,(RgbLed){255,255,255},sparkle/3u),(70u+sparkle*185u/255u));
            else
                c=scale(cyan,(60u+wave(time/5u+edge*34u)*195u/255u));
            c=scale(c,gain*(100u+155u*beat/1000u)/255u);
            break;
        }
        case GAME_PAUSE:
            c=scale(gold,55u+200u*beat/1000u);
            break;
        case GAME_RESULT: {
            RgbLed rank=f->failed ? red : f->accuracy>=950u ? gold : f->accuracy>=850u ? cyan :
                f->accuracy>=700u ? green : f->accuracy>=500u ? (RgbLed){255,110,20} : red;
            if (!f->failed && (f->full_combo || f->new_record)) rank=hue(ms/4u+edge*48u);
            c=scale(rank,55u+200u*beat/1000u);
            break;
        }
        default: break;
        }
        if(f->state==GAME_PLAY && f->restart_fade)c=scale(c,255u-f->restart_fade);
        p[i]=c;
    }
}

/* Wipes between ordinary screens fade the *previous* colors out, stay off
   while loading, then fade the new scene in. The song intro/count-in have
   their own sample-clock envelope and intentionally bypass this gate. */
void rgb_led_loading(RgbLedTransition *t,RgbLed p[RGB_LED_COUNT],
                     int loading,int bypass,uint32_t ms) {
    enum { FADE=160u };
    if (bypass) {
        t->phase=0;
    } else {
        if (loading && t->phase!=1u) {
            for (unsigned i=0;i<RGB_LED_COUNT;i++) {
                t->from[i]=t->last[i];
            }
            t->phase=1;
            t->started=ms;
        }
        if (t->phase==1u) {
            uint32_t age=ms-t->started;
            if (!loading && age>=FADE) {
                t->phase=2;
                t->started=ms;
            } else {
                unsigned gain=age>=FADE ? 0u : (FADE-age)*255u/FADE;
                for (unsigned i=0;i<RGB_LED_COUNT;i++) p[i]=scale(t->from[i],gain);
            }
        }
        if (t->phase==2u) {
            uint32_t age=ms-t->started;
            if (age>=FADE) t->phase=0;
            else for (unsigned i=0;i<RGB_LED_COUNT;i++) p[i]=scale(p[i],age*255u/FADE);
        }
    }
    for (unsigned i=0;i<RGB_LED_COUNT;i++) t->last[i]=p[i];
}

static uint8_t wire_level(uint8_t v){return v*RGB_LED_LIMIT/255u;}
int rgb_led_same_output(const RgbLed *a,const RgbLed *b){
    for(unsigned i=0;i<RGB_LED_COUNT;i++)
        if(wire_level(a[i].r)!=wire_level(b[i].r) ||
           wire_level(a[i].g)!=wire_level(b[i].g) ||
           wire_level(a[i].b)!=wire_level(b[i].b))return 0;
    return 1;
}

void rgb_led_encode(uint16_t slots[RGB_LED_SLOTS],const RgbLed p[RGB_LED_COUNT],
                    uint16_t zero_high,uint16_t one_high) {
    unsigned n=0;
    for (unsigned i=0;i<RGB_LED_COUNT;i++) {
        /* WS2812B wire order is GRB, MSB first. The limit is enforced here
           for every pixel and effect, including all-white frames. */
        uint8_t values[3]={wire_level(p[i].g),wire_level(p[i].r),wire_level(p[i].b)};
        for (unsigned j=0;j<3;j++)
            for (unsigned bit=128u;bit;bit>>=1)
                slots[n++]=(values[j]&bit) ? one_high : zero_high;
    }
    while (n<RGB_LED_SLOTS) slots[n++]=0;
}

#include "save_store.h"

enum { SAVE_MAGIC=0x54554e41u, SAVE_MAGIC_V9=0x54554e39u, SAVE_MAGIC_V8=0x54554e38u, SAVE_MAGIC_V7=0x54554e37u, SAVE_MAGIC_V6=0x54554e36u, SAVE_MAGIC_V5=0x54554e35u, SAVE_MAGIC_V4=0x54554e34u, SAVE_MAGIC_V3=0x54554e33u, SAVE_MAGIC_V2=0x54554e32u, SAVE_MAGIC_OLD=0x54554e31u, SAVE_CHECKSUM_WORD=SAVE_RECORD_WORDS-1, SCORE_MASK=(1u<<20)-1 };

/* Keep original flash slots E,N,H,X. Index 3 preserves retired NORMAL data. */
static const uint8_t slots[GAME_SLOT_COUNT]=CATALOG_SLOTS;
static const uint8_t revisions[GAME_SLOT_COUNT]=CATALOG_REVISION;
_Static_assert(GAME_SLOT_COUNT==9 && SAVE_CHECKSUM_WORD==31,"TUNA layout changed");
static const unsigned slot_for_mode[]={0,2,3,1};
SaveData save_capture(const GameApp *app) {
    SaveData data={0};
    /* Bit 22 follows slot nine's revision. Legacy zero means enabled. */
    data.settings=app->volume|((uint32_t)app->limiter_off<<22);
    data.timing_ms=app->timing_ms;
    for (unsigned track=0;track<GAME_SLOT_COUNT;track++) for (unsigned mode=0;mode<4;mode++) {
        unsigned i=slots[track]*4+slot_for_mode[mode];
        data.revision[slots[track]]=track<GAME_TRACK_COUNT ? revisions[track] : app->slot_revision[track];
        data.best[i]=track==app->track ? app->best_score[mode] : app->track_best[track][mode];
        unsigned speed=track==app->track ? app->speed[mode] : app->track_speed[track][mode];
        static const uint8_t defaults[]={3,5,5,6};
        data.speed[i]=(uint8_t)(speed ? speed : defaults[slot_for_mode[mode]]);
    }
    return data;
}

int save_equal(const SaveData *left,const SaveData *right) {
    if (left->settings!=right->settings || left->timing_ms!=right->timing_ms) return 0;
    for(unsigned i=0;i<GAME_SLOT_COUNT;i++)if(left->revision[i]!=right->revision[i])return 0;
    for (unsigned i=0;i<SAVE_CHARTS;i++)
        if (left->best[i]!=right->best[i] || left->speed[i]!=right->speed[i]) return 0;
    return 1;
}

void save_apply(GameApp *app,const SaveData *data) {
    app->volume=(uint8_t)data->settings;
    app->limiter_off=(data->settings>>22)&1u;
    app->timing_ms=data->timing_ms;
    for (unsigned track=0;track<GAME_SLOT_COUNT;track++) for (unsigned mode=0;mode<4;mode++) {
        unsigned i=slots[track]*4+slot_for_mode[mode];
        app->slot_revision[track]=data->revision[slots[track]];
        int reset=track<GAME_TRACK_COUNT && app->slot_revision[track]!=revisions[track];
        app->track_best[track][mode]=reset?0:data->best[i];
        app->track_speed[track][mode]=data->speed[i];
        if (track==app->track) {
            app->best_score[mode]=app->track_best[track][mode];
            app->speed[mode]=data->speed[i];
        }
    }
}

static int valid_magic(uint32_t magic) { return magic==SAVE_MAGIC || magic==SAVE_MAGIC_V9 || magic==SAVE_MAGIC_V8 || magic==SAVE_MAGIC_V7 || magic==SAVE_MAGIC_V6 || magic==SAVE_MAGIC_V5 || magic==SAVE_MAGIC_V4 || magic==SAVE_MAGIC_V3 || magic==SAVE_MAGIC_V2 || magic==SAVE_MAGIC_OLD; }

static int decode(const uint32_t words[SAVE_RECORD_WORDS],SaveData *data) {
    unsigned volume=words[2]&255u, timing=(words[2]>>8)&255u;
    if (volume>GAME_VOLUME_MAX || volume%GAME_VOLUME_STEP || timing>2u*RG_TIMING_LIMIT_MS) return 0;
    data->settings=volume|(words[0]==SAVE_MAGIC ? words[2]&(1u<<22) : 0u);
    /* Retired LED bits 16..17 are ignored. Slot 9 still starts at bit 18. */
    data->timing_ms=(int8_t)((int)timing-RG_TIMING_LIMIT_MS);
    for(unsigned n=0;n<GAME_SLOT_COUNT;n++){
        unsigned version=n==8 ? words[2]>>18 : words[30]>>(4*n);
        data->revision[n]=words[0]==SAVE_MAGIC ? version&15u : 0;
    }
    for (unsigned i=0;i<SAVE_CHARTS;i++) {
        if(words[0]==SAVE_MAGIC){
            unsigned bit=24*i, word=3+bit/32, shift=bit%32;
            uint32_t value=words[word]>>shift;
            if(shift>8)value|=words[word+1]<<(32-shift);
            data->best[i]=value&SCORE_MASK;
            data->speed[i]=(value>>20)&15u;
            if(!data->speed[i])return 0;
            continue;
        }
        if (i>=28u || (words[0]!=SAVE_MAGIC_V9 && words[0]!=SAVE_MAGIC_V8 && words[0]!=SAVE_MAGIC_V7 && words[0]!=SAVE_MAGIC_V6 && words[0]!=SAVE_MAGIC_V5 && i>=24u)) {
            static const uint8_t defaults[]={3,5,5,6};
            data->speed[i]=defaults[i%4u]; data->best[i]=0; continue;
        }
        /* Old records used seven tracks in a different order. Preserve
           the six remaining tracks' settings; scores belong to old charts. */
        unsigned index=i+3u+(words[0]==SAVE_MAGIC_OLD ? 4u : 0u);
        unsigned speed=words[index]>>20;
        if (!speed || speed>GAME_SPEED_LEVELS) return 0;
        data->speed[i]=(uint8_t)speed;
        /* Only the seventh track's Expert is unchanged since TUN5. */
        data->best[i]=(words[0]==SAVE_MAGIC_V9 || i==27u) ? words[index]&SCORE_MASK : 0u;
    }
    return 1;
}

static uint32_t checksum(const uint32_t words[SAVE_RECORD_WORDS]) {
    uint32_t hash=words[0];
    for (unsigned i=1;i<SAVE_CHECKSUM_WORD;i++) hash=(hash^words[i])*16777619u;
    return hash;
}

int save_open(SaveStore *store,const SaveFlash *flash,SaveData *data) {
    *store=(SaveStore){0};
    store->flash=flash;
    for (unsigned bank=0;bank<SAVE_BANKS;bank++) {
        for (unsigned slot=0;slot<flash->slots;slot++) {
            uint32_t words[SAVE_RECORD_WORDS];
            unsigned erased=1;
            for (unsigned i=0;i<SAVE_RECORD_WORDS;i++) {
                words[i]=flash->read(bank,slot*SAVE_RECORD_WORDS+i);
                erased&=words[i]==UINT32_MAX;
            }
            if (erased) continue;
            store->next[bank]=slot+1u;
            if (!valid_magic(words[0]) ||
                words[SAVE_CHECKSUM_WORD]!=checksum(words)) continue;
            if (store->valid && (int32_t)(words[1]-store->sequence)<=0) continue;
            SaveData candidate;
            if (!decode(words,&candidate)) continue;
            store->valid=1;
            store->bank=bank;
            store->sequence=words[1];
            *data=candidate;
        }
    }
    return store->valid;
}

int save_append(SaveStore *store,const SaveData *data) {
    const SaveFlash *flash=store->flash;
    unsigned bank=store->bank;
    if (store->next[bank]>=flash->slots) {
        bank^=1u;
        /* The previous committed record survives an interrupted rollover. */
        if (flash->erase(bank)) return -1;
        store->next[bank]=0;
    }
    unsigned first=store->next[bank]++*SAVE_RECORD_WORDS;
    uint32_t words[SAVE_RECORD_WORDS]={SAVE_MAGIC,store->sequence+1u,
        data->settings|((uint32_t)(data->timing_ms+RG_TIMING_LIMIT_MS)<<8)};
    /* 36 x (20 score + 4 speed) fit words 3..29. Keep the same bank,
       record size, checksum and commit-last semantics as TUN9. */
    for(unsigned i=0;i<SAVE_CHARTS;i++){
        unsigned bit=24*i, word=3+bit/32, shift=bit%32;
        uint32_t value=(data->best[i]&SCORE_MASK)|((uint32_t)(data->speed[i]&15u)<<20);
        words[word]|=value<<shift;
        if(shift>8)words[word+1]|=value>>(32-shift);
    }
    for(unsigned i=0;i<8;i++)words[30]|=(uint32_t)(data->revision[i]&15u)<<(4*i);
    words[2]|=(uint32_t)(data->revision[8]&15u)<<18;
    words[SAVE_CHECKSUM_WORD]=checksum(words);
    for (unsigned i=1;i<SAVE_RECORD_WORDS;i++)
        if (flash->program(bank,first+i,words[i])) return -1;
    /* Commit last so a partial write cannot hide the previous save. */
    if (flash->program(bank,first,words[0])) return -1;
    store->bank=bank;
    store->sequence=words[1];
    store->valid=1;
    return 0;
}

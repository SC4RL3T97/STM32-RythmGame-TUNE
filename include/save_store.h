#ifndef SAVE_STORE_H
#define SAVE_STORE_H
#include "game_app.h"

enum { SAVE_CHARTS=GAME_SLOT_COUNT*4, SAVE_RECORD_WORDS=32, SAVE_BANKS=2 };

typedef struct {
    uint32_t settings;
    uint32_t best[SAVE_CHARTS];
    uint8_t speed[SAVE_CHARTS], revision[GAME_SLOT_COUNT];
    int8_t timing_ms;
} SaveData;

typedef struct {
    unsigned slots;
    uint32_t (*read)(unsigned bank,unsigned word);
    int (*program)(unsigned bank,unsigned word,uint32_t value);
    int (*erase)(unsigned bank);
} SaveFlash;

typedef struct {
    const SaveFlash *flash;
    unsigned next[SAVE_BANKS], bank;
    uint32_t sequence;
    int valid;
} SaveStore;

extern const SaveFlash board_save_flash;

SaveData save_capture(const GameApp *app);
int save_equal(const SaveData *left,const SaveData *right);
void save_apply(GameApp *app,const SaveData *data);
int save_open(SaveStore *store,const SaveFlash *flash,SaveData *data);
int save_append(SaveStore *store,const SaveData *data);

#endif

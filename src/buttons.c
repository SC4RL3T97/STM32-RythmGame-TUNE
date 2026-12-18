#include "buttons.h"
#include "board_config.h"
static uint8_t update(ButtonState state[BUTTON_COUNT],uint8_t raw,uint32_t now,int playing){
    uint8_t result=0;
    for(unsigned i=0;i<BUTTON_COUNT;i++){
        uint8_t value=(raw>>i)&1u; ButtonState *b=&state[i];
        if(value!=b->pending){b->pending=value;b->changed_at=now;}
        unsigned delay=i==4 ? (value ? 4u : 8u) : playing && i<4 ? 8u : BUTTON_DEBOUNCE_MS;
        if(value!=b->stable && (uint32_t)(now-b->changed_at)>=delay){
            b->stable=value;if(value) result|=(uint8_t)(1u<<i);
        }
    }
    return result;
}

uint8_t buttons_update(ButtonState state[BUTTON_COUNT],uint8_t raw,uint32_t now) {
    return update(state,raw,now,0);
}
uint8_t buttons_update_play(ButtonState state[BUTTON_COUNT],uint8_t raw,uint32_t now) {
    return update(state,raw,now,1);
}

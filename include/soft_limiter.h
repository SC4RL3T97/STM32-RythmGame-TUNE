#pragma once
#include <stdint.h>
/* Unity slope at the knee, symmetric compression, no makeup gain. */
static inline int16_t soft_limit(int16_t sample,unsigned mix){
    const int32_t knee=2000,span=1500;
    int32_t x=sample,mag=x<0?-x:x;
    if(!mix || mag<=knee)return sample;
    int32_t d=mag-knee;
    int32_t limited=knee+d*span/(d+span);
    if(mix<128)limited=mag-(mag-limited)*(int32_t)mix/128;
    return (int16_t)(x<0?-limited:limited);
}

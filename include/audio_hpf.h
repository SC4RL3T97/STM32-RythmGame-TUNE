#pragma once
#include <stdint.h>
/* 16 kHz, bilinear 300 Hz high-pass. Track the low-pass state in Q7.
   alpha = 2*tan(pi*300/16000)/(1+tan(pi*300/16000)) ~= 456/4096.
   Filtered input is bounded by +/-16384. |delta| <= 4194304,
   so the coefficient product fits signed 32 bits even at full reversal. */
static inline int32_t audio_hpf300(int32_t *low_q7,int32_t sample){
    int32_t delta=sample*128-*low_q7;
    int32_t step=(delta*456)/4096;
    *low_q7+=step;
    return (delta-step/2)/128;
}

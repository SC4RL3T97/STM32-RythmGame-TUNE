#ifndef BUTTONS_H
#define BUTTONS_H
#include <stdint.h>
enum { BUTTON_COUNT=6 };
typedef struct { uint8_t stable, pending; uint32_t changed_at; } ButtonState;
/* Raw bitmask uses bit=1 for pressed; update every 1-5ms.
 * returns bitmask of newly debounced presses. unsigned time rollover safe. */
uint8_t buttons_update(ButtonState state[BUTTON_COUNT],uint8_t raw,uint32_t now);
uint8_t buttons_update_play(ButtonState state[BUTTON_COUNT],uint8_t raw,uint32_t now);
#endif

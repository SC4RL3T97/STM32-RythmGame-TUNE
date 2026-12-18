#include "game_app.h"

#define DECLARE(id) extern const RgSong id##_easy,id##_hard,id##_expert
#define SONG(id) {&id##_easy,&id##_hard,&id##_expert,&id##_expert,&id##_expert}
#include "../generated/catalog.inc"

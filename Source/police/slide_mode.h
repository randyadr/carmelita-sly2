#ifndef SLIDE_MODE_H
#define SLIDE_MODE_H
/* 0 and 1 are the original one-byte skateboard preferences. */
enum { DECK_ORIGINAL, DECK_KH2, STEALTH_SLIDE, RIDE_COUNT };
extern H unsigned board_choice;
static inline bool slide_mode(void){return board_choice==STEALTH_SLIDE;}
#endif

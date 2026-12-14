#pragma once
/* Low bits are independent walk/run toggles. Preserve all four old
 * encodings and INI numbers. The F9 order differs from the file order. */
enum { ROPE_EXPERIMENTAL=0, ROPE_HEELS=4, ROPE_ONE=8, ROPE_TWO=12,
       ROPE_ONE_HALF=16, ROPE_EXPERIMENTAL_2=20, ROPE_MASK=28 };
static inline int classic_rope(unsigned flags){
 unsigned style=flags&ROPE_MASK;
 return style==ROPE_ONE||style==ROPE_TWO||style==ROPE_ONE_HALF;
}

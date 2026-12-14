/* Native screen 0x370 portrait swap, matching the existing Carmelita title gate.
   ABI mirrors this exact v0.136.3 Win64 libstdc++ runtime; no allocations or game data changes. */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#ifdef _WIN32
#define MS
#else
#define MS __attribute__((ms_abi))
#endif
typedef struct { void* first; void* last; void* cap; } Vec;
typedef struct { uint8_t primitive, unused, control, fVertexBytes; uint32_t rgba; Vec axy,ab; } Poly;
typedef struct { uint32_t idx,kind; Vec apoly; unsigned char rest[168]; } Elem;
typedef struct { float m[16], depth; int reveal; float offset[4],scale[4]; } State;
typedef struct { int group,pad; const Elem* elem; State st; float mx,my; } Piece;
typedef struct { float x0,y0,x1,y1; float gray,warm,blue,area; unsigned polys; } Box;
typedef struct { const Elem* elem; State st; Box box; unsigned first,last; int group; } Art;
_Static_assert(sizeof(Poly)==56,"SPOLY ABI");
_Static_assert(sizeof(State)==104,"HUDSTATE ABI");
_Static_assert(sizeof(Piece)==128,"CTLPIECE ABI");
_Static_assert(offsetof(Elem,apoly)==8,"SELEM ABI");

/* Exact Win64/libstdc++ screen asset ABI, checked against source headers. */
typedef struct { int oid; unsigned char pad0[20]; uint32_t dx,dy; unsigned char pad1[16]; Vec elems,groups; } Screen;
typedef struct { uint16_t sets,frames; uint32_t pad; Vec parts; } Group;
typedef struct { float duration; int id; Vec keys; } Part;
typedef struct { float t; uint32_t pad; Vec items; unsigned char rest[96]; } Key;
typedef struct { uint16_t element,slot,link; int16_t color; uint8_t interp,flags; uint16_t pad; int id; float m[6]; } Item;
_Static_assert(sizeof(Screen)==96 && offsetof(Screen,elems)==48,"SCREENOBJ ABI");
_Static_assert(sizeof(Group)==32 && sizeof(Part)==32 && sizeof(Key)==128 && sizeof(Item)==40,"timeline ABI");

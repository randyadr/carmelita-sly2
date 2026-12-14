#ifndef OB_WAVE_1478_H
#define OB_WAVE_1478_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The optional donor is a bounded RIFF PCM file, never a bank sound ID.
 * A smpl end is inclusive on disk and exclusive in this interface. */
#define OB_WAVE_MAX_BYTES (16u * 1024u * 1024u)
#define OB_AUDIO_CHUNK 4096u
typedef struct {
    const int16_t *samples;
    uint32_t rate, channels, frames, loop_start, loop_end;
    bool loop, has_smpl;
} OBWave;

bool ob_wave_parse(const void *bytes, size_t size, OBWave *out);
/* Writes at most capacity frames, preserving the intro and the exact loop.
 * cursor is the next source frame; returns zero after a non-looping sample. */
size_t ob_wave_fill(const OBWave *, uint32_t *cursor, int16_t *, size_t capacity);
#endif

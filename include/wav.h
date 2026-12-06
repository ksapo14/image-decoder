#ifndef WAV_H
#define WAV_H

#include <stdint.h>

typedef struct {
    int channels;      // 1 or 2
    int rate;          // samples per second, like 44100
    int bits;          // 8 or 16 bits per sample
    uint8_t *samples;  // the sound itself, ready to give to SDL
    uint32_t length;   // bytes in samples
} WavSound;

WavSound *load_wav(char *path); // NULL if it isnt an uncompressed 8 or 16 bit wav
void free_wav(WavSound *sound);

#endif

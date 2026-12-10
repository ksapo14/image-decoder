#ifndef WAV_H
#define WAV_H

#include <stdint.h>

// Structure for wav file sound metadata and sound data
typedef struct {
    int channels;      // 1 or 2
    int rate;          // samples per second, like 44100
    int bits;          // 8 or 16 bits per sample
    uint8_t *samples;  // the sound itself, ready to give to SDL
    uint32_t length;   // bytes in samples
} WavSound;

// Params: bytes - buffer containing the value | count - num of bytes to read
// Return: Decoded integer from little endian
// Reads in a little endiann value, necessary as least significant bit comes first
uint32_t read_le(uint8_t *bytes, int count);

// Params: path - path to wav file
// Return: the wav loaded onto the structure
// Get format and data from wav file
WavSound *load_wav(char *path); // NULL if it isnt an uncompressed 8 or 16 bit wav

// Params: sound - wavsound returned by load_wav
// Return: None
// Clean up sound buffer and then the wavsound object itself
void free_wav(WavSound *sound);

#endif

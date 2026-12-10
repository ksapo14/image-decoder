#include "../include/wav.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Params: bytes - buffer containing the value | count - num of bytes to read
// Return: Decoded integer from little endian
// numbers in a wav file are little endian (lowest byte first)
static uint32_t read_le(uint8_t *bytes, int count) {
    uint32_t value = 0;
    for (int i = count - 1; i >= 0; i--) {
        value = (value << 8) | bytes[i];
    }
    return value;
}

// reads an uncompressed (pcm) wav file. it starts with "RIFF", the file size and "WAVE", then it's chunks:
// each one is a 4 letter name, its size, and the bytes. we need "fmt " (what kind of sound it is)
// and "data" (the samples), anything else (like "LIST" with the song name) gets skipped
WavSound *load_wav(char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file); // a broken chunk size cant be bigger than the whole file
    fseek(file, 0, SEEK_SET);

    uint8_t header[12];
    if (fread(header, 1, 12, file) != 12 || memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) {
        fclose(file);
        return NULL;
    }

    WavSound *sound = calloc(1, sizeof(WavSound));
    if (sound == NULL) {
        fclose(file);
        return NULL;
    }
    int format = 0;
    uint8_t chunk[8];
    while (sound->samples == NULL && fread(chunk, 1, 8, file) == 8) {
        uint32_t size = read_le(chunk + 4, 4);
        if (size > (uint32_t) file_size) {
            size = (uint32_t) file_size;
        }

        if (memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            uint8_t fmt[16];
            if (fread(fmt, 1, 16, file) != 16) {
                break;
            }
            format = read_le(fmt, 2); // 1 means plain pcm, anything else is compressed
            sound->channels = read_le(fmt + 2, 2);
            sound->rate = read_le(fmt + 4, 4);
            sound->bits = read_le(fmt + 14, 2);
            fseek(file, size - 16 + size % 2, SEEK_CUR); // skip the rest of it (chunks are padded to an even size)
        } else if (memcmp(chunk, "data", 4) == 0 && format == 1) {
            sound->samples = malloc(size);
            if (sound->samples == NULL) {
                break;
            }
            sound->length = fread(sound->samples, 1, size, file); // less than size if the file got cut off
        } else {
            fseek(file, size + size % 2, SEEK_CUR); // a chunk we dont need
        }
    }
    fclose(file);

    // only plain 8 or 16 bit sound with 1 or 2 channels works
    if (sound->samples == NULL || format != 1 || (sound->bits != 8 && sound->bits != 16)
        || sound->channels < 1 || sound->channels > 2 || sound->rate < 1000 || sound->rate > 192000) {
        free_wav(sound);
        return NULL;
    }
    sound->length -= sound->length % (sound->channels * sound->bits / 8); // only whole samples
    if (sound->length == 0) {
        free_wav(sound);
        return NULL;
    }
    return sound;
}

void free_wav(WavSound *sound) {
    free(sound->samples);
    free(sound);
}

#ifndef DECODER_H
#define DECODER_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
    char encoding_type[3];
    int width;
    int height;
    int maximum_g;
    uint8_t *pixels;
} PGMImg;

PGMImg *load_image(FILE *file);
int *decode(PGMImg *image);

#endif
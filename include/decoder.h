#ifndef DECODER_H
#define DECODER_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
    char encoding_type[3];
    int width;
    int height;
    int maximum_g;
    uint32_t *pixels;
} PGMImg;

typedef struct {
    PGMImg *image;
    uint8_t *raw;
    int start;
    int end;
} DecodePortion;

PGMImg *load_image(FILE *file);
uint32_t *decode(PGMImg *image, FILE *file, int num_threads, double *time_out, int *steps);

#endif
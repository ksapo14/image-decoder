#ifndef DECODER_H
#define DECODER_H

#include <stdio.h>
#include <stdint.h>

typedef struct {
    char encoding_type[3];
    int width;
    int height;
    int maximum_g;
} PGMImg;

typedef struct {
    PGMImg *image;
    uint8_t *raw;
    uint8_t *out; // where the color pixels go (the texture's memory)
    int pitch;    // bytes in one row of out, can be more than width * 4
    int start;
    int end;
    int tint;     // -v: which thread this is, so it can color its pixels (-1 means no color)
} DecodePortion;

extern int show_threads; // -v: 1 makes each thread color the pixels it did, so you can see how the image got split up

PGMImg *load_image(FILE *file); // NULL if the file isnt a P5 or P2 pgm
int decode(PGMImg *image, FILE *file, void *out, int pitch, int num_threads, double *time_out, int *steps); // 1 if pixels are missing or theres not enough memory
int benchmark(PGMImg *image, FILE *file); // prints decode times for 1 to 16 threads, 1 if the pixels cant be read

#endif
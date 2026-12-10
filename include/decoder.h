#ifndef DECODER_H
#define DECODER_H

#include <stdio.h>
#include <stdint.h>

// Structure for header of the image
typedef struct {
    char encoding_type[3];
    int width;
    int height;
    int maximum_g;
} PGMImg;

// Structure for a specific portion of the image given to a thread to be decoded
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

// Params: file - PGM file that is to be read from
// Return: PGMImg image with header data, NULL if the file isnt a P5 or P2 pgm or the header is broken
// Reads just the header (P5 or P2, width, height, max gray) and leaves the file right where the pixels start
PGMImg *load_image(FILE *file);

// Params: image - pgm header information | file - pgm file that is being read from | out - argb output buffer | pitch - bytes in one row of out |
// num_threads - number of threads used | time_out - stores conversion time in ms | steps - how many steps conversion took
// Return: 0 on success and 1 when pixels cant be allocated or reading failure
// Decodes the image into argb format that is readable by sdl2 renderer, gives us time and steps it took for analysis
int decode(PGMImg *image, FILE *file, void *out, int pitch, int num_threads, double *time_out, int *steps);

// Params: image - pgm header info | file - pgm file to be read from
// Return: 0 for success, 1 if the pixels cant be read (or theres not enough memory)
// Runs 20 decodes with 1, 2, 4, 8 and 16 threads and displays avg times, speedups and pixel read times
int benchmark(PGMImg *image, FILE *file);

#endif

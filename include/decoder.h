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

// Structure for a specific portion of the video given to a thread to be decoded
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
// Return: PGMImg image with header data
// Loads the file into an image structure
PGMImg *load_image(FILE *file); // NULL if the file isnt a P5 pgm

// Params: pixels - argb pixels to tint | from - starting pixel index | to - ending pixel index | thread - thread number
// Return: None
// Tints gray pixels scaled by each pixels grayscale value for viewing how work is split with -v
void tint_pixels(uint32_t *pixels, int from, int to, int thread);

// Params: arg - pointer to DecodePortion that tells thread which pixels to convert
// Return: zero when portion done
// Converts grayscale pixels to argb format that can be outputted to SDL, tints them if thread colors with -v
int decode_portion(void *arg);

// Params: image - image to view dimensions from | out - argb output buffer | pitch - bytes before rows for rendering
// Return: None
// Zeroes output rows before conversion so output does not take time allocating resources
void touch_rows(PGMImg *image, void *out, int pitch);

// Params: image - image dimensions | raw - grayscale pixel buffer | out - argb output buffer | pitch - bytes before rows |
// num_threads - number of SDL threds to start
// Return: elapsed time ms for conversion
// Splits pixels between threads and converts into out, also returns time for the conversion
double convert_on_threads(PGMImg *image, uint8_t *raw, void *out, int pitch, int num_threads);

// Params: image - pgm header information | file - pgm file that is being read from | out - argb output buffer | pitch - bytes before rows |
// num_threads - number of threads used | time_out - stores conversion time in ms | steps - how many steps conversion took
// Return: 0 on success and 1 when pixels cant be allocated or reading failure
// Decodes the image into argb format that is readable by sdl2 renderer, gives us time and steps it took for analysis
int decode(PGMImg *image, FILE *file, void *out, int pitch, int num_threads, double *time_out, int *steps); // 1 if pixels are missing or theres not enough memory

// Params: image - pgm header info | file - pgm file to be read from
// Return: 0 for succes and 1 on fail like decode above
// Runs 20 decodes with 1, 2, 4, 8 and 16 threads and displays avg times, speedups and pixel read times
int benchmark(PGMImg *image, FILE *file); // prints decode times for 1 to 16 threads, 1 if the pixels cant be read

#endif
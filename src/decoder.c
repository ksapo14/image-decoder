#include "../include/decoder.h"
#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <time.h>

PGMImg *load_image(FILE *file) {
    // First two characters of header encoding_type
    PGMImg *image = malloc(sizeof(PGMImg));

    for (int i = 0; i < 2; i++) {
        image->encoding_type[i] = (char) fgetc(file);
    }

    image->encoding_type[2] = '\0';

    fseek(file, 1, SEEK_CUR);

    char *width_str = read_until(file, ' ');
    int width_int = atoi(width_str);

    image->width = width_int;

    free(width_str);

    char *height_str = read_until(file, '\n');
    int height_int = atoi(height_str);

    image->height = height_int;

    free(height_str);

    char *maximim_g_str = read_until(file, '\n');
    int maximim_g_int = atoi(maximim_g_str);

    image->maximum_g = maximim_g_int;

    free(maximim_g_str);

    return image;
}

void *decode_portion(void *arg) {
    DecodePortion *portion = (DecodePortion *) arg;
    uint32_t *pixels = portion->image->pixels;
    uint8_t *pict = portion->raw;

    for (int i = portion->start; i < portion->end; i++) {
        uint32_t px = pict[i];
        // bit shifting for argb conversion from grayscale, distributing brightness across volor channels
        pixels[i] = (0xFF << 24) | (px << 16) | (px << 8) | px;
    }
    return NULL;
}

uint32_t *decode(PGMImg *image, FILE *file, int num_threads, double *time_out, int *steps) {

    uint8_t *raw = malloc((size_t) (image->width * image->height) * sizeof(uint8_t));
    image->pixels = malloc((size_t) (image->width * image->height) * sizeof(uint32_t));

    size_t bytes_read = fread(raw, 1, image->width * image->height, file);  

    pthread_t *threads = malloc(num_threads * sizeof(pthread_t));
    DecodePortion *portion = malloc(num_threads * sizeof(DecodePortion));

    int split = (image->width * image->height) / num_threads; // evenly splitting image
    int remainder = (image->width * image->height) % num_threads;

    int space = 0; // space already decoded before going to start

    struct timespec start,end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < num_threads; i++) {
        int len = split;
        if (i < remainder) {
            len = split + 1;
        }
        
        portion[i].image = image;
        portion[i].raw = raw;
        portion[i].start = space;
        portion[i].end = space + len;

        space += len;

        pthread_create(&threads[i], NULL, decode_portion, &portion[i]);
    }

    // Method 1: Create in detached state
    // Method 2: Create shared queue, before a thread exits, id on queue
    // conter: increment on ender, decrement on leave, semifor.h, semwait + semfor
    
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
        // clock_gettime(CLOCK_MONOTONIC, &end);
        // fprintf(stderr, "%d %f ", i, elapsed_ms(start,end));
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    free(threads);
    free(portion);
    free(raw);

    *time_out = elapsed_ms(start,end);
    
    if (remainder) {
        *steps = split+1;
    } else {
        *steps = split;
    }

    return image->pixels;
}

// int main() {
//     // open file with read byte 
//     FILE *file = fopen("./assets/strawberry_image.pgm", "rb");

//     PGMImg *image = load_image(file);

//     uint32_t *decoded = decode(image, 1);

//     printf("\n");

//     free(image);
//     free(decoded);
//     fclose(file);
//     return 0;
// }
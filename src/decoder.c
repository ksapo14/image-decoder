#include "../include/decoder.h"
#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <SDL.h> // for the threads, so the whole project uses SDL2
#include <time.h>

int show_threads = 0; // -v (main sets it)

PGMImg *load_image(FILE *file) {
    // First two characters of header encoding_type
    PGMImg *image = malloc(sizeof(PGMImg));

    for (int i = 0; i < 2; i++) {
        image->encoding_type[i] = (char) fgetc(file);
    }

    image->encoding_type[2] = '\0';

    // only binary pgm (P5) works, so stop before reading the rest of the header if it isnt one
    // (otherwise a file thats not a picture at all, like /dev/zero, could keep it reading forever)
    if (strcmp(image->encoding_type, "P5") != 0) {
        free(image);
        return NULL;
    }

    fseek(file, 1, SEEK_CUR);

    skip_comments(file); // some programs (like gimp) put comment lines starting with # in the header
    char *width_str = read_word(file);
    int width_int = atoi(width_str);

    image->width = width_int;

    free(width_str);

    skip_comments(file);
    char *height_str = read_word(file);
    int height_int = atoi(height_str);

    image->height = height_int;

    free(height_str);

    skip_comments(file);
    char *maximim_g_str = read_until(file, '\n');
    int maximim_g_int = atoi(maximim_g_str);

    image->maximum_g = maximim_g_int;

    free(maximim_g_str);

    // only one byte per pixel (max gray up to 255) works, anything else is a broken or different file
    // 16384 is the biggest texture most gpus take, and it keeps width * height small enough for an int
    if (image->width < 1 || image->height < 1
        || image->width > 16384 || image->height > 16384
        || image->maximum_g < 1 || image->maximum_g > 255) {
        free(image);
        return NULL;
    }

    return image;
}

// -v: colors pixels from..to (already gray) with thread number thread's color, keeping how bright they are
void tint_pixels(uint32_t *pixels, int from, int to, int thread) {
    uint32_t colors[6] = { 0xFF6060, 0x60FF60, 0x6080FF, 0xFFE060, 0x60FFFF, 0xFF60FF }; // red, green, blue, yellow, cyan, pink
    uint32_t color = colors[thread % 6];
    for (int x = from; x < to; x++) {
        uint32_t gray = pixels[x] & 0xFF;
        uint32_t r = gray * ((color >> 16) & 0xFF) / 255;
        uint32_t g = gray * ((color >> 8) & 0xFF) / 255;
        uint32_t b = gray * (color & 0xFF) / 255;
        pixels[x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
    }
}

int decode_portion(void *arg) {
    DecodePortion *portion = (DecodePortion *) arg;
    uint8_t *pict = portion->raw;
    int width = portion->image->width;

    // start and end count pixels from the top left, so go one row at a time (or the part of a row this thread has)
    // because rows in out are pitch bytes apart. a plain loop over each row also lets the compiler speed it up
    int i = portion->start;
    while (i < portion->end) {
        int y = i / width;
        int row_end = (y + 1) * width;
        if (row_end > portion->end) {
            row_end = portion->end;
        }
        uint8_t *gray = pict + (size_t) y * width;
        uint32_t *pixels = (uint32_t *) (portion->out + (size_t) y * portion->pitch);

        for (int x = i - y * width; x < row_end - y * width; x++) {
            uint32_t px = gray[x];
            if (portion->image->maximum_g != 255) { // stretch 0..maximum_g to 0..255 so dark files still use the full range
                px = px * 255 / portion->image->maximum_g;
                if (px > 255) {
                    px = 255; // pixel was brighter than maximum_g, so just make it white
                }
            }
            // bit shifting for argb conversion from grayscale, distributing brightness across volor channels
            pixels[x] = (0xFFu << 24) | (px << 16) | (px << 8) | px; // u so the shift doesnt go into the sign bit of an int
        }
        if (portion->tint >= 0) { // -v: color this thread's part so you can see which thread did it
            tint_pixels(pixels, i - y * width, row_end - y * width, portion->tint);
        }
        i = row_end;
    }
    return 0;
}

// touches out once before timing. the first write to each page of the texture's memory is slow (the os has to set it up)
// and with lots of threads they all wait on that, so this keeps Time about the conversion only.
// row by row so we only write the image's part of each row, not past the end of the texture's memory
void touch_rows(PGMImg *image, void *out, int pitch) {
    for (int y = 0; y < image->height; y++) {
        memset((uint8_t *) out + (size_t) y * pitch, 0, (size_t) image->width * sizeof(uint32_t));
    }
}

// splits the pixels evenly across num_threads SDL threads that each convert their own part into out,
// then waits for all of them. returns how long that took in ms
double convert_on_threads(PGMImg *image, uint8_t *raw, void *out, int pitch, int num_threads) {
    SDL_Thread **threads = malloc(num_threads * sizeof(SDL_Thread *));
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
        portion[i].out = (uint8_t *) out;
        portion[i].pitch = pitch;
        portion[i].start = space;
        portion[i].end = space + len;
        portion[i].tint = show_threads ? i : -1;

        space += len;

        threads[i] = SDL_CreateThread(decode_portion, "decode", &portion[i]);
        if (threads[i] == NULL) { // couldnt start a thread, so just do this part here instead
            decode_portion(&portion[i]);
        }
    }

    // Method 1: Create in detached state
    // Method 2: Create shared queue, before a thread exits, id on queue
    // conter: increment on ender, decrement on leave, semifor.h, semwait + semfor
    
    for (int i = 0; i < num_threads; i++) {
        SDL_WaitThread(threads[i], NULL); // does nothing for a thread that never started
        // clock_gettime(CLOCK_MONOTONIC, &end);
        // fprintf(stderr, "%d %f ", i, elapsed_ms(start,end));
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    free(threads);
    free(portion);

    return elapsed_ms(start,end);
}

int decode(PGMImg *image, FILE *file, void *out, int pitch, int num_threads, double *time_out, int *steps) {

    uint8_t *raw = malloc((size_t) (image->width * image->height) * sizeof(uint8_t));
    if (raw == NULL) { // not enough memory for an image this big
        return 1;
    }

    size_t bytes_read = fread(raw, 1, image->width * image->height, file);  

    if (bytes_read != (size_t) (image->width * image->height)) { // file ended before all the pixels
        free(raw);
        return 1;
    }

    touch_rows(image, out, pitch);
    *time_out = convert_on_threads(image, raw, out, pitch, num_threads);
    free(raw);

    // steps: the most pixels any one thread had to convert
    int split = (image->width * image->height) / num_threads;
    int remainder = (image->width * image->height) % num_threads;
    if (remainder) {
        *steps = split+1;
    } else {
        *steps = split;
    }

    return 0;
}

// decodes the same image 20 times with 1, 2, 4, 8 and 16 threads and prints the average time for each,
// so you can see how much the threads help. no window, just a table. returns 1 if the pixels cant be read
int benchmark(PGMImg *image, FILE *file) {
    long pixels_at = ftell(file); // where the pixels start, so every run can read them again
    int pitch = image->width * sizeof(uint32_t);
    uint8_t *out = malloc((size_t) image->height * pitch);
    if (out == NULL) {
        return 1;
    }

    int counts[] = { 1, 2, 4, 8, 16 };
    double first = 0.0; // the 1 thread time, to work out the speedup
    for (int c = 0; c < 5; c++) {
        double total = 0.0;
        for (int run = 0; run < 20; run++) {
            double time_decode = 0.0;
            int steps = 0;
            fseek(file, pixels_at, SEEK_SET);
            if (decode(image, file, out, pitch, counts[c], &time_decode, &steps) != 0) {
                free(out);
                return 1;
            }
            total += time_decode;
        }
        double average = total / 20;
        if (c == 0) {
            first = average;
            fprintf(stdout, "threads   time (ms)   speedup\n"); // only once the first runs worked
        }
        fprintf(stdout, "%7d %11.3f %8.2fx\n", counts[c], average, first / average);
    }

    // loading: how long reading all the pixels from the file takes (one fread).
    // its the same for every thread count, so it only gets timed once
    size_t size = (size_t) image->width * image->height;
    double load_total = 0.0;
    for (int run = 0; run < 20; run++) {
        struct timespec start, end;
        fseek(file, pixels_at, SEEK_SET);
        clock_gettime(CLOCK_MONOTONIC, &start);
        size_t got = fread(out, 1, size, file);
        clock_gettime(CLOCK_MONOTONIC, &end);
        if (got == size) {
            load_total += elapsed_ms(start, end);
        }
    }
    fprintf(stdout, "Load: %.3f ms (reading the pixels from the file)\n", load_total / 20);

    free(out);
    return 0;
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
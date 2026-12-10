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
    if (image == NULL) {
        return NULL;
    }

    for (int i = 0; i < 2; i++) {
        image->encoding_type[i] = (char) fgetc(file);
    }

    image->encoding_type[2] = '\0';

    // P5 is the binary kind of pgm and P2 is the plain text kind (the pixels are written out as numbers).
    // stop before reading the rest of the header if its neither
    // (otherwise a file thats not a picture at all, like /dev/zero, could keep it reading forever)
    if (strcmp(image->encoding_type, "P5") != 0 && strcmp(image->encoding_type, "P2") != 0) {
        free(image);
        return NULL;
    }

    image->width = read_number_from(file); // skips the spaces and # comment lines before each one (gimp adds a comment)
    image->height = read_number_from(file);
    image->maximum_g = read_number_from(file);

    // after the max gray theres exactly one space or newline and then the pixels start, so only skip that one
    // (a pixel can be the same byte as a space). windows line endings put \r\n there, which counts as one too
    int c = fgetc(file);
    if (c == '\r') {
        c = fgetc(file);
        if (c != '\n') {
            ungetc(c, file); // just \r, so that was a pixel
        }
    }

    // max gray up to 255 is one byte per pixel, up to 65535 is two (16 bit), anything else is a broken or different file
    // 16384 is the biggest texture most gpus take, and it keeps width * height small enough for an int
    if (image->width < 1 || image->height < 1
        || image->width > 16384 || image->height > 16384
        || image->maximum_g < 1 || image->maximum_g > 65535) {
        free(image);
        return NULL;
    }

    return image;
}

// Params: pixels - argb pixels to tint | from - starting pixel index | to - ending pixel index | thread - thread number
// Return: None
// -v: colors pixels from..to (already gray) with thread number thread's color, keeping how bright they are
static void tint_pixels(uint32_t *pixels, int from, int to, int thread) {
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

// Params: arg - pointer to DecodePortion that tells thread which pixels to convert
// Return: zero when portion done
// Converts grayscale pixels to argb format that can be outputted to SDL, tints them if thread colors with -v
static int decode_portion(void *arg) {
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
            if (portion->image->maximum_g < 255) { // stretch 0..maximum_g to 0..255 so dark files still use the full range
                px = px * 255 / portion->image->maximum_g;
                if (px > 255) {
                    px = 255; // pixel was brighter than maximum_g, so just make it white
                }
            }
            // bit shifting for argb conversion from grayscale, distributing brightness across color channels
            pixels[x] = (0xFFu << 24) | (px << 16) | (px << 8) | px; // u so the shift doesnt go into the sign bit of an int
        }
        if (portion->tint >= 0) { // -v: color this thread's part so you can see which thread did it
            tint_pixels(pixels, i - y * width, row_end - y * width, portion->tint);
        }
        i = row_end;
    }
    return 0;
}

// Params: image - image to view dimensions from | out - argb output buffer | pitch - bytes in one row of out
// Return: None
// touches out once before timing. the first write to each page of the texture's memory is slow (the os has to set it up)
// and with lots of threads they all wait on that, so this keeps Time about the conversion only.
// row by row so we only write the image's part of each row, not past the end of the texture's memory
static void touch_rows(PGMImg *image, void *out, int pitch) {
    for (int y = 0; y < image->height; y++) {
        memset((uint8_t *) out + (size_t) y * pitch, 0, (size_t) image->width * sizeof(uint32_t));
    }
}

// Params: image - image dimensions | raw - grayscale pixel buffer | out - argb output buffer | pitch - bytes in one row of out |
// num_threads - number of SDL threads to start
// Return: elapsed time ms for conversion, -1 if theres not enough memory to start the threads
// splits the pixels evenly across num_threads SDL threads that each convert their own part into out,
// then waits for all of them
static double convert_on_threads(PGMImg *image, uint8_t *raw, void *out, int pitch, int num_threads) {
    SDL_Thread **threads = malloc(num_threads * sizeof(SDL_Thread *));
    DecodePortion *portion = malloc(num_threads * sizeof(DecodePortion));
    if (threads == NULL || portion == NULL) { // not enough memory, decode says so
        free(threads);
        free(portion);
        return -1;
    }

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

    for (int i = 0; i < num_threads; i++) {
        SDL_WaitThread(threads[i], NULL); // does nothing for a thread that never started
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    free(threads);
    free(portion);

    return elapsed_ms(start,end);
}

// Params: value - one pixel as read from the file | maximum_g - the image's max gray
// Return: the pixel as one byte
// keeps a pixel from going past max gray, and turns a 16 bit one (max gray over 255) into 0 to 255.
// with max gray up to 255 it stays as it is, the threads stretch those to 0 to 255 like for any P5
static uint8_t fit_gray(int value, int maximum_g) {
    if (value < 0) {
        value = 0;
    }
    if (value > maximum_g) {
        value = maximum_g;
    }
    if (maximum_g > 255) {
        value = value * 255 / maximum_g;
    }
    return (uint8_t) value;
}

// Params: image - pgm header info | file - pgm file, right where the pixels start | raw - where the pixels go, one byte each
// Return: 0 on success, 1 if the file ends before all the pixels (or theres not enough memory)
// reads every pixel into raw, one byte each. a normal P5 (max gray up to 255) is already like that so its one fread.
// a 16 bit P5 has two bytes per pixel (the bigger one first) and P2 has the numbers written out as text,
// so those get turned into one byte here, before the threads start
static int read_pixels(PGMImg *image, FILE *file, uint8_t *raw) {
    size_t count = (size_t) image->width * image->height;

    if (strcmp(image->encoding_type, "P2") == 0) {
        for (size_t i = 0; i < count; i++) {
            int value = 0;
            if (fscanf(file, "%d", &value) != 1) {
                return 1;
            }
            raw[i] = fit_gray(value, image->maximum_g);
        }
        return 0;
    }

    if (image->maximum_g <= 255) {
        return fread(raw, 1, count, file) != count;
    }

    // 16 bit: one row at a time, so theres never a second copy of the whole image
    size_t row_bytes = (size_t) image->width * 2;
    uint8_t *row = malloc(row_bytes);
    if (row == NULL) {
        return 1;
    }
    for (int y = 0; y < image->height; y++) {
        if (fread(row, 1, row_bytes, file) != row_bytes) {
            free(row);
            return 1;
        }
        for (int x = 0; x < image->width; x++) {
            raw[(size_t) y * image->width + x] = fit_gray((row[2 * x] << 8) | row[2 * x + 1], image->maximum_g);
        }
    }
    free(row);
    return 0;
}

// read_pixels gets every pixel as one byte first, then convert_on_threads splits the converting across the threads
int decode(PGMImg *image, FILE *file, void *out, int pitch, int num_threads, double *time_out, int *steps) {

    uint8_t *raw = malloc((size_t) (image->width * image->height) * sizeof(uint8_t));
    if (raw == NULL) { // not enough memory for an image this big
        return 1;
    }

    if (read_pixels(image, file, raw) != 0) { // file ended before all the pixels
        free(raw);
        return 1;
    }

    touch_rows(image, out, pitch);
    *time_out = convert_on_threads(image, raw, out, pitch, num_threads);
    free(raw);
    if (*time_out < 0) { // not enough memory to start the threads
        return 1;
    }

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

// every run goes back to where the pixels start and decodes them again. no window, just the table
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
        int steps = 0;
        for (int run = 0; run < 20; run++) {
            double time_decode = 0.0;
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
            fprintf(stdout, "threads   time (ms)   speedup  steps\n"); // only once the first runs worked
        }
        fprintf(stdout, "%7d %11.3f %8.2fx  %d\n", counts[c], average, first / average, steps);
    }

    // loading: how long reading all the pixels from the file takes (one fread, or reading the numbers for P2).
    // its the same for every thread count, so it only gets timed once
    double load_total = 0.0;
    for (int run = 0; run < 20; run++) {
        struct timespec start, end;
        fseek(file, pixels_at, SEEK_SET);
        clock_gettime(CLOCK_MONOTONIC, &start);
        int failed = read_pixels(image, file, out); // out has room for 4 bytes per pixel, this needs 1
        clock_gettime(CLOCK_MONOTONIC, &end);
        if (failed == 0) {
            load_total += elapsed_ms(start, end);
        }
    }
    fprintf(stdout, "Load: %.3f ms (reading the pixels from the file)\n", load_total / 20);

    free(out);
    return 0;
}

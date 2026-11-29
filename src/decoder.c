#include "../include/decoder.h"
#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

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

    fprintf(stdout, "%d\n", image->width);

    free(width_str);

    char *height_str = read_until(file, '\n');
    int height_int = atoi(height_str);

    image->height = height_int;

    fprintf(stdout, "%d\n", image->height);

    free(height_str);

    char *maximim_g_str = read_until(file, '\n');
    int maximim_g_int = atoi(maximim_g_str);

    image->maximum_g = maximim_g_int;

    fprintf(stdout, "%d\n", image->maximum_g);

    free(maximim_g_str);

    image->pixels = malloc(image->width * image->height * sizeof(uint_8))

    return image;
}

int *decode(PGMImg *image) {
    
}

int main() {
    // open file with read byte 
    FILE *file = fopen("./assets/strawberry_image.pgm", "rb");

    PGMImg *image = load_image(file);

    printf("\n");
    fclose(file);
    return 0;
}
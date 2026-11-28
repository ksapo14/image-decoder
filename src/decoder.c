#include "../include/decoder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

PGMImg *load_image(FILE *file) {
    PGMImg *image;

    char type[3]; // Header encoding type is 2 char + null term
    for (int i = 0; i < 2; i++) {
        head_type[i] = (char) fgetc(file);
    }

    type[2] = "\0";



    image->encoding_type = type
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
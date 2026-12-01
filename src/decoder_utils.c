#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>

char *read_until(FILE *file, char symbol) {
    int count = 0;

    while (fgetc(file) != symbol) {
        count++;
    }
    fseek(file, -count-1, SEEK_CUR);

    char *output_str = malloc((count+1) * sizeof(char));

    for (int i = 0; i < count; i++) {
        output_str[i] = fgetc(file);
    }
    output_str[count] = '\0';

    fseek(file, 1, SEEK_CUR); // skip end

    return output_str;
}

double elapsed_ms(struct timespec start, struct timespec end) {
    return (double) (end.tv_sec - start.tv_sec) * 1000.0 + (double) (end.tv_nsec - start.tv_nsec) / 1000000;
}
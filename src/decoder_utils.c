#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>

char *read_until(FILE *file, char symbol) {
    int count = 0;
    int c;

    while ((c = fgetc(file)) != symbol) {
        if (c == EOF) {
            return calloc(1, sizeof(char)); // file ended before symbol, give back "" so atoi makes it 0
        }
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

// reads up to the next space, tab or newline, so a number can end either way
// (the header can be all on one line like "P5 640 480 255" or split over a few lines)
char *read_word(FILE *file) {
    char *output_str = malloc(32 * sizeof(char)); // numbers in a header are short
    int count = 0;
    int c = fgetc(file);
    while (c != EOF && c != ' ' && c != '\t' && c != '\n' && c != '\r' && count < 31) {
        output_str[count] = (char) c;
        count++;
        c = fgetc(file);
    }
    output_str[count] = '\0';
    return output_str;
}

// skips spaces, newlines and comment lines (they start with #) so the next read starts at a number
void skip_comments(FILE *file) {
    int c = fgetc(file);
    while (c == '#' || c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        if (c == '#') {
            while (c != '\n' && c != EOF) {
                c = fgetc(file);
            }
        }
        c = fgetc(file);
    }
    ungetc(c, file); // put back the first character that wasnt part of a comment
}

double elapsed_ms(struct timespec start, struct timespec end) {
    return (double) (end.tv_sec - start.tv_sec) * 1000.0 + (double) (end.tv_nsec - start.tv_nsec) / 1000000;
}
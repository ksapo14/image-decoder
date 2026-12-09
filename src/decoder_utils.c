#include "../include/decoder_utils.h"
#include <stdio.h>
#include <stdlib.h>

// reads up to the next space, tab or newline, so a number can end either way
// (the header can be all on one line like "P5 640 480 255" or split over a few lines).
// the space or newline after it is left in the file, the max gray needs to know which one it was
char *read_word(FILE *file) {
    char *output_str = malloc(32 * sizeof(char)); // numbers in a header are short
    int count = 0;
    int c = fgetc(file);
    while (c != EOF && c != ' ' && c != '\t' && c != '\n' && c != '\r' && count < 31) {
        output_str[count] = (char) c;
        count++;
        c = fgetc(file);
    }
    ungetc(c, file);
    output_str[count] = '\0';
    return output_str;
}

// skips spaces and comments, then reads the next number of the header (width, height or max gray).
// -1 if its not a whole number, so 640abc or a number too big for an int doesnt get through
int read_number_from(FILE *file) {
    skip_comments(file);
    char *word = read_word(file);
    char *end = NULL;
    long value = strtol(word, &end, 10);
    if (end == word || *end != '\0' || value < 0 || value > 1000000) {
        value = -1;
    }
    free(word);
    return (int) value;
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
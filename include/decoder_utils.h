#ifndef DECODER_UTILS_H
#define DECODER_UTILS_H
#include <stdio.h>
#include <time.h>

char *read_word(FILE *file);
void skip_comments(FILE *file);
int read_number_from(FILE *file); // -1 if the next thing in the header isnt a whole number
double elapsed_ms(struct timespec start, struct timespec end);

#endif
#ifndef DECODER_UTILS_H
#define DECODER_UTILS_H
#include <stdio.h>
#include <time.h>

char *read_until(FILE *file, char symbol);
char *read_word(FILE *file);
void skip_comments(FILE *file);
double elapsed_ms(struct timespec start, struct timespec end);

#endif
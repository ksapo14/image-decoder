#ifndef DECODER_UTILS_H
#define DECODER_UTILS_H
#include <stdio.h>
#include <time.h>

char *read_until(FILE *file, char symbol);
double elapsed_ms(struct timespec start, struct timespec end);

#endif
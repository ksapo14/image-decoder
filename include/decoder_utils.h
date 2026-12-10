#ifndef DECODER_UTILS_H
#define DECODER_UTILS_H
#include <stdio.h>
#include <time.h>

// Params: file - the file that is to get read from
// Return: String of the word that was read from file, NULL if theres not enough memory
// Reads until end of word whether thats a space, newline, tab or eof
char *read_word(FILE *file);

// Params: file - the file that is getting read from
// Return: None
// Skips spaces, comments, newlines so read starts at number
void skip_comments(FILE *file);

// Params: file - the file that is getting read from
// Return: the next number in the header, -1 if it isnt a whole number (so 640abc or a number too big for an int doesnt get through)
// Skips spaces and comments, then reads the width, height or max gray
int read_number_from(FILE *file);

// Params: start - start time | end - ending time
// Return: time in decimal milliseconds
// Works out how long something took from two clock_gettime readings
double elapsed_ms(struct timespec start, struct timespec end);

#endif

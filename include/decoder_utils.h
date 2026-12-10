#ifndef DECODER_UTILS_H
#define DECODER_UTILS_H
#include <stdio.h>
#include <time.h>

// Params: file - the file that is read from | symbol - the character to read until
// Return: String of what was read until symbol
// Reads the file in for characters until a symbol delimiter
char *read_until(FILE *file, char symbol);

// Params: file - the file that is to get read from
// Return: String of the word that was read from file
// Reads until end of word whether thats a space, newline, tab or eof
char *read_word(FILE *file);

// Params: file - the file that is getting read from
// Return: Nothing
// Skips spaces, comments, newlines so read starts at number
void skip_comments(FILE *file);
int read_number_from(FILE *file); // -1 if the next thing in the header isnt a whole number

// Params: start - start time | end - ending time
// Return: time in decimal milliseconds
// How much time is elapsed from the start and end in milliseconds
double elapsed_ms(struct timespec start, struct timespec end);

#endif
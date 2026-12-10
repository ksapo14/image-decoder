#ifndef RENDERER_H
#define RENDERER_H
#include <SDL.h> // sdl2-config adds the SDL2 folder, so this works on mac and linux
#include "../include/decoder.h"

// Params: image - pgm header info | file - pgm file being read from | num_threads - user inputted number of threads for decoding |
// folder - where frames stored | fps - targer fps | sound - wav file storing sound path
// Return: 0 with succesful playback and 1 with video, decode or wav failure
// Decodes image or video and then renders to the screen with sound (if available and audio device registers)
int render(PGMImg *image, FILE *file, int num_threads, char *folder, int fps, char *sound); // folder and sound are "" when not used

#endif
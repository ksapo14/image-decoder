#ifndef RENDERER_H
#define RENDERER_H
#include <SDL.h> // sdl2-config adds the SDL2 folder, so this works on mac and linux
#include "../include/decoder.h"

// Params: image - pgm header info | file - pgm file being read from | num_threads - user inputted number of threads for decoding |
// folder - where frames are stored ("" when not used) | fps - target fps | sound - path to the wav file ("" when not used)
// Return: 0 with successful playback, 1 with a video, decode or wav failure
// Opens the window, decodes the first image into it, opens the sound (-a), then plays until the window is closed
int render(PGMImg *image, FILE *file, int num_threads, char *folder, int fps, char *sound);

#endif

#ifndef RENDERER_H
#define RENDERER_H
#include <SDL.h> // sdl2-config adds the SDL2 folder, so this works on mac and linux
#include "../include/decoder.h"

int render(PGMImg *image, FILE *file, int num_threads, char *folder, int fps, char *sound); // folder and sound are "" when not used

#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <SDL2/SDL.h>
#include <ctype.h>
#include "../include/renderer.h"
#include "../include/decoder.h"

int render(PGMImg *image) {
    SDL_Init(SDL_INIT_VIDEO);

    SDL_Window *window = SDL_CreateWindow(
        "pgmview",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        (image->width < 1000) ? image->width : 1000 ,
        (image->height < 600) ? image->height : 600,
        SDL_WINDOW_RESIZABLE
    );

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_ACCELERATED
    );

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        image->width,
        image->height
    );

    void *pixels = NULL;
    int pitch = 0;

    // interlacing
    // allocates pixels, assigns pitch
    if (SDL_LockTexture(texture, NULL, &pixels, &pitch) == 0) { // only one thread at a time right now
        uint8_t *row = (uint8_t *) pixels;

        for (int y = 0; y < image->height; y++) {
            uint32_t *dst = (uint32_t *) row; // progress row by index * bytes progression
            for (int x = 0; x < image->width; x++) {
                dst[x] = image->pixels[(size_t) x + (size_t) y * (size_t) image->width];
            }
            row += pitch;
        } 

        SDL_UnlockTexture(texture);
    }

    SDL_Event event;
    int quit = 0;
    while (quit == 0) {
        while (SDL_PollEvent(&event)){
            if (event.type == SDL_QUIT) {
                quit = 1;
            }
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
    }
    
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}

int main(int argc, char **argv) {
    int num_threads = 0;
    char imageurl[200];
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i],"-u")) {
            if (strlen(argv[i+1]) < 200) {
                strcpy(imageurl, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -u");
            }
        } 
        
        if (strcmp(argv[i],"-t")) {
            num_threads = atoi(argv[i+1]);
            if (num_threads < 1) {
                fprintf(stderr, "Invalid Argument For Tag -t");
                exit(0);
            }
        }
    }

    // open file with read byte 
    FILE *file = fopen(imageurl ? imageurl : "../assets/1080pmountains.pgm", "rb");

    PGMImg *image = load_image(file);

    double time_decode = 0.0;
    int steps = 0;
    uint32_t *decoded = decode(image, file, 4, &time_decode, &steps);

    fprintf(stdout, "Time: %fms\n", time_decode);
    fprintf(stdout, "Steps: %d\n", steps);

    render(image);

    free(image);
    free(decoded);
    fclose(file);

    return 0;
}
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <SDL2/SDL.h>
#include "../include/renderer.h"
#include "../include/decoder.h"

int main() {
    // open file with read byte 
    FILE *file = fopen("./assets/strawberry_image.pgm", "rb");

    PGMImg *image = load_image(file);

    uint32_t *decoded = decode(image, file, 1);

    SDL_Init(SDL_INIT_VIDEO);

    SDL_Window *window = SDL_CreateWindow(
        "pgmview",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        image->width,
        image->height,
        SDL_WINDOW_SHOWN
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

    // allocates pixels, assigns pitch
    if (SDL_LockTexture(texture, NULL, &pixels, &pitch) == 0) {
        uint8_t *row = (uint8_t *) pixels;

        for (int y = 0; y < 600; y++) {
            uint32_t *dst = (uint32_t *) row; // progress row by index * bytes progression
            for (int x = 0; x < 600; x++) {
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
    SDL_DestroyTexture(texture);
    SDL_DestroyWindow(window);
    SDL_Quit();

    free(image);
    free(decoded);
    fclose(file);

    return 0;
}
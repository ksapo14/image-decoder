#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <SDL.h>
#include "../include/renderer.h"
#include "../include/decoder.h"
#include "../include/wav.h"

// Params: image - pgm header info | pixels - the texture's memory, already decoded | pitch - bytes in one row of pixels
// Return: None
// only for test.sh: with PGMVIEW_TEST_PIXELS set, prints the color of every pixel of a tiny image (up to 64 pixels),
// so the tests can check the decoding itself and not just that something showed up
static void print_pixels_for_tests(PGMImg *image, void *pixels, int pitch) {
    if (getenv("PGMVIEW_TEST_PIXELS") == NULL || image->width * image->height > 64) {
        return;
    }
    fprintf(stdout, "Pixels:");
    for (int y = 0; y < image->height; y++) {
        uint32_t *row = (uint32_t *) ((uint8_t *) pixels + (size_t) y * pitch);
        for (int x = 0; x < image->width; x++) {
            fprintf(stdout, " %08x", (unsigned int) row[x]);
        }
    }
    fprintf(stdout, "\n");
}

// Params: image - pgm header info | file - pgm file to read from | texture - destination sdl texture | num_threads - amount of decoding threads |
// time_decode - stores decoding time in ms | steps - amount of steps in decoding
// Return: 0 for success, 1 if the pixels are missing (or out of memory), 2 if the texture couldnt be locked
// locks the texture and decodes the image straight into its memory, so there's no second copy of the pixels
static int decode_into_texture(PGMImg *image, FILE *file, SDL_Texture *texture, int num_threads, double *time_decode, int *steps) {
    void *pixels = NULL;
    int pitch = 0;

    // gives us the texture's memory (pixels) and how many bytes are in one row of it (pitch)
    if (SDL_LockTexture(texture, NULL, &pixels, &pitch) != 0) {
        return 2;
    }
    int result = decode(image, file, pixels, pitch, num_threads, time_decode, steps);
    if (result == 0) {
        print_pixels_for_tests(image, pixels, pitch); // has to be before unlocking, after that the memory isnt ours to read
    }
    SDL_UnlockTexture(texture);
    return result;
}

// Params: folder - folder containing numbered files | frame - frame number to load | first - first frame header | texture - destination texture |
// num_threads - number of decoding threads
// Return: 0 on success, 1 if that frame isnt there (the folder ended), 2 if its there but broken or isnt the same size as the first frame
// loads frame number frame from folder (like folder/00002.pgm) straight into the texture, for playing frames like a gif
static int load_frame(char *folder, int frame, PGMImg *first, SDL_Texture *texture, int num_threads) {
    char path[1024]; // the folder is at most 999 long (main.c), plus /00001.pgm
    snprintf(path, sizeof(path), "%s/%05d.pgm", folder, frame);

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return 1;
    }

    int result = 2;
    PGMImg *image = load_image(file);
    if (image != NULL && image->width == first->width && image->height == first->height) {
        double time_decode = 0.0;
        int steps = 0;
        if (decode_into_texture(image, file, texture, num_threads, &time_decode, &steps) == 0) {
            result = 0;
        }
    }

    free(image);
    fclose(file);
    return result;
}

// Params: image - pgm header info
// Return: SDL window for rendering image pixels
// makes the window at the image size, shrunk to fit in 1000 x 600 but with the same shape as the image.
// it starts hidden until the image is decoded, so a bad file never flashes a window
static SDL_Window *open_window(PGMImg *image) {
    int window_w = image->width;
    int window_h = image->height;
    if (window_w > 1000) {
        window_h = window_h * 1000 / window_w;
        window_w = 1000;
    }
    if (window_h > 600) {
        window_w = window_w * 600 / window_h;
        window_h = 600;
    }
    // small images get doubled until one side is at least 300, otherwise a 4 x 2 image would be a 4 x 2 window
    // you can barely see (SDL scales the picture up to fill it)
    while (window_w < 300 && window_h < 300) {
        window_w *= 2;
        window_h *= 2;
    }
    // a really thin image (like 16384 x 1) would get a window 1 pixel tall, so keep both sides at least 100
    // (the picture keeps its shape with black bars next to it, like when you resize the window)
    if (window_w < 100) {
        window_w = 100;
    }
    if (window_h < 100) {
        window_h = 100;
    }

    return SDL_CreateWindow(
        "pgmview",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        window_w,
        window_h,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN
    );
}

// Params: renderer - renderer that draws the texture | image - header info
// Return: SDL texture for image pixel data in memory, NULL if the image is bigger than the gpu allows
// makes the texture the image gets decoded into, and draws at the image's real size so SDL scales it
// and resizing the window keeps its shape (black bars fill the rest)
static SDL_Texture *make_texture(SDL_Renderer *renderer, PGMImg *image) {
    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        image->width,
        image->height
    );
    if (texture != NULL) {
        SDL_RenderSetLogicalSize(renderer, image->width, image->height);
    }
    return texture;
}

// Params: path - wav file to open | wav - where to store decoded sound
// Return: SDL device id for sound playback, 0 if something went wrong
// (wav stays NULL if the file is the problem, and is loaded if just the sound card is)
// -a: decodes the wav with our own decoder (wav.c) and opens the sound card for it. only used when theres a sound,
// so a computer with no sound card can still show images
static SDL_AudioDeviceID open_sound(char *path, WavSound **wav) {
    // check the file is there first, so a typo in the name doesnt look like a problem with the wav
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could Not Open Sound File %s (%s)\n", path, strerror(errno));
        return 0;
    }
    fclose(file);

    *wav = load_wav(path);
    if (*wav == NULL) {
        fprintf(stderr, "Could Not Load Sound %s (it has to be an uncompressed 8 or 16 bit wav, ffmpeg can make one: ffmpeg -i %s -ac 2 -c:a pcm_s16le sound.wav)\n", path, path);
        return 0;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "Could Not Open Sound: %s (playing without sound)\n", SDL_GetError());
        return 0;
    }

    // tell SDL what kind of sound it is
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = (*wav)->rate;
    spec.format = ((*wav)->bits == 8) ? AUDIO_U8 : AUDIO_S16LSB; // 8 bit wavs are unsigned, 16 bit ones are signed
    spec.channels = (*wav)->channels;
    spec.samples = 4096;
    spec.callback = NULL; // we give it all the samples at once with SDL_QueueAudio instead
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (audio == 0) {
        fprintf(stderr, "Could Not Open Sound: %s (playing without sound)\n", SDL_GetError());
    }
    return audio;
}

// Params: audio - open device id | wav - decoded sound to play
// Return: None
// plays the sound from the start (when the first frame goes up, and every time the frames loop)
static void start_sound(SDL_AudioDeviceID audio, WavSound *wav) {
    SDL_ClearQueuedAudio(audio);
    SDL_QueueAudio(audio, wav->samples, wav->length);
    SDL_PauseAudioDevice(audio, 0);
}

// Params: None
// Return: 1 if the window got closed or esc / q was pressed, 0 otherwise
// goes through the window events that came in since the last check, without waiting for new ones
static int window_closed(void) {
    SDL_Event event;
    int quit = 0;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            quit = 1;
        }
        // esc or q closes the window too
        if (event.type == SDL_KEYDOWN && (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_q)) {
            quit = 1;
        }
    }
    return quit;
}

// Params: renderer - renderer for video | texture - texture containing current frame
// Return: None
// draws the texture in the window (SDL scales it to fit)
static void draw(SDL_Renderer *renderer, SDL_Texture *texture) {
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

// Params: start_ticks - loops start time in ticks | frame - current number of frame | fps - target fps
// Return: 1 when user requests to close window while waiting, 0 when next frame needs rendering
// waits until the next frame is due, going by the clock so playing doesnt slowly fall behind.
// it waits a little at a time and checks the window in between, so at a low fps (like -f 1) closing it still
// works right away
static int wait_for_frame(Uint32 start_ticks, int frame, int fps) {
    Uint32 due = start_ticks + frame * 1000 / fps;
    Uint32 now = SDL_GetTicks();
    while (now < due) {
        if (window_closed() == 1) {
            return 1;
        }
        SDL_Delay(due - now < 16 ? due - now : 16);
        now = SDL_GetTicks();
    }
    return 0;
}

// Params: folder - folder containing numbered files | frame - current number of frame | start_ticks - clock to reset on loop |
// image - pgm header info | texture - destination texture | num_threads - number of threads in decoding | audio - device for playback |
// wav - decoded sound if audio is active
// Return: the number of the frame thats showing now (1 after it loops back to the first frame)
// loads the next frame of the folder. after the last one it goes back to the first like a gif,
// and starts the clock and the sound over with it
static int next_frame(char *folder, int frame, Uint32 *start_ticks, PGMImg *image, SDL_Texture *texture, int num_threads, SDL_AudioDeviceID audio, WavSound *wav) {
    static int told = 0; // so a broken frame only gets printed once, not every time it loops
    frame++;
    int loaded = load_frame(folder, frame, image, texture, num_threads);
    if (loaded == 2 && told == 0) {
        fprintf(stderr, "Frame %s/%05d.pgm is broken or isnt the same size as the first frame, so it goes back to the first frame there\n", folder, frame);
        told = 1;
    }
    if (loaded != 0) {
        frame = 1;
        load_frame(folder, frame, image, texture, num_threads);
        // only start the sound over if theres less than a second of it left (rate * channels * bits / 8 bytes).
        // with a long song and just a few frames it would restart every loop otherwise, so you'd only hear the start
        if (audio != 0 && SDL_GetQueuedAudioSize(audio) < (Uint32) (wav->rate * wav->channels * wav->bits / 8)) {
            start_sound(audio, wav);
        }
        *start_ticks = SDL_GetTicks();
    }
    return frame;
}

// Params: window - window to close | renderer - renderer to clean up | texture - texture to clean up | audio - audio device to close |
// wav - decoded sound to clean up
// Return: None
// closes the sound, the texture and the window, and shuts SDL down
static void close_all(SDL_Window *window, SDL_Renderer *renderer, SDL_Texture *texture, SDL_AudioDeviceID audio, WavSound *wav) {
    if (audio != 0) {
        SDL_CloseAudioDevice(audio);
    }
    if (wav != NULL) {
        free_wav(wav);
    }
    if (texture != NULL) {
        SDL_DestroyTexture(texture);
    }
    if (renderer != NULL) {
        SDL_DestroyRenderer(renderer);
    }
    if (window != NULL) {
        SDL_DestroyWindow(window);
    }
    SDL_Quit();
}

// Params: renderer - where pixels rendered | texture - texture holding first frame | image - first frame header |
// num_threads - num of threads decoding | folder - frame stored here | fps - target fps | audio - audio device id |
// wav - decoded sound when audio active
// Return: None
// shows the image until the window is closed. with -s it plays the folder frame by frame (with the sound),
// and when it stops it prints how long a frame took to load and draw
static void play(SDL_Renderer *renderer, SDL_Texture *texture, PGMImg *image, int num_threads, char *folder, int fps, SDL_AudioDeviceID audio, WavSound *wav) {
    int quit = 0;
    int frame = 1; // which frame of the folder is showing (with -s)
    Uint32 start_ticks = SDL_GetTicks(); // when frame 1 went up, every frame is timed from here
    double frame_total = 0.0; // with -s: ms spent loading and drawing frames, to check one fits in 16.7 ms (60 fps)
    double frame_slowest = 0.0;
    int frames_timed = 0;
    while (quit == 0) {
        quit = window_closed();

        Uint64 draw_start = SDL_GetPerformanceCounter(); // frames get timed without the waiting in between
        draw(renderer, texture);
        Uint64 draw_end = SDL_GetPerformanceCounter();

        if (folder[0] != '\0') {
            if (quit == 1 || wait_for_frame(start_ticks, frame, fps) == 1) {
                break; // closed, so dont wait for or load another frame
            }
            Uint64 load_start = SDL_GetPerformanceCounter();
            frame = next_frame(folder, frame, &start_ticks, image, texture, num_threads, audio, wav);

            // one frame = drawing it + loading the next one
            double frame_ms = (draw_end - draw_start + SDL_GetPerformanceCounter() - load_start) * 1000.0 / SDL_GetPerformanceFrequency();
            frame_total += frame_ms;
            frames_timed++;
            if (frame_ms > frame_slowest) {
                frame_slowest = frame_ms;
            }
        } else {
            SDL_Delay(16); // wait about one frame (60 fps) so this loop doesnt use a whole cpu core
        }
    }

    if (frames_timed > 0) {
        fprintf(stdout, "Frames: %d, %.3f ms each on average, slowest %.3f ms (has to be under 16.7 ms for 60 fps)\n", frames_timed, frame_total / frames_timed, frame_slowest);
    }
}

int render(PGMImg *image, FILE *file, int num_threads, char *folder, int fps, char *sound) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { // like over ssh with no screen
        fprintf(stderr, "Could Not Open Window: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window = open_window(image);
    SDL_Renderer *renderer = NULL;
    if (window != NULL) {
        renderer = SDL_CreateRenderer(
            window,
            -1,
            0 // 0 picks the gpu renderer if there is one, otherwise software (SDL_RENDERER_ACCELERATED failed with no gpu)
        );
    }
    if (renderer == NULL) {
        fprintf(stderr, "Could Not Open Window: %s\n", SDL_GetError());
        close_all(window, NULL, NULL, 0, NULL);
        return 1;
    }
    SDL_Texture *texture = make_texture(renderer, image);
    if (texture == NULL) {
        fprintf(stderr, "Could Not Create Texture: %s\n", SDL_GetError());
        close_all(window, renderer, NULL, 0, NULL);
        return 1;
    }

    double time_decode = 0.0;
    int steps = 0;
    int result = decode_into_texture(image, file, texture, num_threads, &time_decode, &steps);
    if (result == 1) {
        fprintf(stderr, "Could Not Read Pixels (file is too short or out of memory)\n");
    } else if (result == 2) {
        fprintf(stderr, "Could Not Lock Texture: %s\n", SDL_GetError());
        result = 1;
    }

    WavSound *wav = NULL;
    SDL_AudioDeviceID audio = 0;
    if (result == 0 && sound[0] != '\0') {
        audio = open_sound(sound, &wav);
        if (wav == NULL) {
            result = 1; // the file is wrong, so stop and say so
        }
        // if only the sound card wouldnt open (like a computer with no speakers), the frames still play without sound
    }

    if (result == 0) {
        fprintf(stdout, "Time: %fms\n", time_decode);
        fprintf(stdout, "Steps: %d\n", steps);
        SDL_ShowWindow(window);
        if (audio != 0) {
            start_sound(audio, wav); // at the same time as the first frame
        }
        play(renderer, texture, image, num_threads, folder, fps, audio, wav);
    }

    close_all(window, renderer, texture, audio, wav);
    return result;
}

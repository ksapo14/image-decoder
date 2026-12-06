#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <SDL.h>
#include <ctype.h>
#include "../include/renderer.h"
#include "../include/decoder.h"
#include "../include/wav.h"

// loads frame number frame from folder (like folder/00002.pgm) straight into the texture, for playing frames like a gif.
// returns 1 if that frame isnt there, is broken, or isnt the same size as the first frame
int load_frame(char *folder, int frame, PGMImg *first, SDL_Texture *texture, int num_threads) {
    char path[220];
    snprintf(path, sizeof(path), "%s/%05d.pgm", folder, frame);

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return 1;
    }

    int result = 1;
    PGMImg *image = load_image(file);
    if (image != NULL && image->width == first->width && image->height == first->height) {
        void *pixels = NULL;
        int pitch = 0;
        double time_decode = 0.0;
        int steps = 0;
        if (SDL_LockTexture(texture, NULL, &pixels, &pitch) == 0) {
            result = decode(image, file, pixels, pitch, num_threads, &time_decode, &steps);
            SDL_UnlockTexture(texture);
        }
    }

    free(image);
    fclose(file);
    return result;
}

int render(PGMImg *image, FILE *file, int num_threads, char *folder, int fps, char *sound) {
    SDL_Init(SDL_INIT_VIDEO);

    // start the window at the image size, shrunk to fit in 1000 x 600 but with the same shape as the image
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

    SDL_Window *window = SDL_CreateWindow(
        "pgmview",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        window_w,
        window_h,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN // hidden until the image is decoded, so a bad file never flashes a window
    );

    SDL_Renderer *renderer = SDL_CreateRenderer(
        window,
        -1,
        0 // 0 picks the gpu renderer if there is one, otherwise software (SDL_RENDERER_ACCELERATED failed with no gpu)
    );

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        image->width,
        image->height
    );

    // texture is NULL if the image is bigger than the gpu allows (or the window/renderer failed)
    if (texture == NULL) {
        fprintf(stderr, "Could Not Create Texture: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // draw at the image's real size and let SDL scale it, so resizing the window keeps its shape (black bars fill the rest)
    SDL_RenderSetLogicalSize(renderer, image->width, image->height);

    void *pixels = NULL;
    int pitch = 0;
    int result = 0;
    double time_decode = 0.0;
    int steps = 0;

    // interlacing
    // allocates pixels, assigns pitch
    if (SDL_LockTexture(texture, NULL, &pixels, &pitch) == 0) {
        // decode straight into the texture's memory, so there's no second copy of the pixels to make and copy over
        if (decode(image, file, pixels, pitch, num_threads, &time_decode, &steps) != 0) {
            fprintf(stderr, "Could Not Read Pixels (file is too short or out of memory)\n");
            result = 1;
        }
        SDL_UnlockTexture(texture);
    } else {
        fprintf(stderr, "Could Not Lock Texture: %s\n", SDL_GetError());
        result = 1;
    }

    // -a: decode the wav with our own decoder (wav.c) and open the sound card. only when theres a sound,
    // so a computer with no sound card can still show images
    WavSound *wav = NULL;
    SDL_AudioDeviceID audio = 0;
    if (result == 0 && sound[0] != '\0') {
        wav = load_wav(sound);
        if (wav == NULL) {
            fprintf(stderr, "Could Not Load Sound (it has to be an uncompressed 8 or 16 bit wav)\n");
            result = 1;
        } else if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "Could Not Open Sound: %s\n", SDL_GetError());
            result = 1;
        } else {
            // tell SDL what kind of sound it is
            SDL_AudioSpec spec;
            SDL_zero(spec);
            spec.freq = wav->rate;
            spec.format = (wav->bits == 8) ? AUDIO_U8 : AUDIO_S16LSB; // 8 bit wavs are unsigned, 16 bit ones are signed
            spec.channels = wav->channels;
            spec.samples = 4096;
            spec.callback = NULL; // we give it all the samples at once with SDL_QueueAudio instead
            audio = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
            if (audio == 0) {
                fprintf(stderr, "Could Not Open Sound: %s\n", SDL_GetError());
                result = 1;
            }
        }
    }

    if (result == 0) {
        fprintf(stdout, "Time: %fms\n", time_decode);
        fprintf(stdout, "Steps: %d\n", steps);
        SDL_ShowWindow(window);
        if (audio != 0) { // start the sound at the same time as the first frame
            SDL_QueueAudio(audio, wav->samples, wav->length);
            SDL_PauseAudioDevice(audio, 0);
        }
    }

    SDL_Event event;
    int quit = result; // skip the loop if decoding failed
    int frame = 1; // which frame of the folder is showing (with -s)
    Uint32 start_ticks = SDL_GetTicks(); // when frame 1 went up, every frame is timed from here
    double frame_total = 0.0; // with -s: ms spent loading and drawing frames, to check one fits in 16.7 ms (60 fps)
    double frame_slowest = 0.0;
    int frames_timed = 0;
    while (quit == 0) {
        while (SDL_PollEvent(&event)){
            if (event.type == SDL_QUIT) {
                quit = 1;
            }
            // esc or q closes the window too
            if (event.type == SDL_KEYDOWN && (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_q)) {
                quit = 1;
            }
        }

        Uint64 draw_start = SDL_GetPerformanceCounter(); // frames get timed without the waiting in between
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
        Uint64 draw_end = SDL_GetPerformanceCounter();

        if (folder[0] != '\0') {
            // playing a folder: wait until the next frame is due (by the clock, so it doesnt slowly fall behind),
            // load it, and after the last one go back to the first like a gif
            Uint32 due = start_ticks + frame * 1000 / fps;
            Uint32 now = SDL_GetTicks();
            if (now < due) {
                SDL_Delay(due - now);
            }
            Uint64 load_start = SDL_GetPerformanceCounter();
            frame++;
            if (load_frame(folder, frame, image, texture, num_threads) != 0) {
                frame = 1;
                start_ticks = SDL_GetTicks();
                load_frame(folder, frame, image, texture, num_threads);
                if (audio != 0) { // and start the sound over with it
                    SDL_ClearQueuedAudio(audio);
                    SDL_QueueAudio(audio, wav->samples, wav->length);
                }
            }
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

    if (audio != 0) {
        SDL_CloseAudioDevice(audio);
    }
    if (wav != NULL) {
        free_wav(wav);
    }
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return result;
}

int main(int argc, char **argv) {
    int num_threads = 4; // default if -t isnt given
    char imageurl[200] = ""; // empty means use the default image
    char folder[180] = ""; // -s: a folder of frames 00001.pgm, 00002.pgm, ... to play like a gif (180 so /00001.pgm still fits in imageurl)
    int fps = 30; // -f: frames per second for -s
    char sound[200] = ""; // -a: a wav file to play with the frames (for videos)
    int bench = 0; // -b: time 1 to 16 threads instead of opening a window
    for (int i = 1; i < argc; i++) {
        // strcmp gives 0 when they match, and i + 1 < argc makes sure the tag has a value after it
        if (strcmp(argv[i],"-u") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < 200) {
                strcpy(imageurl, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -u\n");
                exit(1);
            }
            i++; // skip the value we just used
        } else if (strcmp(argv[i],"-t") == 0 && i + 1 < argc) {
            num_threads = atoi(argv[i+1]);
            if (num_threads < 1 || num_threads > 64) { // cap it so a typo like -t 10000 doesnt make 10000 threads
                fprintf(stderr, "Invalid Argument For Tag -t\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-s") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < 180) { // leaves room for /00001.pgm on the end
                strcpy(folder, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -s\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-f") == 0 && i + 1 < argc) {
            fps = atoi(argv[i+1]);
            if (fps < 1 || fps > 60) {
                fprintf(stderr, "Invalid Argument For Tag -f\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-a") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < 200) {
                strcpy(sound, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -a\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-b") == 0) {
            bench = 1;
        } else if (strcmp(argv[i],"-h") == 0) {
            fprintf(stdout, "usage: ./pgmview [-u image.pgm] [-t threads] [-s folder] [-f fps] [-a sound.wav] [-b]\n");
            fprintf(stdout, "  -u  the image to show (default ./assets/1080pmountains.pgm)\n");
            fprintf(stdout, "  -t  threads that decode the pixels, 1 to 64 (default 4)\n");
            fprintf(stdout, "  -s  a folder of frames 00001.pgm, 00002.pgm, ... to play like a gif\n");
            fprintf(stdout, "  -f  frames per second for -s, 1 to 60 (default 30)\n");
            fprintf(stdout, "  -a  a wav file to play with the frames (for videos)\n");
            fprintf(stdout, "  -b  times the decode with 1 to 16 threads, no window\n");
            fprintf(stdout, "  -h  shows this\n");
            fprintf(stdout, "esc or q closes the window\n");
            exit(0);
        } else {
            fprintf(stderr, "Invalid Argument %s\n", argv[i]); // unknown tag, or a tag with no value after it
            exit(1);
        }
    }

    // with -s the first frame is the image we open, the rest get loaded while it plays
    if (folder[0] != '\0') {
        snprintf(imageurl, sizeof(imageurl), "%s/%05d.pgm", folder, 1);
    }

    // open file with read byte
    FILE *file = fopen(imageurl[0] != '\0' ? imageurl : "./assets/1080pmountains.pgm", "rb");
    if (file == NULL) {
        fprintf(stderr, "Could Not Open Image\n");
        return 1;
    }

    PGMImg *image = load_image(file);
    if (image == NULL) {
        fprintf(stderr, "Invalid PGM Image\n");
        fclose(file);
        return 1;
    }
    fprintf(stdout, "Size: %d x %d, max gray %d\n", image->width, image->height, image->maximum_g);

    int result = 0;
    if (bench == 1) {
        result = benchmark(image, file);
        if (result != 0) {
            fprintf(stderr, "Could Not Read Pixels (file is too short or out of memory)\n");
        }
    } else {
        result = render(image, file, num_threads, folder, fps, sound); // decodes into the window's texture and shows it, 1 if something failed
    }

    free(image);
    fclose(file);

    return result;
}
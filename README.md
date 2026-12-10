# image-decoder

Reads grayscale PGM images (binary P5 or plain text P2, 8 or 16 bit) with our own decoder, converts the pixels to color on multiple threads straight into the window's texture, and shows the image in an SDL2 window.

## Building

You need gcc, make and SDL2, plus ffmpeg for making your own frames and sound (`make_frames.sh`) or pgms (`make_pgm.sh`).

- Linux: `sudo apt install libsdl2-dev ffmpeg`
- Mac: `brew install sdl2 ffmpeg` (sdl2 installs sdl2-compat, which works the same)
- Windows: install [MSYS2](https://www.msys2.org/), open the "MSYS2 UCRT64" terminal and run `pacman -S make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-ffmpeg`. Then do everything below in that terminal, it knows where SDL2.dll is. The C drive is `/c` there, like `cd /c/Users/you/image-decoder`

Then run `make` in this folder. It builds `./pgmview` (`pgmview.exe` on Windows, but `./pgmview` still runs it). `make clean` deletes the build files.

`./test.sh` runs a few quick tests with good and broken files (takes a few seconds).

## Running

Run it from this folder, since the default image is `./assets/1080pmountains.pgm`.

```
./pgmview                                    # default image, 4 threads
./pgmview assets/480pwaterfall.pgm           # pick the image (or -u assets/480pwaterfall.pgm)
./pgmview -u assets/480pwaterfall.pgm -t 8   # 8 threads (1 to 64)
./pgmview -u assets/8kscene.pgm -b           # times 1, 2, 4, 8 and 16 threads and loading the file, no window
./pgmview assets/1080pmountains.pgm -t 6 -v  # each thread's part of the image gets its own color
./pgmview -h                                 # all the options
```

It prints:
- Size: the width and height, and the max gray value from the header
- Time: how long the threads took to convert the pixels (not counting reading the file or setting up the memory)
- Steps: the most pixels any one thread had to convert

With `-v` every thread colors the pixels it converted (red, green, blue, yellow, cyan, pink, then around again), so you can see how the image got split up between them. It works with `-s` too.

Then it opens the window. It starts at the image size (shrunk to fit in 1000 x 600, and small or really thin images are made bigger so you can see them) and keeps the picture's shape when you resize it. Close the window or press Esc or q to quit.

Bad arguments, files that aren't PGMs, files missing pixels, and images too big for memory print an error and exit with 1. The header can be all on one line (`P5 640 480 255`) or split over a few lines, and comment lines (starting with #) in it are skipped. 16 bit PGMs (max gray over 255) get shown as 8 bit gray, since that's what the screen shows anyway.

## Showing a png, jpg or any other picture

pgmview only reads PGMs. If you give it something else (a png, jpg, gif, a color ppm, an iphone photo, a video, ...) it says what the file is and what to do with it. `make_pgm.sh` makes a gray pgm from any picture with ffmpeg:

```
./make_pgm.sh photo.jpg    # makes assets/photo.pgm
./pgmview assets/photo.pgm
```

## Playing frames like a gif

`-s` plays a folder of numbered frames (`00001.pgm`, `00002.pgm`, ...) in order and goes back to the first after the last one, like a gif. `-f` sets the frames per second (1 to 60, default 30). Every frame has to be the same size as the first (if one isn't, or is broken, it says which one and goes back to the first frame there). When you close it, it prints how many frames it showed and the average and slowest time to load and draw one, which has to stay under 16.7 ms for 60 fps.

```
./pgmview -s frames            # 30 fps
./pgmview -s frames -f 12 -t 4 # 12 fps, 4 threads per frame
```

To make frames from a gif or a video (needs ffmpeg):

```
mkdir frames
ffmpeg -i input.gif -vf format=gray frames/%05d.pgm
```

## Playing a video with sound

A video is just frames plus a sound. `-a` plays a wav file with the frames, starting together and going back to the start together when the frames loop. The wav is read by our own decoder (`wav.c`, like the pgm one), so it has to be uncompressed 8 or 16 bit, which is what `make_frames.sh` makes. Make the frames at the same fps you play them at, so they stay in step with the sound:

```
./make_frames.sh video.mp4 30
./pgmview -s frames -f 30 -a frames/sound.wav
```

`make_frames.sh` runs ffmpeg for you: it makes the gray frames (480 wide, so a long video doesnt fill up the disk) and `frames/sound.wav`, then prints the command to play them. To try it, `assets/nature.mp4` is a short video with sound and `assets/fractal.gif` is a short gif.

`./pgmview -c` deletes the frames and `sound.wav` from the frames folder when you're done with them (anything else in there stays).

## Results

Average time to decode one image with `-b` (20 runs each, best of 5) on a Mac with 18 cores, using SDL2 threads:

| image | 1 thread | 2 threads | 4 threads | 8 threads | 16 threads |
|---|---|---|---|---|---|
| 642 x 350 | 0.076 ms | 0.052 ms | 0.058 ms | 0.083 ms | 0.121 ms |
| 728 x 410 | 0.080 ms | 0.055 ms | 0.059 ms | 0.081 ms | 0.132 ms |
| 1280 x 720 | 0.180 ms | 0.108 ms | 0.081 ms | 0.104 ms | 0.136 ms |
| 1920 x 1080 | 0.361 ms | 0.198 ms | 0.125 ms | 0.139 ms | 0.154 ms |
| 7680 x 4320 | 5.319 ms | 2.763 ms | 1.441 ms | 1.095 ms | 0.784 ms |

The 8K image gets about 6.8 times faster with 16 threads. The small ones are fastest around 2 to 4 threads and get slower after that, because starting a thread takes about as long as converting a small image.

Loading (reading all the pixels from the file with one fread) is quick next to that: about 0.04 ms for 1080p and 1.1 ms for 8K, once the file is in the computer's disk cache.

## Assets

| file | size |
|---|---|
| 480pstrawberry.pgm | 642 x 350 |
| 480pwaterfall.pgm | 728 x 410 |
| 720pnaturebg.pgm | 1280 x 720 |
| 1080pmountains.pgm | 1920 x 1080 |
| 8kscene.pgm | 7680 x 4320 |
| fractal.gif | 400 x 225, a 3 second gif for `make_frames.sh` |
| nature.mp4 | 1280 x 720, a 2 second video with sound for `make_frames.sh` |

## Files

- `src/main.c`: `read_arguments` reads the options, `clear_frames` is `-c`, `main` loads the image and picks what to do
- `src/decoder.c`: `load_image` reads the header, `read_pixels` reads the pixels (P5 or P2, 8 or 16 bit), `convert_on_threads` splits them across threads, `benchmark` is `-b`
- `src/decoder_utils.c`: `read_number_from`, `read_word` and `skip_comments` for reading the header, `elapsed_ms` for timing
- `src/renderer.c`: `render` sets up the window and texture and decodes into it, `play` is the window loop (drawing, frames, sound)
- `src/wav.c`: `load_wav` reads an uncompressed wav file (the "fmt " and "data" chunks) for `-a`

## Main Credits (not comprehensive at all)

- [SDL2](https://www.libsdl.org/) for the window, the threads and the sound (zlib license)
- [ffmpeg](https://ffmpeg.org/) makes the frames and the wav in `make_frames.sh` and the pgm in `make_pgm.sh` (you install it yourself, its not in this repo)
- PGM format: the [Netpbm PGM spec](https://netpbm.sourceforge.net/doc/pgm.html), which `load_image` reads
- WAV format: [Wave File Specifications](https://www.mmsp.ece.mcgill.ca/Documents/AudioFormats/WAVE/WAVE.html), which `load_wav` reads

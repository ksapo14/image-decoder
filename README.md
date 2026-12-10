# image-decoder

Reads grayscale PGM images (binary P5 or plain text P2, 8 or 16 bit) with our own decoder, converts the pixels to color on multiple threads straight into the window's texture, and shows the image in an SDL2 window.

New to the terminal? [USER_GUIDE.pdf](USER_GUIDE.pdf) goes through everything step by step with pictures, from installing the tools to playing a video.

(Most of this is adapted from the user guide.)

## Building

pgmview runs on Mac, Linux and Windows 10 or 11 (on Windows, the terminal comes with MSYS2). It needs gcc and make (to build it), SDL2 (for the window and sound), git (to download it) and ffmpeg (only to convert your own photos, gifs and videos).

- Mac: `brew install sdl2 ffmpeg` with [Homebrew](https://brew.sh), which also installs gcc, make and git (sdl2 installs sdl2-compat, which works the same)
- Linux (anything with `apt`): `sudo apt install build-essential libsdl2-dev ffmpeg git`
- Windows: install [MSYS2](https://www.msys2.org) with the default settings, open the **MSYS2 UCRT64** terminal (the other MSYS2 terminals don't have the right tools) and run `pacman -S make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-ffmpeg`. Always use MSYS2 UCRT64 for pgmview. Already use WSL? You can do the Linux steps inside it instead.

Then in this folder:

```
make
./test.sh
```

If `make` shows no `error` and the tests end with `0 failed`, it worked. The tests run pgmview with variations of good and broken files, and finish in a few seconds. If something seems off later, `make clean` then `make` rebuilds everything. (On Windows the program is `pgmview.exe`, but `./pgmview` still runs it.)

## Running

From this folder:

```
./pgmview                                    # the default picture
./pgmview assets/480pwaterfall.pgm           # pick a picture (-u before the name does the same thing)
./pgmview assets/1080pmountains.pgm -t 6 -v  # 6 threads, colored
./pgmview assets/8kscene.pgm -b              # speed test
./pgmview -h                                 # all options
```

pgmview prints three lines:

- **Size**: the width and height in pixels, and the max gray (the number the file uses for white, almost always 255).
- **Time**: how long the threads took to turn the gray pixels into screen colors, in milliseconds. It changes a little each time.
- **Steps**: the most pixels any one thread did. More threads means fewer each.

Press **Esc** or **q** to close it. The window starts at the picture's size (up to 1000 by 600, and small or thin pictures open bigger). When you resize it, the picture keeps its shape and black bars fill the rest.

Each thread converts its own strip of the pixels, all at the same time. pgmview uses 4 unless you pick 1 to 64 with `-t`. More threads than your computer has cores won't make it any faster. Add `-v` and each thread colors its pixels: red, green, blue, yellow, cyan and pink, then around again.

`-b` (benchmark) is a speed test. It converts the same picture 20 times with 1, 2, 4, 8 and 16 threads and prints the average for each, without a window.

Options can go in any order. `-t` and `-f` take whole numbers only. Give one picture or `-s` with a folder, not both, and use `-f` only with `-s`. Bad options and broken files print what went wrong and exit with 1.

## Your own pictures

pgmview only opens PGMs, so turn a photo (JPG, PNG and more) into one first with `make_pgm.sh`:

```
./make_pgm.sh my_photo.jpg
./pgmview assets/my_photo.pgm
```

The PGM goes in `assets`, and the script prints the command to show it. If you give pgmview the photo by mistake, it tells you what to run. pgmview also opens PGMs from programs like GIMP, both binary (`P5`) and plain text (`P2`), up to 16 bits of gray (max gray 65535) and 16384 pixels wide and tall.

## Playing frames like a gif

pgmview plays a folder of frames (the pictures a gif or video is made of), named with five digits starting at `00001.pgm`. `-s` picks the folder and `-f` the speed in frames per second (fps), 1 to 60 (30 if you leave it out):

```
mkdir gif_frames
ffmpeg -loglevel error -i assets/fractal.gif -vf format=gray gif_frames/%05d.pgm
./pgmview -s gif_frames -f 15
```

When you close it, the **Frames** line says how many frames it showed, the average time per frame and the slowest. 60 fps needs under 16.7 ms per frame.

## Playing a video with sound

`make_frames.sh` turns a video into gray frames and a sound file in one step:

```
./make_frames.sh assets/nature.mp4 30
./pgmview -s frames -f 30 -a frames/sound.wav
```

It always uses a folder called `frames` and deletes the old frames in it first, so rename that folder to keep them. It checks the video name and fps before deleting anything, so typos shouldn't lose them. The frames are 480 pixels wide (so a long video doesn't fill your disk), the sound goes in `frames/sound.wav`, and it prints the command to play them.

- Use the same fps for `make_frames.sh` and `-f`, or the sound won't match.
- The sound has to be an uncompressed 8 or 16-bit WAV (read by our own decoder, `wav.c`), which `make_frames.sh` always makes. For anything else (like an MP3), pgmview prints the ffmpeg command that converts it.
- `./pgmview -c` deletes the frames and `sound.wav` when you're done. Anything else in `frames` stays.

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

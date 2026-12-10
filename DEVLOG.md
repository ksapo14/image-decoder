# Design notes and devlog

all the stuff we tried and stuck to the wall. numbers are from a Mac with 18 cores unless it says otherwise. making this pretty late so doesn't contain everything but will try to keep it up to date from now.

## How it works

```
main (main.c) - reads the arguments
  load_image - reads the header: P5 or P2, width, height, max gray
  render - makes a hidden window and an ARGB8888 texture
    decode - reads the pixels (one fread for a normal P5), then splits them across SDL threads.
                      - each thread turns its gray bytes into colors right in the texture
    load_wav (wav.c) - with -a, reads the wav so SDL can play it
    show the window - then loop: events, draw, and with -s load the next frame when it's due
```

A gray pixel is 1 byte in the file and 4 bytes on screen (alpha, red, green, blue with red = green = blue). That conversion is the part that grows with the image, so threads make it faster.

## Waiting for the threads (do we need semaphores?)

tried detached threads w/ counter & a semaphore instead of just joining each thread:

| 642 x 350, ms | join | counter | semaphore
|---|---|---|---|
| 4 threads | 0.042 | 0.038 | 0.037
| 16 threads | 0.100 | 0.089 | 0.095

Join, counter and semaphore are all about the same, because they all just wait for the same work, and we need every thread done before we can draw anyway. So we kept joining. Two more reasons:

- `sem_init` (the semaphore most tutorials I found use) isn't implemented on macOS which means we cant use it...
- There's also the idea of making a thread pool. A thread pool (make the threads once, wake them up with semaphores) would probably make it so it is faster, but only for small images. But we decode one image per run, so the threads get made once either way. A pool would only move that time out of the timer, not make anything faster. It would be worth it for long videos.

## Threads: pthreads, then SDL threads

we initially used pthreads. In the proposal we did specifically say SDL2 threads, so we switched (`SDL_CreateThread` / `SDL_WaitThread`). This is more of just a faithful accuracy change if anything I think doing the pthread impl feels better than SDL2 but what can you do. In terms of the specs, big images time the same. Small ones are about 10 to 30 microsec (dont want to type out mu) slower because SDL threads take a little longer to start. If a thread can't start, its pixels get done on the main thread.

## Decoding straight into the texture

At first decode made its own color buffer and then we copied it into the texture row by row. For 8K that was a 132 MB buffer plus a copy. Now the texture gets locked and the threads write straight into it (rows are `pitch` bytes apart, which can be wider than the image). 8K from file to texture went from 16.5 ms to 10.0 ms with 16 threads, and uses 132 MB less memory.

We expected to save more (about 13 ms). It turned out SDL hands out fresh memory every time you lock the texture, so the first write to it is still slow (next section).

## Why 16 threads was slower than 4 (page faults)

This one had me confused. With `-O2`, 8K took 8.7 ms with 16 threads but 4.6 ms with 4. It turns out the first write to each page of new memory makes the OS set that page up, and with 16 threads they all wait on each other for that. Touching the memory once before the timer starts (a `memset` row by row) fixed it: 8K with 16 threads went to 1.3 ms. So Time is just the conversion, not setting up memory, so in this sense there is a bit of a nuance as to what time is measuring.

## The conversion loop

Each thread gets a range of pixels, not whole rows, so its range can start and end in the middle of a row. Our first version kept a column counter and checked for the end of the row on every pixel. That was up to 2 times slower, because the compiler can't speed up a loop like that (this is a bit of a rabbit hole but it turns out the way compiler optimizations work for these things is they try to process 16 or 32 pixels at once using SIMD instructions; it likes flat predictable loops but if you add control flow or make the pointers jump the compiler can no longer do that safely. We seek to minimize the number of scalar instructions per pixel).

Dark images (max gray below 255) get stretched with `* 255 / max`, but we skip that divide when the max is 255 (which is almost always), so normal images are fine.

## Reading the header

- `read_until` looped forever at the end of a broken file, now it gives up
- `skip_comments` skips `#` lines and spaces anywhere in the header
- `read_word` reads the width and height, so the header can be on one line (`P5 640 480 255`) or a few
- the max gray used `read_until(file, '\n')` to keep Windows line endings (`\r\n`) working, but then a single space after the max instead of a new line didnt work (the spec allows it, and the README even says the header can be on one line). now all three numbers go through `read_number_from` (`read_word` + `strtol`, so `640abc` gets rejected too) and after the max gray we skip exactly one space or new line, or `\r\n`. `read_until` isnt used anymore so it's gone

## P2 and 16 bit pgms

we only did binary 8 bit pgms at first, but a lot of the sample pgms online are P2 (the pixels written out as text numbers) and ImageMagick makes 16 bit ones (max gray 65535, two bytes per pixel, bigger byte first) out of 16 bit pngs. they're still pgms so now we read them too: `read_pixels` turns either kind into one byte per pixel before the threads start, so the thread part didn't change. 16 bit gets scaled down to 0 to 255 there, so the threads only stretch when the max is under 255 now. P2 is a lot slower to read (`fscanf` for every number), but those files are usually small.

## Window and drawing

`SDL_RenderSetLogicalSize` keeps the picture's shape when you resize the window, and the window starts at the image's shape.

## Frames and timing

`-s` plays numbered frames like a gif. first version waited `1000 / fps` ms after each frame, but loading and drawing take time too, so it ran about 4% slow (28.9 fps when we asked for 30). Now each frame waits until it's due by the clock, which gives 29.99. That matters once there's sound, because the sound plays at exactly the right speed and even if its off by a little bit it is noticeable.

When it stops we print the average and slowest frame time. A 480 x 360 video at 60 fps came out at 0.72 ms per frame on average (1.28 ms slowest), way under the 16.7 ms a 60 fps frame gets.

## Sound

started w/ `SDL_LoadWAV`, but since the whole point of the project is decoding stuff ourselves we wrote our own (`wav.c`). a wav is "RIFF", the size, "WAVE", then a bunch of chunks that each have a 4 letter name and a size. we only need "fmt " (rate, channels, bits) and "data" (the samples), everything else gets skipped (ffmpeg likes to add a "LIST" chunk). checked it against `SDL_LoadWAV` on a bunch of wavs and the bytes came out the same. it only does plain 8 and 16 bit, which is what `make_frames.sh` makes anyway.

sound and frames start together and restart together when the frames loop, but they're on separate clocks. fine for clips, but on a long video they could slowly drift apart. the fix would be picking the frame from how much sound has played.

## Testing

- `test.sh` - quick tests with good and broken files. good images keep their window open so it closes them with `kill` (SDL turns that into a normal quit) and checks what they printed.
- at first the good-file tests only checked that a picture showed up. to see if the tests were any good we put small bugs in on purpose (16 bit bytes read backwards, the blue channel dropped, -v doing nothing, leftover pixels never converted...) and all the tests still passed. so now `PGMVIEW_TEST_PIXELS=1` makes pgmview print every pixel of a tiny image, and the tests check those colors against ones worked out by hand from the file's bytes. all 11 of those bugs get caught now.
- windows: i didnt have a windows computer, so built the .exe on the mac with mingw (from brew) and the windows SDL2 from libsdl.org, then ran it with Wine. all tests passed. found a bug: on windows sdl2-config adds `-mwindows`, which makes a program with no console, so metrics wouldnt show up in cmd or powershell. the Makefile adds `-mconsole` there now.
- ran it under leaks, valgrind, AddressSanitizer and ThreadSanitizer on the Mac and a Linux VM, and threw thousands of broken pgm and wav files at the decoders. nothing crashed or leaked.
- other bugs we found on the way: the arguments were backwards (`strcmp` gives 0 when they match, easy to forget), `-t` wasnt being used properly, the Makefile didnt rebuild after changing a header, and Linux `.o` files were in git so it wouldnt build on a Mac.

## Ideas we didn't do

- thread pool: only really helps with lots of frames (see the semaphore part)
- color (P6) and compressed stuff like PNG: a PNG needs a whole decompressor (DEFLATE) before you even get to the pixels. instead pgmview looks at the first bytes of a file it cant read and says what it is (png, jpg, video, sound...) and `make_pgm.sh` turns any picture into a pgm with ffmpeg
- following the sound's clock for frames, for long videos

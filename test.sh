#!/bin/bash
# tests pgmview with a few good and broken files
# usage: make && ./test.sh

# run from the folder test.sh is in, so ./pgmview and assets/ are found even if you start it from somewhere else
cd "$(dirname "$0")" || exit 1

# every test would just fail if pgmview isnt built yet, so say that instead
if [ ! -x ./pgmview ] && [ ! -x ./pgmview.exe ]; then
    echo "pgmview isnt built yet, run make first"
    exit 1
fi

export SDL_VIDEODRIVER=dummy # so no windows pop up while testing
export SDL_AUDIODRIVER=dummy # and no sound plays
passed=0
failed=0

pass() {
    echo "pass  $1"
    passed=$((passed + 1))
}

fail() {
    echo "FAIL  $1"
    failed=$((failed + 1))
}

# run arguments...
# starts pgmview and gives it about a second. an error stops it right away, but a good image keeps
# its window open, so then we kill it (SDL turns the kill into a normal quit). got is the exit code
run() {
    ./pgmview "$@" > test_files/out.txt 2>&1 &
    pid=$!
    for i in 1 2 3 4 5 6 7 8 9 10; do
        kill -0 $pid 2> /dev/null || break # it already stopped by itself
        sleep 0.1
    done
    kill $pid 2> /dev/null
    wait $pid
    got=$?
}

# shows "what we test" "text it should print" arguments...
# a good image should open and print the text
shows() {
    what=$1
    want=$2
    shift 2
    run "$@"
    if [ $got -eq 0 ] && grep -q "$want" test_files/out.txt; then
        pass "$what"
    else
        fail "$what (exit $got, wanted it to print $want)"
    fi
}

# rejects "what we test" arguments...
# a broken file or bad argument should print an error and exit with 1
rejects() {
    what=$1
    shift
    run "$@"
    if [ $got -eq 1 ]; then
        pass "$what"
    else
        fail "$what (exit $got, wanted 1)"
    fi
}

# pixels "what we test" "the colors it should print" arguments...
# a good tiny image should come out as exactly these colors (PGMVIEW_TEST_PIXELS makes pgmview print every pixel
# as ffRRGGBB), so these catch a wrong picture and not just a crash
pixels() {
    what=$1
    want=$2
    shift 2
    PGMVIEW_TEST_PIXELS=1 run "$@"
    if [ $got -eq 0 ] && grep -qx "Pixels: $want" test_files/out.txt; then
        pass "$what"
    else
        fail "$what (exit $got, wanted Pixels: $want, got $(grep Pixels test_files/out.txt))"
    fi
}

# explains "what we test" "text it should print" arguments...
# a mistake should exit with 1 and say what went wrong
explains() {
    what=$1
    want=$2
    shift 2
    run "$@"
    if [ $got -eq 1 ] && grep -q -- "$want" test_files/out.txt; then
        pass "$what"
    else
        fail "$what (exit $got, wanted 1 and for it to print $want)"
    fi
}

# test files (printf writes the pixel bytes in octal)
rm -rf test_files
mkdir -p test_files/frames test_files/empty test_files/mixed
printf 'P5\n# made by gimp\n4 2\n255\n\000\100\200\377\377\200\100\000' > test_files/comment.pgm
printf 'P5 4 2 255\n\000\100\200\377\377\200\100\000' > test_files/oneline.pgm
printf 'P5\n2 2\n15\n\000\005\012\017' > test_files/dark.pgm
printf 'P2\n# the pixels written out as numbers\n4 2\n255\n0 64 128 255\n255 128 64 0\n' > test_files/plain.pgm
printf 'P5\n2 2\n65535\n\000\000\100\000\200\000\377\377' > test_files/deep.pgm
printf 'P5\n5 1\n255\n\000\100\200\300\377' > test_files/odd.pgm # 5 pixels dont split evenly between 3 threads
printf 'P5\n4 4\n255\n\000\000\000' > test_files/short.pgm
printf 'this is not a picture\n' > test_files/notes.txt
printf '\211PNG\r\n\032\n' > test_files/photo.png # how every png starts
cp test_files/photo.png "test_files/my photo (1).png" # a name the shell needs quotes for
cp test_files/photo.png 'test_files/cost$5.png' # and one it needs single quotes for
printf '\000\000\000\030ftypisom' > test_files/clip.mp4 # and a mp4
printf 'P5\n2 1\n255\n\000\377' > test_files/frames/00001.pgm
printf 'P5\n2 1\n255\n\377\000' > test_files/frames/00002.pgm
cp test_files/frames/00001.pgm test_files/mixed/00001.pgm
printf 'P5\n4 1\n255\n\000\377\000\377' > test_files/mixed/00002.pgm # a different size than the first frame
# a tiny wav: 8 bit, 1 channel, 8000 samples a second, 8 samples
printf 'RIFF\054\000\000\000WAVEfmt \020\000\000\000\001\000\001\000\100\037\000\000\100\037\000\000\001\000\010\000data\010\000\000\000\200\200\200\200\200\200\200\200' > test_files/beep.wav
# the same but 24 bit, which our wav decoder doesnt do
printf 'RIFF\047\000\000\000WAVEfmt \020\000\000\000\001\000\001\000\100\037\000\000\300\135\000\000\003\000\030\000data\003\000\000\000\000\000\000' > test_files/deep.wav

# good files
shows "a normal pgm shows with its size" "Size: 728 x 410" -u assets/480pwaterfall.pgm
shows "the image works without -u too" "Size: 728 x 410" assets/480pwaterfall.pgm
shows "-t 8 splits it into 8 parts" "Steps: 37310" -u assets/480pwaterfall.pgm -t 8
# the colors these should come out as are worked out by hand from the bytes in the files above
pixels "a header with a # comment has the right pixels" "ff000000 ff404040 ff808080 ffffffff ffffffff ff808080 ff404040 ff000000" -u test_files/comment.pgm
pixels "a header all on one line has the right pixels" "ff000000 ff404040 ff808080 ffffffff ffffffff ff808080 ff404040 ff000000" -u test_files/oneline.pgm
pixels "a dark pgm (max 15) gets stretched to 0 to 255" "ff000000 ff555555 ffaaaaaa ffffffff" -u test_files/dark.pgm
pixels "a plain text (P2) pgm has the right pixels" "ff000000 ff404040 ff808080 ffffffff ffffffff ff808080 ff404040 ff000000" -u test_files/plain.pgm
pixels "a 16 bit pgm uses the bigger byte first" "ff000000 ff3f3f3f ff7f7f7f ffffffff" -u test_files/deep.pgm
pixels "pixels that dont split evenly between threads all get done" "ff000000 ff404040 ff808080 ffc0c0c0 ffffffff" -u test_files/odd.pgm -t 3
pixels "-v colors thread 1 red and thread 2 green" "ff000000 ff401818 ff803030 ffff6060 ff60ff60 ff308030 ff184018 ff000000" -u test_files/comment.pgm -t 2 -v
shows "-s plays a folder of frames and times them" "Frames:" -s test_files/frames -f 30
shows "-a plays a wav with the frames" "Time:" -s test_files/frames -a test_files/beep.wav
shows "a frame thats a different size gets named" "00002.pgm is broken" -s test_files/mixed
SDL_AUDIODRIVER=none shows "with no sound card the frames still play" "playing without sound" -s test_files/frames -a test_files/beep.wav
shows "-h prints the help" "usage" -h
shows "--help prints the help too" "usage" --help
shows "-b times 1 to 16 threads and loading" "Load:" -b -u assets/480pwaterfall.pgm

# broken files and bad arguments
rejects "a text file is rejected" -u test_files/notes.txt
explains "a png says to use make_pgm.sh" "make_pgm.sh" test_files/photo.png
explains "a name with spaces gets quotes in the command it prints" 'make_pgm.sh "test_files/my photo (1).png"' "test_files/my photo (1).png"
explains "a name with a $ gets single quotes" "make_pgm.sh 'test_files/cost\$5.png'" 'test_files/cost$5.png'
explains "a video says to use make_frames.sh" "make_frames.sh" test_files/clip.mp4
rejects "missing pixels are rejected" -u test_files/short.pgm
explains "a missing file says which one" "test_files/nothere.pgm" -u test_files/nothere.pgm
explains "a folder says to use -s" "its a folder" test_files/frames
rejects "-t 0 is rejected" -u assets/480pwaterfall.pgm -t 0
rejects "-t 65 is rejected (64 is the most)" -u assets/480pwaterfall.pgm -t 65
rejects "-t 2.5 is rejected (whole numbers only)" -u assets/480pwaterfall.pgm -t 2.5
rejects "an unknown argument is rejected" -x
explains "an image and -s together is an error" "not both" assets/480pwaterfall.pgm -s test_files/frames
explains "-f without -s is an error" "only does something with -s" assets/480pwaterfall.pgm -f 10
rejects "-f 61 is rejected (60 is the most)" -s test_files/frames -f 61
explains "-s with no frames says how to name them" "00001.pgm, 00002.pgm" -s test_files/empty
explains "a missing sound says which one" "Could Not Open Sound File test_files/nothere.wav" -s test_files/frames -a test_files/nothere.wav
explains "a sound that isnt a wav says how to make one" "pcm_s16le" -s test_files/frames -a test_files/notes.txt
rejects "a 24 bit wav is rejected" -s test_files/frames -a test_files/deep.wav

# -c works on the frames folder where you run it, so these run it in test_files to not touch your real frames
mkdir -p test_files/clear/frames
cp test_files/frames/00001.pgm test_files/frames/00002.pgm test_files/clear/frames
cp test_files/beep.wav test_files/clear/frames/sound.wav
printf 'keep me\n' > test_files/clear/frames/notes.txt
if (cd test_files/clear && ../../pgmview -c > ../out.txt 2>&1) && [ "$(ls test_files/clear/frames)" = "notes.txt" ]; then
    pass "-c deletes the frames and sound.wav but nothing else"
else
    fail "-c deletes the frames and sound.wav but nothing else (left: $(ls test_files/clear/frames | tr '\n' ' '))"
fi
if (cd test_files/empty && ../../pgmview -c > ../out.txt 2>&1) && grep -q "Nothing To Clear" test_files/out.txt; then
    pass "-c with no frames folder says theres nothing to clear"
else
    fail "-c with no frames folder says theres nothing to clear"
fi

rm -rf test_files
echo "$passed passed, $failed failed"
exit $failed

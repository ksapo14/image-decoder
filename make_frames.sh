#!/bin/bash
# turns a video (or a gif) into gray frames and a wav file with ffmpeg, so pgmview can play it
# usage: ./make_frames.sh video.mp4 [fps]   (puts everything in the frames folder)

if [ $# -lt 1 ]; then
    echo "usage: ./make_frames.sh video.mp4 [fps]"
    exit 1
fi
video=$1
fps=${2:-30}

mkdir -p frames
rm -f frames/*.pgm frames/sound.wav

# frames: gray, 480 wide (big videos make huge frames otherwise), named 00001.pgm, 00002.pgm, ...
ffmpeg -loglevel error -i "$video" -vf "fps=$fps,scale=480:-2,format=gray" frames/%05d.pgm || exit 1

# sound: a plain wav that SDL can load
ffmpeg -loglevel error -i "$video" -vn frames/sound.wav 2> /dev/null

echo "made $(ls frames | grep -c pgm) frames"
if [ -f frames/sound.wav ]; then
    echo "play it with: ./pgmview -s frames -f $fps -a frames/sound.wav"
else
    echo "play it with: ./pgmview -s frames -f $fps   (the video has no sound)"
fi

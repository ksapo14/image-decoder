#!/bin/bash
# turns a video (or a gif) into gray frames and a wav file with ffmpeg, so pgmview can play it
# usage: ./make_frames.sh video.mp4 [fps]   (puts everything in the frames folder)

if [ $# -lt 1 ]; then
    echo "usage: ./make_frames.sh video.mp4 [fps]"
    exit 1
fi
video=$1
fps=${2:-30}

# check these before deleting the old frames, so a typo doesnt lose them
if [ ! -f "$video" ]; then
    echo "cant find $video"
    exit 1
fi
# pgmview plays 1 to 60 frames a second, so dont make frames it cant play
if ! [[ "$fps" =~ ^[0-9]{1,2}$ ]] || [ "$fps" -lt 1 ] || [ "$fps" -gt 60 ]; then
    echo "fps has to be a whole number from 1 to 60"
    exit 1
fi
if ! command -v ffmpeg > /dev/null; then
    echo "ffmpeg isnt installed, see Building in the README"
    exit 1
fi

mkdir -p frames
rm -f frames/*.pgm frames/sound.wav

# frames: gray, 480 wide (big videos make huge frames otherwise), named 00001.pgm, 00002.pgm, ...
ffmpeg -loglevel error -i "$video" -vf "fps=$fps,scale=480:-2,format=gray" frames/%05d.pgm || exit 1

# sound: a plain 16 bit stereo wav that pgmview can play (-ac 2 mixes it down, a movie with 5.1 sound has 6 channels)
ffmpeg -loglevel error -i "$video" -vn -ac 2 -c:a pcm_s16le frames/sound.wav 2> /dev/null

echo "made $(ls frames | grep -c pgm) frames"
if [ -f frames/sound.wav ]; then
    echo "play it with: ./pgmview -s frames -f $fps -a frames/sound.wav"
else
    echo "play it with: ./pgmview -s frames -f $fps   (the video has no sound)"
fi

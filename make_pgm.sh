#!/bin/bash
# turns a picture (png, jpg, gif, bmp, a color ppm, ...) into a gray pgm with ffmpeg, so pgmview can show it
# usage: ./make_pgm.sh picture.png [out.pgm]   (makes assets/picture.pgm, or assets/out.pgm if you give a name)

if [ $# -lt 1 ]; then
    echo "usage: ./make_pgm.sh picture.png [out.pgm]"
    exit 1
fi
picture=$1
name=$(basename "$picture")
out=${2:-${name%.*}.pgm}

# ensure image goes to assets (the one next to this script, so it works from any folder)
case "$out" in
    */*) ;;
    *) out="$(dirname "$0")/assets/$out"; out=${out#./} ;;
esac

if [ ! -f "$picture" ]; then
    echo "cant find $picture"
    exit 1
fi
if ! command -v ffmpeg > /dev/null; then
    echo "ffmpeg isnt installed, see Building in the README"
    exit 1
fi
# ffmpeg cant read and write the same file at once
if [ "$out" -ef "$picture" ]; then
    out=${out%.*}_gray.pgm # in the same folder
fi

# format=gray makes it 8 bit gray, -frames:v 1 takes just the first picture (a gif or video has lots)
if ! ffmpeg -loglevel error -y -i "$picture" -frames:v 1 -update 1 -vf format=gray "$out"; then
    echo "couldnt make a pgm from $picture (is it a picture?)"
    exit 1
fi
# quotes around the name if it has spaces or other odd characters, so the command can be copied as it is
# (single quotes if it has $ ` " \ or ! in it, the shell still reads those inside double quotes)
case "$out" in
    *[\$\`\"\\!]*) echo "show it with: ./pgmview '$out'" ;;
    *[!A-Za-z0-9._/+-]*) echo "show it with: ./pgmview \"$out\"" ;;
    *) echo "show it with: ./pgmview $out" ;;
esac

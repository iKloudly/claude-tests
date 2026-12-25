#!/bin/bash
# contact sheet: sheet.sh out a b c d
o=$1; shift; a=(); for i in "$@"; do a+=(-i tools/shots/$i.jpg); done; n=$#
if [ $n -eq 4 ]; then f="[0]scale=960:-1[a];[1]scale=960:-1[b];[2]scale=960:-1[c];[3]scale=960:-1[d];[a][b]hstack[e];[c][d]hstack[f];[e][f]vstack"; else f="[0]scale=960:-1[a];[1]scale=960:-1[b];[a][b]hstack"; fi
ffmpeg -y -loglevel error "${a[@]}" -filter_complex "$f" -q:v 4 tools/shots/$o.jpg

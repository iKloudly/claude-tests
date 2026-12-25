#!/bin/bash
# 2x2 sheet: shots.sh out a b c d
cd "$(dirname "$0")/shots"; o=$1; shift; ffmpeg -y -loglevel error -i $1.jpg -i ${2:-$1}.jpg -i ${3:-$1}.jpg -i ${4:-$1}.jpg -filter_complex "[0][1]hstack[e];[2][3]hstack[f];[e][f]vstack" -q:v 3 $o.jpg

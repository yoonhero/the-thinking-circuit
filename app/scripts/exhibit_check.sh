#!/bin/sh
set -eu
run=$(mktemp -d)
trap 'rm -rf "$run"' EXIT
SDL_VIDEO_DRIVER=no-video-allowed "$1" --script exhibit --state-dir "$run/check"

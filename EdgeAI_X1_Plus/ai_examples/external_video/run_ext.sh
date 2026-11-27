#!/bin/sh
set -eu

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "$DIR/ext_video_efm_patch/run.sh" --base-package "$DIR/ext_video_efm" "$@"
#!/bin/sh
# Short, explicit EFM capture. Attaches existing stream; never starts video/RTSP.
set -eu
PKG=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
[ "$#" -ge 4 ] && [ "$#" -le 5 ] || {
 echo 'Usage: sh tools/capture_rtsp_diagnostic.sh BASE RTSP_URI EFM_STREAM NEW_OUT_DIR [1..600_FRAMES]' >&2
 exit 2
}
BASE=$1 SOURCE=$2 STREAM=$3 OUT=$4 FRAMES=${5:-60}
case "$SOURCE" in rtsp://*|rtsps://*) ;; *) echo 'RTSP URI required' >&2; exit 2;; esac
case "$FRAMES" in ''|*[!0-9]*) echo 'Frames must be 1..600' >&2; exit 2;; esac
[ "$FRAMES" -ge 1 ] && [ "$FRAMES" -le 600 ] || { echo 'Frames must be 1..600' >&2; exit 2; }
mkdir -p "$(dirname -- "$OUT")"
mkdir "$OUT" # Refuse to overwrite any earlier capture.
echo "Diagnostic capture: $OUT/run.log; NV12 writes affect FPS. Stop the previous EFM producer first."
exec "$PKG/run.sh" --base-package "$BASE" run \
 --mode efm --model "${MODEL_ID:-yolo26n_pose_416}" --decoder software \
 --source "$SOURCE" --stream "$STREAM" --frames "$FRAMES" \
 --pipeline parallel --queue-depth 1 --decode-ahead 0 --color-format rgb \
 --efm-me mapped --copy-mode row --rtsp-latency-ms 500 \
 --save-decoded-nv12 --save-nv12 --efm-verify-copy 1 \
 --out-dir "$OUT" >"$OUT/run.log" 2>&1

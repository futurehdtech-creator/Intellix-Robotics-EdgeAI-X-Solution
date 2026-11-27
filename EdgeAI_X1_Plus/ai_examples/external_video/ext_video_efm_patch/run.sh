#!/usr/bin/env bash
set -euo pipefail
PATCH_ROOT=$(cd "$(dirname "$0")" && pwd)
. "$PATCH_ROOT/config/platform.env"
if [ "${1:-}" != --base-package ] || [ "$#" -lt 2 ]; then
 echo 'Usage: ./run.sh --base-package /path/to/matching_v1_package list|check|probe|run ...' >&2
 exit 2
fi
ROOT=$(cd "$2" && pwd)
shift 2
[ -r "$ROOT/manifest.json" ] || { echo 'Base package manifest missing' >&2; exit 2; }
BASE_SHA=$(sha256sum "$ROOT/manifest.json"); BASE_SHA=${BASE_SHA%% *}
[ "$BASE_SHA" = "$BASE_MANIFEST_SHA256" ] || { echo 'Patch/base target or version mismatch; use the original matching v1 package' >&2; exit 2; }
export LD_LIBRARY_PATH="$ROOT/runtime${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
usage() {
 cat <<'HELP'
Usage:
  ./run.sh --base-package BASE_DIR list
  ./run.sh --base-package BASE_DIR probe [--stream N]
  ./run.sh --base-package BASE_DIR check
  ./run.sh --base-package BASE_DIR run --model MODEL_ID --source FILE.mp4|rtsp://... --stream EFM_ID [options]
Options:
  --rtsp-latency-ms 0..5000 (default 500; compressed packets never dropped for app latency)
  --decoder software      CPU decode only; hardware decoders are rejected
  --pipeline parallel|serial --queue-depth 1..4 (default parallel, depth 1)
  --efm-me mapped|cached (default mapped)
  --copy-mode row|bulk (default row; diagnostic comparison)
  --decode-ahead 0..2 (default 0) --color-format rgb|rgbx (default rgb)
  --mode efm|infer|decode   efm: attach existing running EFM encoder (default)
  --model-file FILE        explicit override; must match selected profile SHA256
  --width 1920 --height 1080 --frames 0 --conf 0.25
  --out-dir NEW_DIR        JSONL metadata, optional processed raw NV12
  --save-nv12              debug: processed.nv12 after drawing
  --save-decoded-nv12      debug: decoded.nv12 before preprocessing + decoded_frames.jsonl
  --efm-verify-copy 0|1    debug: compare mapped YUV/ME before feed (default 0)
  --output-url RTSP_URL    actual existing server URL for selected encoder, printed for VLC
No camera/resource/encoder/RTSP-server initialization is performed.
HELP
}
COMMAND=${1:-help}
if [ "$#" -gt 0 ]; then shift; fi
case "$COMMAND" in
 probe) exec "$PATCH_ROOT/bin/probe_efm" "$@";;
 list) for p in "$ROOT"/config/profiles/*.sh; do basename "$p" .sh; done; exit 0;;
 check)
  "$PATCH_ROOT/bin/ext_video_efm" --version
  command -v gst-inspect-1.0 >/dev/null || { echo 'Missing board gst-inspect-1.0/GStreamer installation' >&2; exit 2; }
  for element in uridecodebin videoconvert videoscale appsink queue; do gst-inspect-1.0 "$element" >/dev/null; done
  echo 'Base plugins load. Validate actual MP4 codec / RTSP with --mode decode before EFM.'
  exit 0;;
 run) ;;
 *) usage; exit 2;;
esac
RTSP_LATENCY=500 PIPELINE=parallel QUEUE_DEPTH=1 EFM_ME=mapped COPY_MODE=row DECODE_AHEAD=0 COLOR_FORMAT=rgb
MODEL= SOURCE= STREAM= MODE=efm MODEL_FILE= WIDTH=1920 HEIGHT=1080 FRAMES=0 CONF=.25 OUT= URL= SAVE=0 SAVE_DECODED=0 VERIFY_COPY=0
while [ "$#" -gt 0 ]; do
 case "$1" in
 --save-nv12) SAVE=1; shift; continue;;
 --save-decoded-nv12) SAVE_DECODED=1; shift; continue;;
 --efm-verify-copy|--rtsp-latency-ms|--decoder|--decode-ahead|--color-format|--copy-mode|--efm-me|--pipeline|--queue-depth|--model|--source|--stream|--mode|--model-file|--width|--height|--frames|--conf|--out-dir|--output-url) [ "$#" -ge 2 ] || { usage; exit 2; };;
 *) echo "Unknown option: $1" >&2; exit 2;;
 esac
 case "$1" in
 --efm-verify-copy) VERIFY_COPY=$2;;
 --rtsp-latency-ms) RTSP_LATENCY=$2;;
 --decoder) [ "$2" = software ] || { echo "Only software decoding is supported" >&2; exit 2; };;
 --decode-ahead) DECODE_AHEAD=$2;; --color-format) COLOR_FORMAT=$2;; --copy-mode) COPY_MODE=$2;; --efm-me) EFM_ME=$2;; --pipeline) PIPELINE=$2;; --queue-depth) QUEUE_DEPTH=$2;;
 --model) MODEL=$2;; --source) SOURCE=$2;; --stream) STREAM=$2;; --mode) MODE=$2;; --model-file) MODEL_FILE=$2;;
 --width) WIDTH=$2;; --height) HEIGHT=$2;; --frames) FRAMES=$2;; --conf) CONF=$2;; --out-dir) OUT=$2;; --output-url) URL=$2;;
 esac
 shift 2
done
[ -n "$SOURCE" ] || { echo '--source required' >&2; exit 2; }
case "$MODE" in efm|infer|decode) ;; *) echo 'Mode must be efm/infer/decode' >&2; exit 2;; esac
LIVE=0
case "$SOURCE" in
 rtsp://*|rtsps://*) LIVE=1;;
 *://*) echo 'Only local files and RTSP sources are supported' >&2; exit 2;;
 *) [ -r "$SOURCE" ] || { echo 'Input file is not readable' >&2; exit 2; };;
esac
EFM=0; DECODE=0
if [ "$MODE" = efm ]; then
 EFM=1
 case "$STREAM" in [0-7]) ;; *) echo 'Select the actual spare EFM --stream 0..7' >&2; exit 2;; esac
fi
[ "$MODE" != decode ] || DECODE=1
STATE_ROOT=${STATE_ROOT:-/tmp/intellix-edgeai}
if [ -z "$OUT" ]; then OUT="$STATE_ROOT/external_video/ext_video_out_$(date +%Y%m%d_%H%M%S)_$$"; fi
mkdir -p "$OUT"
set -- --efm-verify-copy "$VERIFY_COPY" --rtsp-latency-ms "$RTSP_LATENCY" --decode-ahead "$DECODE_AHEAD" --color-format "$COLOR_FORMAT" --copy-mode "$COPY_MODE" --efm-me "$EFM_ME" --pipeline "$PIPELINE" --queue-depth "$QUEUE_DEPTH" --source "$SOURCE" --live "$LIVE" --width "$WIDTH" --height "$HEIGHT" --frames "$FRAMES" --efm "$EFM" --decode-only "$DECODE" --metadata "$OUT/frames.jsonl"
if [ "$MODE" != decode ]; then
 case "$MODEL" in ''|*[!a-zA-Z0-9_]*) echo 'Choose a registered model ID from list' >&2; exit 2;; esac
 PROFILE=$ROOT/config/profiles/$MODEL.sh
 [ -f "$PROFILE" ] || { echo 'No adapter for this model ID; use list' >&2; exit 2; }
 # Generated and checksummed release profile appends exact input/output contracts.
 . "$PROFILE"
 if [ -z "$MODEL_FILE" ]; then MODEL_FILE="$ROOT/models/$MODEL.bin"; fi
 [ -r "$MODEL_FILE" ] || { echo 'Model binary missing' >&2; exit 2; }
 ACTUAL=$(sha256sum "$MODEL_FILE"); ACTUAL=${ACTUAL%% *}
 [ "$ACTUAL" = "$MODEL_SHA256" ] || { echo 'Model hash/target contract mismatch; refusing inference' >&2; exit 2; }
 set -- "$@" --model "$MODEL_FILE" --conf "$CONF"
fi
if [ "$EFM" = 1 ]; then set -- "$@" --stream "$STREAM"; fi
if [ "$SAVE" = 1 ]; then set -- "$@" --raw-output "$OUT/processed.nv12"; fi
if [ "$SAVE_DECODED" = 1 ]; then set -- "$@" --decoded-output "$OUT/decoded.nv12" --decoded-metadata "$OUT/decoded_frames.jsonl"; fi
printf 'Mode=%s output=%sx%s metadata=%s\n' "$MODE" "$WIDTH" "$HEIGHT" "$OUT/frames.jsonl"
if [ -n "$URL" ]; then printf 'VLC: %s (must map to the selected EFM encoder on the existing RTSP server)\n' "$URL"; fi
exec "$PATCH_ROOT/bin/ext_video_efm" "$@"

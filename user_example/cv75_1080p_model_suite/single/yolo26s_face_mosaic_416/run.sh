#!/bin/sh
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$DIR/config/model.env"
export LD_LIBRARY_PATH="$DIR/runtime${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-1}
export OPENBLAS_NUM_THREADS=${OPENBLAS_NUM_THREADS:-1}
export OPENCV_FOR_THREADS_NUM=${OPENCV_FOR_THREADS_NUM:-2}
MODE=${1:-help}
[ "$#" -eq 0 ] || shift
CANVAS_ID=${CANVAS_ID:-0}
STREAM_ID=${STREAM_ID:-0}
DISPLAY_BUFFER_OFFSET=${DISPLAY_BUFFER_OFFSET:-0}
DISPLAY=${DISPLAY:-1}
MAX_FRAMES=${MAX_FRAMES:-0}
CONF_THRESHOLD=${CONF_THRESHOLD:-0.25}
OUT=${OUTPUT_DIR:-/tmp/cv75_${MODEL_ID}_c${CANVAS_ID}}
FILE_INPUT=${1:-${INPUT_IMAGE:-$DIR/test_images/bus.jpg}}
if [ "$MODE" = file ] && [ "$#" -ge 2 ]; then OUT=$2; fi
case "$MODE" in
  info)
    echo "model=$MODEL_ID target=cv75 kind=$KIND input=$INPUT_NAME size=$INPUT_SIZE"
    echo "model_file=$DIR/model/model.bin"
    echo 'status=compiled_and_host_checked; CV75 hardware validation pending'
    exit 0 ;;
  check)
    (cd "$DIR" && sha256sum -c SHA256SUMS.txt)
    echo 'Checksums pass; this does NOT verify driver ABI, inference or video resources.'
    exit 0 ;;
  help|-h|--help)
    echo 'Usage: ./run.sh info|check|raw [OUT]|probe|live|file IMAGE [OUT]|native ARGS'
    echo 'live attaches to existing video; use prepare_video.sh --takeover explicitly to reconfigure.'
    echo 'Env: CANVAS_ID STREAM_ID DISPLAY OSD_SYNC=auto|pts|none DISPLAY_BUFFER_OFFSET MAX_FRAMES OUTPUT_DIR FACE_CONFIG FACE_DETECTION_HOLD_MS'
    exit 0 ;;
  raw|probe|live|file|native) ;;
  *) echo "Unknown mode: $MODE" >&2; exit 2 ;;
esac
"$DIR/preflight.sh" "$MODE"
if [ "$MODE" = live ] && [ "$KIND" != face ]; then
  CHECK_MODE=osd
  if [ "$DISPLAY" = 0 ] && { [ "$KIND" = detection ] || [ "$KIND" = detection_only ] || [ "$KIND" = pose ]; }; then
    CHECK_MODE=inference
  elif { [ "$KIND" = detection ] || [ "$KIND" = detection_only ]; } && [ "${OSD_SYNC:-auto}" = pts ]; then
    CHECK_MODE=sync
  fi
  "$DIR/bin/check_video" "$CANVAS_ID" "$STREAM_ID" "$CHECK_MODE"
fi
case "$MODE" in
  raw)
    OUT=${1:-$OUT/raw}; mkdir -p "$OUT"
    exec "$DIR/tools/test_nnctrl_simple" "$DIR/model/model.bin" "$DIR/calibration_sample/input.bin" "$OUT" 0 0 ;;
  probe)
    if [ "$KIND" = face ]; then
      echo 'Face probe validates the INI source and requires a manual_feed canvas.'
      echo 'An ordinary encoder canvas is not sufficient; configure the package EFM resource first.'
      exec "$DIR/bin/$APP" --config "${FACE_CONFIG:-$DIR/config/face.ini}" \
        --max-frames "${PROBE_FRAMES:-30}" --probe-sources
    fi
    exec "$DIR/bin/probe_eazyai_canvas" --max-id 7 --streams 4 ;;
  native) exec "$DIR/bin/$APP" "$@" ;;
esac
mkdir -p "$OUT"
case "$KIND" in
  detection|detection_only)
    set -- --model "$DIR/model/model.bin" --input-name images --net-color rgb \
      --postprocess yolo26_det --conf-threshold "$CONF_THRESHOLD" --top-k "${TOP_K:-200}" \
      --class-num 80 \
      --max-frames "$MAX_FRAMES" --output-dir "$OUT" --no-raw-dump
    if [ "$KIND" = detection ]; then
      set -- "$@" --track --tracker sdk-mot --track-class-id "${TRACK_CLASS_ID:-0}"
    else
      set -- "$@" --display-max-tracks "${MAX_DRAW_BOXES:-200}" --display-label-prefix detection
    fi
    if [ "${LETTERBOX:-1}" = 1 ]; then set -- "$@" --letterbox; fi
    if [ "$MODE" = file ]; then
      exec "$DIR/bin/$APP" "$@" --input "$FILE_INPUT" --input-kind image --draw-bbox
    fi
    if [ "$DISPLAY" = 1 ]; then
      set -- "$@" --display --display-mode stream --stream-id "$STREAM_ID" --display-buffer-offset "$DISPLAY_BUFFER_OFFSET" --osd-sync "${OSD_SYNC:-auto}"
    fi
    exec "$DIR/bin/$APP" "$@" --input "canvas:$CANVAS_ID" --input-kind canvas ;;
  pose)
    [ "$MODE" = live ] || { echo 'Pose: use raw or live; file decoder not bundled.' >&2; exit 2; }
    set -- --model_path "$DIR/model/model.bin" --input_name images --output_name output0 \
      --canvas_id "$CANVAS_ID" --stream_id "$STREAM_ID" --display_buffer_offset "$DISPLAY_BUFFER_OFFSET" \
      --display_label_prefix "${LABEL_PREFIX:-$MODEL_ID}" --draw_mode 1 \
      --conf_threshold "${POSE_CONF_THRESHOLD:-0.45}" --kpt_threshold "${KPT_THRESHOLD:-0.25}" \
      --nms_threshold 0.45 --measure_time
    [ "$DISPLAY" = 1 ] || set -- "$@" --disable_display
    exec "$DIR/bin/$APP" "$@" ;;
  segmentation|depth)
    [ "$MODE" = live ] || { echo 'This wrapper supports raw/live for seg/depth.' >&2; exit 2; }
    [ "$DISPLAY" = 1 ] || { echo 'SDK seg/depth live requires display; use raw for inference-only smoke.' >&2; exit 2; }
    set -- -m 0 -d 1 -r -t "$MAX_FRAMES" --model_path "$DIR/model/model.bin" \
      --lua_file "$DIR/config/postprocess.lua" -n "$TASK" -c "$CANVAS_ID" -s "$STREAM_ID" \
      --stream_offset "$DISPLAY_BUFFER_OFFSET" --stats_cvflow "${STATS_INTERVAL:-1000}"
    [ "$KIND" != segmentation ] || set -- "$@" --label_path "$DIR/config/labels_coco80.txt"
    exec "$DIR/bin/$APP" "$@" ;;
  face)
    [ "$MODE" = live ] || { echo 'Face: use raw or live; offline video not enabled by this wrapper.' >&2; exit 2; }
    echo "Face EFM mapping is read from ${FACE_CONFIG:-$DIR/config/face.ini}; CANVAS_ID/STREAM_ID are ignored."
    exec "$DIR/bin/$APP" --config "${FACE_CONFIG:-$DIR/config/face.ini}" \
      --conf "${FACE_CONF_THRESHOLD:-0.30}" --mask "${MASK_MODE:-mosaic}" \
      --max-frames "$MAX_FRAMES" --detection-hold-ms "${FACE_DETECTION_HOLD_MS:-1000}" --require-live ;;
esac

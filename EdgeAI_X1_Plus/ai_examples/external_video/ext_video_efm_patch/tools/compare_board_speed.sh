#!/bin/sh
# Opt-in board A/B: existing EFM only; no raw capture, audit, resource or RTSP setup.
set -eu
[ "$#" -ge 6 ] && [ "$#" -le 7 ] || {
 echo 'Usage: sh tools/compare_board_speed.sh V18_DIR V19_DIR BASE SOURCE EFM_STREAM NEW_OUT_ROOT [FRAMES=600]' >&2
 exit 2
}
V18=$1 V19=$2 BASE=$3 SOURCE=$4 STREAM=$5 OUT=$6 FRAMES=${7:-600}
[ "$V18" != "$V19" ] || { echo 'Two different patch directories required' >&2; exit 2; }
for pkg in "$V18" "$V19"; do [ -x "$pkg/run.sh" ] || { echo 'Missing executable run.sh' >&2; exit 2; }; done
case "$STREAM" in [0-7]) ;; *) echo 'EFM stream must be 0..7' >&2; exit 2;; esac
case "$FRAMES" in ''|*[!0-9]*) exit 2;; esac
[ "$FRAMES" -ge 60 ] && [ "$FRAMES" -le 36000 ] || { echo 'Frames must be 60..36000' >&2; exit 2; }
mkdir -p "$(dirname -- "$OUT")";mkdir "$OUT"
echo 'Stop other AI writers before this comparison. Existing encoder and RTSP remain running.'
for round in 1 2 3; do
 # Reverse middle pair to reduce ordering/thermal bias.
 case "$round" in 2) ORDER='v19 v18';; *) ORDER='v18 v19';; esac
 for label in $ORDER; do
  case "$label" in v18) PKG=$V18;; *) PKG=$V19;; esac
  DEST=$OUT/${label}_${round}
  "$PKG/run.sh" --base-package "$BASE" run \
   --mode efm --model "${MODEL_ID:-yolo26n_pose_416}" --decoder software \
   --source "$SOURCE" --stream "$STREAM" --frames "$FRAMES" \
   --pipeline parallel --queue-depth 1 --decode-ahead 0 --color-format rgb \
   --efm-me mapped --copy-mode row --rtsp-latency-ms 500 \
   --out-dir "$DEST" >"${DEST}.log" 2>&1
  echo "$label round=$round"
  grep '^PERF phase=final ' "${DEST}.log"
  grep '^PIPELINE ' "${DEST}.log"
 done
done
echo "Logs and metadata: $OUT. Compare median pipeline_fps; raw/audit must remain disabled."

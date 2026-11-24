#!/bin/sh
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
MODE=${1:-help}
case "$MODE" in
  check) (cd "$DIR" && sha256sum -c SHA256SUMS.txt); exit 0 ;;
  info) "$DIR/lane0/run.sh" info; "$DIR/lane1/run.sh" info; exit 0 ;;
  raw) "$DIR/lane0/run.sh" raw "${OUTPUT_DIR:-/tmp/cv75_dual}/raw0"; "$DIR/lane1/run.sh" raw "${OUTPUT_DIR:-/tmp/cv75_dual}/raw1"; exit 0 ;;
  probe) exec "$DIR/lane0/run.sh" probe ;;
  live) ;;
  *) echo 'Usage: ./run_dual.sh check|info|raw|probe|live'; echo 'Env: CANVAS0=0 CANVAS1=1 STREAM0=0 STREAM1=1 DISPLAY=1'; exit 0 ;;
esac
CANVAS0=${CANVAS0:-0}; CANVAS1=${CANVAS1:-1}
STREAM0=${STREAM0:-0}; STREAM1=${STREAM1:-1}
[ "$CANVAS0" != "$CANVAS1" ] || { echo 'ERROR: dual case requires two independent canvases.' >&2; exit 2; }
[ "$STREAM0" != "$STREAM1" ] || { echo 'ERROR: dual case requires separate OSD streams.' >&2; exit 2; }
LOG_DIR=${LOG_DIR:-/tmp/cv75_$(basename "$DIR")}
mkdir -p "$LOG_DIR"
LOCK=$LOG_DIR/running.lock
mkdir "$LOCK" 2>/dev/null || { echo "Already running or stale lock: $LOCK (confirm old process stopped before removing lock)." >&2; exit 1; }
P0=; P1=
cleanup() {
  trap '' INT TERM
  [ -z "$P0" ] || kill -TERM "$P0" 2>/dev/null || true
  [ -z "$P1" ] || kill -TERM "$P1" 2>/dev/null || true
  sleep 1
  [ -z "$P0" ] || kill -KILL "$P0" 2>/dev/null || true
  [ -z "$P1" ] || kill -KILL "$P1" 2>/dev/null || true
  [ -z "$P0" ] || wait "$P0" 2>/dev/null || true
  [ -z "$P1" ] || wait "$P1" 2>/dev/null || true
  rmdir "$LOCK" 2>/dev/null || true
}
trap cleanup EXIT
trap 'exit 130' INT TERM
CANVAS_ID=$CANVAS0 STREAM_ID=$STREAM0 DISPLAY_BUFFER_OFFSET=0 \
  OUTPUT_DIR="$LOG_DIR/lane0" "$DIR/lane0/run.sh" live > "$LOG_DIR/lane0.log" 2>&1 & P0=$!
CANVAS_ID=$CANVAS1 STREAM_ID=$STREAM1 DISPLAY_BUFFER_OFFSET=0x01000000 \
  OUTPUT_DIR="$LOG_DIR/lane1" "$DIR/lane1/run.sh" live > "$LOG_DIR/lane1.log" 2>&1 & P1=$!
echo "Started pid0=$P0 pid1=$P1 logs=$LOG_DIR; Ctrl+C stops only these children."
echo 'Preview: rtsp://BOARD_IP/stream1 and /stream2 (board RTSP mapping must match).'
while kill -0 "$P0" 2>/dev/null && kill -0 "$P1" 2>/dev/null; do sleep 1; done
set +e
if ! kill -0 "$P0" 2>/dev/null; then wait "$P0"; RC=$?; P0=; else wait "$P1"; RC=$?; P1=; fi
set -e
echo "One lane exited (status $RC); stopping partner. Inspect lane0.log/lane1.log."
exit "$RC"

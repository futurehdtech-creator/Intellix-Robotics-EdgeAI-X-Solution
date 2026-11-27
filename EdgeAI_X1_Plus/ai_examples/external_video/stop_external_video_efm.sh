#!/bin/sh
# Stop external-video AI only, or the entire output chain with --all.
set -u

usage() {
  echo 'Usage: stop_external_video_efm.sh [--all]'
  echo 'Default: stop only the external-video AI producer.'
  echo '--all: also stop rtsp_server and return IAV to IDLE.'
}

STOP_ALL=0
while [ "$#" -gt 0 ]; do
  case "$1" in
    --all) STOP_ALL=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "ERROR: unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

pkill -INT -f '[e]xt_video_efm_patch/bin/ext_video_efm' 2>/dev/null || true
sleep 2

if ps | grep '[e]xt_video_efm_patch/bin/ext_video_efm' >/dev/null 2>&1; then
  echo 'WARN: external-video AI is still running; no SIGKILL was sent.' >&2
  exit 1
fi
echo 'external-video AI stopped.'

if [ "$STOP_ALL" = 1 ]; then
  pkill -TERM -f '[r]tsp_server' 2>/dev/null || true
  sleep 1
  if command -v test_encode >/dev/null 2>&1; then
    test_encode --idle --nopreview
  fi
  echo 'rtsp_server stopped and IAV returned to IDLE.'
fi

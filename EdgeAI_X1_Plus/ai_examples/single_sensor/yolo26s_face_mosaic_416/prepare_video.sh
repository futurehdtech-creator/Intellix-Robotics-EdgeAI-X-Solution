#!/bin/sh
# Explicit, opt-in resource takeover. Does not load arbitrary sensor modules.
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "${1:-}" != --takeover ]; then
  echo 'Usage: ./prepare_video.sh --takeover'
  echo 'WARNING: stops board video encoding/preview. Stop all existing AI/EFM clients first.'
  echo 'Initialize the actual CV75 sensor/bridge/AAA with the board vendor scripts beforehand.'
  exit 2
fi
"$DIR/preflight.sh" live
[ "$(id -u)" = 0 ] || { echo 'Run takeover as root.' >&2; exit 1; }
for tool in test_encode test_mempart; do command -v "$tool" >/dev/null; done
. "$DIR/config/video.env"
[ "${RAW_PASSTHROUGH:-0}" != 1 ] || [ "$CAMERAS" = 1 ] || {
  echo 'RAW_PASSTHROUGH=1 is supported only by the single-camera 4K-VIN profile.' >&2
  exit 2
}
CFG=${RESOURCE_CFG:-$DIR/resources/video.lua}
test -r "$CFG"
echo "Taking over video: $CFG; no sensor modules or GPIO are changed."
test_encode --idle --nopreview
if [ "$EFM" = 1 ]; then
  test_mempart -m 2 -f
  test_mempart -m 2 -s "${EFM_MEM_SIZE:-0x02000000}"
else
  test_mempart -m 4 -f
  test_mempart -m 4 -s "${OVERLAY_MEM_SIZE:-0x04000000}"
fi
test_encode --resource-cfg "$CFG" --enc-mode "${ENC_MODE:-0}"
if [ "$EFM" = 1 ]; then
  if [ "${RAW_PASSTHROUGH:-0}" = 1 ]; then
    test_encode -A -H "${RAW_SIZE:-3840x2160}" -b "${RAW_CANVAS_ID:-0}" \
      --bitrate "${RAW_BITRATE:-12000000}" -e
    test_encode -B -H 1920x1080 -b 24 --bitrate "${BITRATE:-6000000}" --efm-frame-rate 30 -e
  else
    test_encode -A -H 1920x1080 -b 24 --bitrate "${BITRATE:-6000000}" --efm-frame-rate 30 -e
  fi
  if [ "$CAMERAS" = 2 ]; then
    test_encode -B -H 1920x1080 -b 24 --bitrate "${BITRATE:-6000000}" --efm-frame-rate 30 -e
  fi
else
  test_encode -A -h 1920x1080 -b 0 --bitrate "${BITRATE:-6000000}" -e
  if [ "$CAMERAS" = 2 ]; then
    test_encode -B -h 1920x1080 -b 1 --bitrate "${BITRATE:-6000000}" -e
  fi
fi
echo 'Resource setup complete. Start run.sh live / run_dual.sh live next.'
if [ "$EFM" = 1 ] && [ "${RAW_PASSTHROUGH:-0}" = 1 ]; then
  echo 'Routing: stream0=raw source, stream1=1080p EFM result; use config/face_4k_vin.ini.'
fi
echo 'Start the board rtsp_server separately if it is not running (do not launch duplicates).'

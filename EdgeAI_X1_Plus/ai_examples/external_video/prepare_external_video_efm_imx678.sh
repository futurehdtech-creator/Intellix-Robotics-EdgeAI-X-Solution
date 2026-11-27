#!/bin/sh
# Prepare the verified CV75 + IMX678 external-video EFM output chain.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}
RESOURCE_CFG=${RESOURCE_CFG:-$AI_EXAMPLES_ROOT/extensions/ext_video_efm.lua}
RUN_EXT=${RUN_EXT:-$SCRIPT_DIR/run_ext.sh}

VIN_ID=${VIN_ID:-0}
SENSOR_ADDR=${SENSOR_ADDR:-0x1a}
SENSOR_BUS_ID=${SENSOR_BUS_ID:-3}
SENSOR_LANES=${SENSOR_LANES:-4}
EFM_MEM_SIZE=${EFM_MEM_SIZE:-0x02000000}
VIN_BITRATE=${VIN_BITRATE:-12000000}
EFM_BITRATE=${EFM_BITRATE:-4000000}
EFM_FPS=${EFM_FPS:-30}
EFM_STREAM=${EFM_STREAM:-1}
RTSP_LOG=${RTSP_LOG:-/tmp/rtsp.log}

usage() {
  cat <<'EOF'
Usage: prepare_external_video_efm_imx678.sh --takeover [--no-rtsp] [--restart-rtsp]

This command resets the active IAV video chain, initializes IMX678 when needed,
allocates the EFM partition and starts stream 0 (4K VIN) plus stream 1 (1080p EFM).

Options:
  --takeover      Required acknowledgement that active preview/encoding is reset.
  --no-rtsp       Do not start the board rtsp_server.
  --restart-rtsp  Restart the board rtsp_server after preparing the streams.

Environment overrides:
  AI_EXAMPLES_ROOT RESOURCE_CFG VIN_ID SENSOR_ADDR SENSOR_BUS_ID SENSOR_LANES
  EFM_MEM_SIZE VIN_BITRATE EFM_BITRATE EFM_FPS EFM_STREAM RTSP_LOG
EOF
}

TAKEOVER=0
START_RTSP=1
RESTART_RTSP=0
while [ "$#" -gt 0 ]; do
  case "$1" in
    --takeover) TAKEOVER=1 ;;
    --no-rtsp) START_RTSP=0 ;;
    --restart-rtsp) START_RTSP=1; RESTART_RTSP=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "ERROR: unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

[ "$TAKEOVER" = 1 ] || { echo 'ERROR: --takeover is required.' >&2; usage >&2; exit 2; }
[ "$(id -u)" = 0 ] || { echo 'ERROR: run as root.' >&2; exit 1; }
[ -c /dev/iav ] || { echo 'ERROR: /dev/iav is missing.' >&2; exit 1; }
[ -c /dev/cavalry ] || { echo 'ERROR: /dev/cavalry is missing.' >&2; exit 1; }
[ -r "$RESOURCE_CFG" ] || { echo "ERROR: resource config missing: $RESOURCE_CFG" >&2; exit 2; }
[ -x "$RUN_EXT" ] || { echo "ERROR: launcher is not executable: $RUN_EXT" >&2; exit 2; }

for tool in init.sh test_aaa_service modprobe test_encode test_mempart; do
  command -v "$tool" >/dev/null 2>&1 || { echo "ERROR: required command missing: $tool" >&2; exit 1; }
done

COMPAT=$(tr '\000' ' ' < /proc/device-tree/compatible 2>/dev/null || true)
case "$COMPAT" in
  *cv75*|*cv7s*) ;;
  *) echo "ERROR: this script requires a CV75/CV7S target: $COMPAT" >&2; exit 1 ;;
esac

echo "AI_EXAMPLES_ROOT=$AI_EXAMPLES_ROOT"
echo "RESOURCE_CFG=$RESOURCE_CFG"
echo "IMX678 vinc_id=$VIN_ID addr=$SENSOR_ADDR bus_id=$SENSOR_BUS_ID lane=$SENSOR_LANES"

# Stop only the external-video producer before taking over IAV resources.
pkill -INT -f '[e]xt_video_efm_patch/bin/ext_video_efm' 2>/dev/null || true
sleep 1

init.sh --na

if ps | grep '[t]est_aaa_service' >/dev/null 2>&1; then
  echo 'AAA service already running.'
else
  test_aaa_service -a > /tmp/test_aaa_service.log 2>&1 &
  sleep 2
  ps | grep '[t]est_aaa_service' >/dev/null 2>&1 || {
    echo 'ERROR: test_aaa_service failed; see /tmp/test_aaa_service.log' >&2
    exit 1
  }
fi

if lsmod | awk '$1 == "imx678_mipi" { found=1 } END { exit !found }'; then
  echo 'imx678_mipi already loaded; existing module parameters are retained.'
else
  modprobe imx678_mipi \
    vinc_id="$VIN_ID" \
    addr="$SENSOR_ADDR" \
    bus_id="$SENSOR_BUS_ID" \
    lane="$SENSOR_LANES"
fi

test_encode --idle --nopreview
if ! test_mempart -m 2 -f; then
  echo 'WARN: USR partition was not freeable; attempting a fresh allocation.' >&2
fi
test_mempart -m 2 -s "$EFM_MEM_SIZE"
test_mempart -m 2

test_encode --resource-cfg "$RESOURCE_CFG" --enc-mode 0
test_encode -A -H 3840x2160 -b 0 --bitrate "$VIN_BITRATE" -e
test_encode -B -H 1920x1080 -b 24 --bitrate "$EFM_BITRATE" --efm-frame-rate "$EFM_FPS" -e

if [ "$START_RTSP" = 1 ]; then
  command -v rtsp_server >/dev/null 2>&1 || { echo 'ERROR: rtsp_server is missing.' >&2; exit 1; }
  if [ "$RESTART_RTSP" = 1 ]; then
    pkill -TERM -f '[r]tsp_server' 2>/dev/null || true
    sleep 1
  fi
  if ps | grep '[r]tsp_server' >/dev/null 2>&1; then
    echo 'rtsp_server already running.'
  else
    rtsp_server > "$RTSP_LOG" 2>&1 &
    sleep 3
    ps | grep '[r]tsp_server' >/dev/null 2>&1 || {
      echo "ERROR: rtsp_server failed; see $RTSP_LOG" >&2
      exit 1
    }
  fi
fi

PROBE_OUTPUT=$($RUN_EXT probe --stream "$EFM_STREAM")
printf '%s\n' "$PROBE_OUTPUT"
echo "$PROBE_OUTPUT" | grep 'visible=1920x1080' >/dev/null 2>&1 || {
  echo 'ERROR: EFM stream is not visible at 1920x1080.' >&2
  exit 1
}
echo "$PROBE_OUTPUT" | grep 'efm_enable=1' >/dev/null 2>&1 || {
  echo 'ERROR: EFM is not enabled on the selected stream.' >&2
  exit 1
}
echo "$PROBE_OUTPUT" | grep 'candidate_1080p_efm=yes' >/dev/null 2>&1 || {
  echo 'ERROR: selected stream is not a valid 1080p EFM candidate.' >&2
  exit 1
}

echo 'READY: external-video EFM chain prepared successfully.'
echo "Next: $RUN_EXT run --mode efm --model MODEL --source SOURCE --stream $EFM_STREAM --out-dir NEW_DIR"

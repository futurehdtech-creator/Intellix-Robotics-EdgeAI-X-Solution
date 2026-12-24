#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}
RESOURCE_CFG="$AI_EXAMPLES_ROOT/extensions/ext_video_efm_virtual_1080p.lua"
RUN_EXT="$SCRIPT_DIR/run_ext.sh"

fail() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

process_running() {
  ps | grep -q "$1"
}

virtual_vin_loaded() {
  for param in vin_virtual_flag custom_format_enable; do
    value=$(cat "/sys/module/ambds/parameters/$param" 2>/dev/null) || return 1
    case "$value" in 1|Y|y) ;; *) return 1 ;; esac
  done
}

status() {
  virtual_vin_loaded || fail 'ambds virtual VIN parameters are not enabled or readable'
  [ ! -d /sys/module/imx678_mipi ] || fail 'IMX678 module is still loaded; use a clean boot'
  [ -c /dev/iav ] && [ -c /dev/cavalry ] || fail 'IAV or Cavalry device is missing'
  process_running '[t]est_aaa_service' || fail 'AAA service is stopped'
  process_running '[r]tsp_server' || fail 'RTSP server is stopped'
  probe=$("$RUN_EXT" probe --stream 1) || fail 'EFM probe failed'
  printf '%s\n' "$probe"
  printf '%s\n' "$probe" | grep -q 'candidate_1080p_efm=yes' ||
    fail 'Stream B is not ready for 1080p EFM'
  echo 'READY=yes'
}

case "${1:-}" in
  --status) status; exit 0 ;;
  --takeover) ;;
  *) echo "Usage: STATE_ROOT=/absolute/data/path $0 --takeover | $0 --status"; exit 2 ;;
esac

[ "$(id -u)" = 0 ] || fail 'run as root'
[ -r "$RESOURCE_CFG" ] || fail "resource config missing: $RESOURCE_CFG"
[ -x "$RUN_EXT" ] || fail "launcher is not executable: $RUN_EXT"
[ ! -d /sys/module/imx678_mipi ] || fail 'IMX678 module is still loaded; use a clean boot'
for tool in init.sh modprobe test_aaa_service test_mempart test_encode rtsp_server; do
  command -v "$tool" >/dev/null 2>&1 || fail "required command missing: $tool"
done

case "${STATE_ROOT:-}" in
  /*) ;;
  *) fail 'set STATE_ROOT to an absolute data directory before --takeover' ;;
esac
state="${STATE_ROOT%/}/external_video"
mkdir -p "$state" || fail "cannot create log directory: $state"
[ -w "$state" ] || fail "log directory is not writable: $state"
run_id="$(date +%Y%m%d-%H%M%S)-$$"
echo "AAA and RTSP logs: $state (*-$run_id.log)"

init.sh --na
modprobe ambds vin_virtual_flag=1 custom_format_enable=1
virtual_vin_loaded || fail 'ambds did not expose the required virtual VIN parameters'
[ ! -d /sys/module/imx678_mipi ] || fail 'board initialization loaded IMX678'

if ! process_running '[t]est_aaa_service'; then
  test_aaa_service -a > "$state/aaa-virtual-$run_id.log" 2>&1 &
  sleep 2
fi
process_running '[t]est_aaa_service' || fail 'AAA failed; see its log'

test_encode --idle --nopreview
test_mempart -m 2 -f || echo 'USR partition was not freeable; trying allocation'
test_mempart -m 2 -s 0x02000000
test_encode --resource-cfg "$RESOURCE_CFG" --enc-mode 0 \
  --chan-vcap-mode-enable 1 --raw-capture 1 --enc-raw-rgb 1
test_encode -B -H 1920x1080 -b 24 --bitrate 4000000 --efm-frame-rate 30 -e

if ! process_running '[r]tsp_server'; then
  rtsp_server > "$state/rtsp-virtual-$run_id.log" 2>&1 &
  sleep 3
fi
status

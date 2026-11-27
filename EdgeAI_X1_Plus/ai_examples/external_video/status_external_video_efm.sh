#!/bin/sh
# Read-only status report for the external-video EFM chain.
set -u

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}
RUN_EXT=${RUN_EXT:-$SCRIPT_DIR/run_ext.sh}
EFM_STREAM=${EFM_STREAM:-1}
READY=1

show_process() {
  label=$1
  pattern=$2
  if ps | grep "$pattern" >/dev/null 2>&1; then
    echo "$label=running"
  else
    echo "$label=stopped"
    return 1
  fi
}

echo "AI_EXAMPLES_ROOT=$AI_EXAMPLES_ROOT"
echo "EFM_STREAM=$EFM_STREAM"
[ -c /dev/iav ] && echo 'iav_device=present' || { echo 'iav_device=missing'; READY=0; }
[ -c /dev/cavalry ] && echo 'cavalry_device=present' || { echo 'cavalry_device=missing'; READY=0; }

if lsmod | awk '$1 == "imx678_mipi" { found=1 } END { exit !found }'; then
  echo 'imx678_mipi=loaded'
else
  echo 'imx678_mipi=not-loaded'
  READY=0
fi

show_process aaa_service '[t]est_aaa_service' || READY=0
show_process rtsp_server '[r]tsp_server' || true
show_process external_video_ai '[e]xt_video_efm_patch/bin/ext_video_efm' || true

if command -v test_mempart >/dev/null 2>&1; then
  echo '--- USR partition 2 ---'
  test_mempart -m 2 || READY=0
fi

if [ -x "$RUN_EXT" ]; then
  echo '--- EFM probe ---'
  PROBE_OUTPUT=$($RUN_EXT probe --stream "$EFM_STREAM" 2>&1) || {
    printf '%s\n' "$PROBE_OUTPUT"
    READY=0
    PROBE_OUTPUT=
  }
  [ -z "$PROBE_OUTPUT" ] || printf '%s\n' "$PROBE_OUTPUT"
  echo "$PROBE_OUTPUT" | grep 'candidate_1080p_efm=yes' >/dev/null 2>&1 || READY=0
else
  echo "launcher=missing-or-not-executable:$RUN_EXT"
  READY=0
fi

if [ "$READY" = 1 ]; then
  echo 'READY=yes'
  exit 0
fi

echo 'READY=no'
exit 1

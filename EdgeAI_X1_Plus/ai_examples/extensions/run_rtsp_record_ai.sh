#!/bin/sh
# ============================================================
# CV75 model suite - single lane: RTSP + loop recording + AI
#
# Usage:
#   sh run_rtsp_record_ai.sh [PKG] [CANVAS_ID] [STREAM_ID] [PORT] [MOUNT]
#
# Examples:
#   sh run_rtsp_record_ai.sh
#   sh run_rtsp_record_ai.sh yolo26s_pose_416 1 1 8560 /pose
#   sh run_rtsp_record_ai.sh yolo26s_seg_416  1 1 8562 /seg
#
# Overridable environment:
#   AI_EXAMPLES_ROOT=<dir> automatically derived from this script
#   BOARD_ROOT=<dir>       board runtime root (default /sdcard/mmcblk0p7)
#   STATE_ROOT=<dir>       logs/output/recordings (default $BOARD_ROOT/intellix-edgeai-data)
#   BOARD_SUPPORT_ROOT     default $SCRIPT_DIR/board_support
#   OVERLAY=auto|64|8     auto: 64MB for det/pose, 8MB for seg/depth
#   MODE=auto|live|native auto: native+fsync_off for seg/depth
#   OSD_SYNC=none|auto|pts  (default none)
#
# Known issues handled here:
#   1) overlay allocation requires -S (CMA_SHARE), else Bad address
#   2) 64MB overlay is required for det/pose with 4K+1080p encoding (otherwise SIGBUS)
#   3) seg/depth mask OSD needs the 8MB layout and native --fsync_off
#   4) AI must run under nohup (SIGHUP kills it after ~400 frames)
#   5) AI output must not go to /tmp (tmpfs exhaustion)
#   6) cleanup patterns must not match this script's own command line
#   7) AAA is started by the vendor startup script; do not start a second one
# ============================================================
set -u

PKG=${1:-yolo26s_det_track_416}
CID=${2:-1}
SID=${3:-1}
PORT=${4:-8558}
MOUNT=${5:-/test}

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-${SUITE:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}}
BOARD_ROOT=${BOARD_ROOT:-${ROOT:-/sdcard/mmcblk0p7}}
STATE_ROOT=${STATE_ROOT:-$BOARD_ROOT/intellix-edgeai-data}
BOARD_SUPPORT_ROOT=${BOARD_SUPPORT_ROOT:-$SCRIPT_DIR/board_support}
VENDOR_START=${VENDOR_START:-$BOARD_SUPPORT_ROOT/scripts/cv75_run_2_vin_imx678_imx662.sh}
VENCCAP=${VENCCAP:-$BOARD_SUPPORT_ROOT/bin/test-venccap-rtsp-loop-record}
OSD_SYNC=${OSD_SYNC:-none}
OVERLAY=${OVERLAY:-auto}
MODE=${MODE:-auto}

PKGDIR=$AI_EXAMPLES_ROOT/single_sensor/$PKG
LOGDIR=$STATE_ROOT/logs
RUN_DIR=$STATE_ROOT/run
RECORD_DIR=$STATE_ROOT/recordings/single
AI_OUT=$STATE_ROOT/output
LOOP=$RUN_DIR/loop_${PORT}.sh
PORTHEX=$(printf '%04X' "$PORT")

case "$PKG" in
  *seg*|*depth*) DEF_OVERLAY=8;  DEF_MODE=native ;;
  *)             DEF_OVERLAY=64; DEF_MODE=live   ;;
esac
[ "$OVERLAY" = auto ] && OVERLAY=$DEF_OVERLAY
[ "$MODE"    = auto ] && MODE=$DEF_MODE

case "$PKG" in
  *seg*)   NET=yolo26_seg ;;
  *depth*) NET=depth_anything ;;
  *)       NET= ;;
esac

mkdir -p "$RECORD_DIR" "$AI_OUT" "$LOGDIR" "$RUN_DIR"

echo "============================================================"
echo " CV75 single-lane test"
echo "   PKG=$PKG  canvas=$CID  stream=$SID  rtsp=:$PORT$MOUNT"
echo "   overlay=${OVERLAY}MB  mode=$MODE  osd_sync=$OSD_SYNC"
echo "   AI_EXAMPLES_ROOT=$AI_EXAMPLES_ROOT"
echo "   BOARD_ROOT=$BOARD_ROOT"
echo "   STATE_ROOT=$STATE_ROOT"
echo "============================================================"

# ---------- [0/7] preflight ----------
echo "===== [0/7] preflight ====="
PF=0
command -v init.sh >/dev/null 2>&1 || { echo "  [MISS] command init.sh (not in PATH)"; PF=1; }
[ -x "$VENDOR_START" ] || { echo "  [MISS] $VENDOR_START"; PF=1; }
[ -x "$VENCCAP" ]      || { echo "  [MISS] $VENCCAP"; PF=1; }
for t in test_encode test_mempart; do
  command -v "$t" >/dev/null 2>&1 || { echo "  [MISS] command $t"; PF=1; }
done
[ -d "$PKGDIR" ]      || { echo "  [MISS] package dir $PKGDIR"; PF=1; }
[ -x "$PKGDIR/run.sh" ] || { echo "  [MISS] $PKGDIR/run.sh"; PF=1; }
if [ "$PF" -ne 0 ]; then
  echo "preflight FAILED - fix the items above (see README_scripts.md)"
  exit 1
fi
echo "  preflight OK"

# ---------- [1/7] cleanup ----------
echo "===== [1/7] cleanup ====="
pkill -9 -f "/bin/yolo"                   2>/dev/null
pkill -9 -f "/bin/face"                   2>/dev/null
pkill -9 -f "/bin/test_eazyai"            2>/dev/null
pkill -9 -f "$(basename "$VENCCAP")"      2>/dev/null
pkill -9 -f rtsp_server                   2>/dev/null
pkill -9 -f test_aaa_service              2>/dev/null
sleep 2

# ---------- [2/7] init + sensors ----------
echo "===== [2/7] init + sensor drivers ====="
cd "$BOARD_ROOT" || exit 1
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4 2>/dev/null || echo "  WARN: imx678 modprobe failed"
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0          2>/dev/null || echo "  WARN: imx662 modprobe failed"

# ---------- [3/7] overlay ----------
echo "===== [3/7] overlay policy: ${OVERLAY}MB ====="
echo "--- before ---"; grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null

test_encode --idle --nopreview >/dev/null 2>&1
sleep 1

if [ "$OVERLAY" = "8" ] && grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null | grep -q "0x00823000"; then
  echo "overlay already at 8MB default"
else
  test_mempart -m 4 -f >/dev/null 2>&1
  sleep 1
  if [ "$OVERLAY" = "64" ]; then
    test_mempart -m 4 -s 0x04000000 -S || echo "  WARN: 64MB overlay alloc failed"
  else
    test_mempart -m 4 -s 0x00823000 -S || echo "  WARN: 8MB overlay alloc failed"
  fi
fi
echo "--- after ---"; grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null

# ---------- [4/7] encoders ----------
echo "===== [4/7] start encoders (vendor script) ====="
test_encode --idle --nopreview >/dev/null 2>&1
sleep 1
"$VENDOR_START"
sleep 4
grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null

# ---------- [5/7] rtsp + recording ----------
echo "===== [5/7] release bitstream + start RTSP/recording ====="
pkill -9 -f rtsp_server 2>/dev/null
sleep 1
rm -f "$RECORD_DIR"/recD_*.mp4

cat > "$LOOP" <<EOF
#!/bin/sh
exec "$VENCCAP" --port "$PORT" --mount "$MOUNT" --output "$RECORD_DIR/recD" --max-files 5 --max-size-time 5 --video-stream-id "$SID" --video-format h264 --no-audio
EOF
chmod +x "$LOOP"
nohup "$LOOP" > "$LOGDIR/loop_${PORT}.log" 2>&1 &
sleep 10
if grep -q "first IDR" "$LOGDIR/loop_${PORT}.log" 2>/dev/null; then
  grep "first IDR" "$LOGDIR/loop_${PORT}.log"
else
  echo "  WARN: no first IDR yet; loop log tail:"
  tail -5 "$LOGDIR/loop_${PORT}.log" 2>/dev/null
fi

# ---------- [6/7] AI ----------
echo "===== [6/7] start AI (canvas=$CID stream=$SID mode=$MODE) ====="
chmod +x "$PKGDIR/run.sh" "$PKGDIR/prepare_video.sh" "$PKGDIR/preflight.sh" 2>/dev/null
chmod +x "$PKGDIR"/bin/* "$PKGDIR"/tools/* 2>/dev/null

if [ "$MODE" = "native" ]; then
  nohup env OUTPUT_DIR="$AI_OUT" CANVAS_ID="$CID" STREAM_ID="$SID" DISPLAY=1 \
    "$PKGDIR/run.sh" native -m 0 -d 1 -r -c "$CID" -s "$SID" \
      --model_path "$PKGDIR/model/model.bin" \
      --lua_file "$PKGDIR/config/postprocess.lua" \
      -n "$NET" --label_path "$PKGDIR/config/labels_coco80.txt" \
      --fsync_off \
    > "$LOGDIR/ai_${PKG}.log" 2>&1 &
else
  nohup env OUTPUT_DIR="$AI_OUT" CANVAS_ID="$CID" STREAM_ID="$SID" \
    DISPLAY=1 OSD_SYNC="$OSD_SYNC" \
    "$PKGDIR/run.sh" live > "$LOGDIR/ai_${PKG}.log" 2>&1 &
fi
sleep 8

# ---------- [7/7] self-check ----------
echo "===== [7/7] self-check ====="
PASS=0; FAIL=0
chk() { if [ "$2" = 0 ]; then echo "  [PASS] $1"; PASS=$((PASS+1)); else echo "  [FAIL] $1"; FAIL=$((FAIL+1)); fi; }

grep -q "IAV_PART_OVERLAY" /proc/ambarella/cma 2>/dev/null ; chk "overlay allocated" $?
ps | grep test_aaa      | grep -v grep >/dev/null 2>&1 ; chk "AAA running" $?
ps | grep "$(basename "$VENCCAP")" | grep -v grep >/dev/null 2>&1 ; chk "RTSP/recording running" $?
grep -q "first IDR" "$LOGDIR/loop_${PORT}.log" 2>/dev/null ; chk "loop got first IDR" $?
ps | grep -E "/bin/yolo|/bin/face|/bin/test_eazyai" | grep -v grep >/dev/null 2>&1 ; chk "AI process alive" $?
grep -q "eazyai_init.*failed\|ea_env_open failed" "$LOGDIR/ai_${PKG}.log" 2>/dev/null && RC=1 || RC=0 ; chk "no AI init failure" $RC
grep -q "osd_stream_refresh.*failed" "$LOGDIR/ai_${PKG}.log" 2>/dev/null && RC=1 || RC=0 ; chk "no OSD refresh error" $RC
ls -l "$RECORD_DIR"/recD_*.mp4 2>/dev/null | awk '$5>100000{c++}END{exit !c}' ; chk "recording has data (>100KB)" $?
grep -q ":$PORTHEX" /proc/net/tcp 2>/dev/null ; chk "RTSP port $PORT listening" $?

echo ""
echo "--- overlay ---"; grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null
echo "--- processes ---"; ps | grep -E "/bin/yolo|/bin/face|/bin/test_eazyai|test-venccap|test_aaa" | grep -v grep
echo "--- AI log tail ---"; tail -6 "$LOGDIR/ai_${PKG}.log" 2>/dev/null
echo "--- recordings ---"; ls -lt "$RECORD_DIR"/recD_*.mp4 2>/dev/null | head -3
echo ""
echo "RESULT: $PASS passed, $FAIL failed"
echo "VLC   : rtsp://<BOARD_IP>:$PORT$MOUNT"
echo "Stop  : STATE_ROOT=$STATE_ROOT sh $SCRIPT_DIR/stop_rtsp_record_ai.sh"

if [ "$FAIL" -ne 0 ]; then
  echo ""
  echo "--- hints ---"
  echo " * overlay FAIL      -> test_mempart -m 4 -s 0x04000000 -S (BEFORE encoders)"
  echo " * first IDR FAIL    -> try --video-stream-id 0 --video-format h265"
  echo " * AI process FAIL   -> check $LOGDIR/ai_${PKG}.log"
  echo " * port FAIL         -> check $LOGDIR/loop_${PORT}.log"
fi

#!/bin/sh
# ============================================================
# CV75 dual-lane: 4K main->1080p (canvas0) + 1080p (canvas1)
#   video + 2x RTSP + 2x loop recording + 2x AI
#
# Usage:
#   sh run_dual_all.sh [PKG] [PORT_CAM0] [PORT_CAM1]
# Defaults: PKG=yolo26s_det_det  ports 8558 / 8559
#
# Env overrides:
#   AI_EXAMPLES_ROOT=<dir>  automatically derived from this script
#   BOARD_ROOT=<dir>        board runtime root (default /sdcard/mmcblk0p7)
#   STATE_ROOT=<dir>        logs/recordings (default $BOARD_ROOT/intellix-edgeai-data)
# ============================================================
set -u

PKG=${1:-yolo26s_det_det}
P0=${2:-8558}
P1=${3:-8559}

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-${SUITE:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}}
BOARD_ROOT=${BOARD_ROOT:-${ROOT:-/sdcard/mmcblk0p7}}
STATE_ROOT=${STATE_ROOT:-$BOARD_ROOT/intellix-edgeai-data}
BOARD_SUPPORT_ROOT=${BOARD_SUPPORT_ROOT:-$SCRIPT_DIR/board_support}
MS=${MS:-$BOARD_SUPPORT_ROOT/bin/test-venccap-rtsp-loop-record-multilane}
DUAL_LUA=${DUAL_LUA:-$SCRIPT_DIR/dual_1080p_v4.lua}
PKGDIR=$AI_EXAMPLES_ROOT/dual_sensors/$PKG
REC=$STATE_ROOT/recordings/dual
LOGDIR=$STATE_ROOT/logs/dual_${PKG}
H0=$(printf '%04X' "$P0")
H1=$(printf '%04X' "$P1")

mkdir -p "$REC" "$LOGDIR"

echo "============================================================"
echo " CV75 DUAL test: PKG=$PKG"
echo "   canvas0/stream0 -> port $P0 /cam0  (IMX678 4K -> 1080p main)"
echo "   canvas1/stream1 -> port $P1 /cam1  (IMX662 1080p main)"
echo "============================================================"

# ---------- [0/8] preflight ----------
echo "===== [0/8] preflight ====="
PF=0
command -v init.sh >/dev/null 2>&1        || { echo "  [MISS] command init.sh"; PF=1; }
[ -x "$MS" ]                  || { echo "  [MISS] $MS"; PF=1; }
[ -r "$DUAL_LUA" ]            || { echo "  [MISS] $DUAL_LUA"; PF=1; }
[ -d "$PKGDIR" ]              || { echo "  [MISS] $PKGDIR"; PF=1; }
[ -x "$PKGDIR/run_dual.sh" ]  || { echo "  [MISS] $PKGDIR/run_dual.sh"; PF=1; }
[ -x "$PKGDIR/lane0/run.sh" ] || { echo "  [MISS] lane0/run.sh"; PF=1; }
[ -x "$PKGDIR/lane1/run.sh" ] || { echo "  [MISS] lane1/run.sh"; PF=1; }
[ "$PF" -eq 0 ] || { echo "preflight FAILED"; exit 1; }
echo "  preflight OK"

# ---------- [1/8] cleanup ----------
echo "===== [1/8] cleanup ====="
pkill -9 -f "/bin/yolo"                      2>/dev/null
pkill -9 -f test-venccap-rtsp-loop-record    2>/dev/null
pkill -9 -f rtsp_server                      2>/dev/null
pkill -9 -f test_aaa_service                 2>/dev/null
rm -rf "$LOGDIR"/running.lock
sleep 2

# ---------- [2/8] init ----------
echo "===== [2/8] init + sensors ====="
cd "$BOARD_ROOT" || exit 1
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4 2>/dev/null || echo "  WARN imx678"
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0        2>/dev/null || echo "  WARN imx662"

# ---------- [3/8] overlay ----------
echo "===== [3/8] overlay 64MB (-S) ====="
test_encode --idle --nopreview >/dev/null 2>&1
sleep 1
test_mempart -m 4 -f >/dev/null 2>&1
test_mempart -m 4 -s 0x04000000 -S || echo "  WARN overlay alloc failed"
grep IAV_PART_OVERLAY /proc/ambarella/cma

# ---------- [4/8] resource + encoders ----------
echo "===== [4/8] dual resource + 2 encoders ====="
test_encode --resource-cfg "$DUAL_LUA" --enc-mode 0
test_encode -A -h 1920x1080 -b 0 --bitrate 6000000 -e
test_encode -B -h 1920x1080 -b 1 --bitrate 6000000 -e
sleep 2

# ---------- [5/8] 2x RTSP + recording ----------
echo "===== [5/8] start 2 RTSP/recording ====="
rm -f "$REC"/*.mp4
nohup "$MS" --port "$P0" --mount /cam0 --output "$REC/c0" --max-files 6 --max-size-time 10 \
  --video-stream-id 0 --video-format h264 --interpipe-name video_pipe_a --no-audio \
  > "$LOGDIR/loop_cam0.log" 2>&1 &
nohup "$MS" --port "$P1" --mount /cam1 --output "$REC/c1" --max-files 6 --max-size-time 10 \
  --video-stream-id 1 --video-format h264 --interpipe-name video_pipe_b --no-audio \
  > "$LOGDIR/loop_cam1.log" 2>&1 &
sleep 12
grep -h "first IDR" "$LOGDIR"/loop_cam0.log "$LOGDIR"/loop_cam1.log 2>/dev/null

# ---------- [6/8] dual AI ----------
echo "===== [6/8] start dual AI ====="
chmod +x "$PKGDIR/run_dual.sh" "$PKGDIR/lane0/run.sh" "$PKGDIR/lane1/run.sh" \
  "$PKGDIR/lane0/preflight.sh" "$PKGDIR/lane1/preflight.sh" 2>/dev/null
chmod +x "$PKGDIR"/lane0/bin/* "$PKGDIR"/lane1/bin/* 2>/dev/null

LOG_DIR="$LOGDIR" CANVAS0=0 STREAM0=0 CANVAS1=1 STREAM1=1 \
  nohup "$PKGDIR/run_dual.sh" live > "$LOGDIR/run_dual.log" 2>&1 &
sleep 15

# ---------- [7/8] self-check ----------
echo "===== [7/8] self-check ====="
PASS=0; FAIL=0
chk() { if [ "$2" = 0 ]; then echo "  [PASS] $1"; PASS=$((PASS+1)); else echo "  [FAIL] $1"; FAIL=$((FAIL+1)); fi; }

grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null | grep -q 65536 ; chk "overlay 64MB" $?
ps | grep test_aaa | grep -v grep >/dev/null 2>&1 ; chk "AAA running" $?
[ "$(ps | grep -c "test-venccap-rtsp-loop-record")" -ge 2 ] 2>/dev/null ; chk "2 recording procs" $?
grep -q "first IDR" "$LOGDIR/loop_cam0.log" 2>/dev/null ; chk "cam0 first IDR" $?
grep -q "first IDR" "$LOGDIR/loop_cam1.log" 2>/dev/null ; chk "cam1 first IDR" $?
[ "$(ps | grep -c "/bin/yolo")" -ge 2 ] 2>/dev/null ; chk "2 AI procs" $?
grep -q "frame=canvas_" "$LOGDIR/lane0.log" 2>/dev/null ; chk "lane0 processing" $?
grep -q "frame=canvas_" "$LOGDIR/lane1.log" 2>/dev/null ; chk "lane1 processing" $?
grep -q ":${H0}" /proc/net/tcp 2>/dev/null ; chk "port $P0 listening" $?
grep -q ":${H1}" /proc/net/tcp 2>/dev/null ; chk "port $P1 listening" $?
ls "$REC"/*.mp4 >/dev/null 2>&1 ; chk "recording files" $?

echo ""
echo "--- overlay ---"; grep IAV_PART_OVERLAY /proc/ambarella/cma 2>/dev/null
echo "--- processes ---"; ps | grep -E "/bin/yolo|test-venccap|test_aaa" | grep -v grep
echo "--- lane0 tail ---"; tail -4 "$LOGDIR/lane0.log" 2>/dev/null
echo "--- lane1 tail ---"; tail -4 "$LOGDIR/lane1.log" 2>/dev/null
echo "--- recordings ---"; ls -lt "$REC"/*.mp4 2>/dev/null | head -4
echo ""
echo "RESULT: $PASS passed, $FAIL failed"
echo "VLC cam0: rtsp://<BOARD_IP>:$P0/cam0"
echo "VLC cam1: rtsp://<BOARD_IP>:$P1/cam1"
echo "Stop   : STATE_ROOT=$STATE_ROOT sh $SCRIPT_DIR/stop_dual_all.sh"

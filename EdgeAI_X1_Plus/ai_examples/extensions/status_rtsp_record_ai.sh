#!/bin/sh
# Read-only status report (changes nothing).
BOARD_ROOT=${BOARD_ROOT:-${ROOT:-/sdcard/mmcblk0p7}}
STATE_ROOT=${STATE_ROOT:-$BOARD_ROOT/intellix-edgeai-data}
LOGDIR=$STATE_ROOT/logs
RECORD_DIR=$STATE_ROOT/recordings/single

echo "=== overlay partition ==="
grep IAV_PART_OVERLAY /proc/ambarella/cma
echo "=== processes ==="
ps | grep -E "test_encode|test_aaa|yolo26|yolov8|test-venccap" | grep -v grep
echo "=== RTSP port 8558 (0x216E) ==="
grep ":216E" /proc/net/tcp
echo "=== recordings ==="
ls -lt "$RECORD_DIR"/recD_*.mp4 2>/dev/null | head -3
echo "=== latest AI log tail ==="
ls -t "$LOGDIR"/ai_*.log 2>/dev/null | head -1 | xargs -r tail -6

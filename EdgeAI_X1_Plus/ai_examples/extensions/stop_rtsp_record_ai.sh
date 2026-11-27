#!/bin/sh
# Stop AI and RTSP/recording, then list recordings.
# SIGINT is sent first so that mp4 trailers (moov) are written correctly.
BOARD_ROOT=${BOARD_ROOT:-${ROOT:-/sdcard/mmcblk0p7}}
STATE_ROOT=${STATE_ROOT:-$BOARD_ROOT/intellix-edgeai-data}
RECORD_DIR=$STATE_ROOT/recordings/single

echo "===== stopping ====="
pkill -INT -f test-venccap-rtsp-loop-record 2>/dev/null
sleep 3
pkill -9 -f "/bin/yolo" 2>/dev/null
pkill -9 -f "/bin/face" 2>/dev/null
sleep 1

echo "--- processes (should be empty) ---"
ps | grep -E "yolo26|yolov8|test-venccap" | grep -v grep
echo "--- recordings ---"
ls -lt "$RECORD_DIR"/recD_*.mp4 2>/dev/null | head -5

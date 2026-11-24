#!/bin/sh
# Stop AI and RTSP/recording, then list recordings.
# SIGINT is sent first so that mp4 trailers (moov) are written correctly.
SUITE=/sdcard/mmcblk0p7/suite_test

echo "===== stopping ====="
pkill -INT -f test-venccap-rtsp-loop-record 2>/dev/null
sleep 3
pkill -9 -f "/bin/yolo" 2>/dev/null
pkill -9 -f "/bin/face" 2>/dev/null
sleep 1

echo "--- processes (should be empty) ---"
ps | grep -E "yolo26|yolov8|test-venccap" | grep -v grep
echo "--- recordings ---"
ls -lt "$SUITE"/recD_*.mp4 2>/dev/null | head -5

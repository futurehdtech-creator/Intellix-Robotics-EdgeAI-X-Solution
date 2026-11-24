#!/bin/sh
# Read-only status report (changes nothing).
SUITE=/sdcard/mmcblk0p7/suite_test

echo "=== overlay partition ==="
grep IAV_PART_OVERLAY /proc/ambarella/cma
echo "=== processes ==="
ps | grep -E "test_encode|test_aaa|yolo26|yolov8|test-venccap" | grep -v grep
echo "=== RTSP port 8558 (0x216E) ==="
grep ":216E" /proc/net/tcp
echo "=== recordings ==="
ls -lt "$SUITE"/recD_*.mp4 2>/dev/null | head -3
echo "=== latest AI log tail ==="
ls -t "$SUITE"/logs/ai_*.log 2>/dev/null | head -1 | xargs -r tail -6

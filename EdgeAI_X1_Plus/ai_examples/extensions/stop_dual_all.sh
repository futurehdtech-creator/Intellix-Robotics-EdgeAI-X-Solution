#!/bin/sh
# Stop dual-lane AI + RTSP/recording, list recordings.
BOARD_ROOT=${BOARD_ROOT:-${ROOT:-/sdcard/mmcblk0p7}}
STATE_ROOT=${STATE_ROOT:-$BOARD_ROOT/intellix-edgeai-data}
REC=$STATE_ROOT/recordings/dual

echo "===== stopping ====="
pkill -INT -f test-venccap-rtsp-loop-record 2>/dev/null
sleep 3
pkill -9 -f "/bin/yolo" 2>/dev/null
pkill -9 -f test-venccap-rtsp-loop-record 2>/dev/null
sleep 1

echo "--- processes (should be empty) ---"
ps | grep -E "/bin/yolo|test-venccap" | grep -v grep
echo "--- recordings ---"
ls -lt "$REC"/*.mp4 2>/dev/null | head -6

echo ""
echo "提示：如需长期保留双路录像，请先复制到 saved/ 目录。"
echo "  TS=\$(date +%Y%m%d_%H%M%S)"
echo "  mkdir -p \"$STATE_ROOT/saved/dual_\$TS\""
echo "  cp \"$REC\"/*.mp4 \"$STATE_ROOT/saved/dual_\$TS/\""

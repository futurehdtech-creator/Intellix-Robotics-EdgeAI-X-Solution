#!/bin/sh
# Stop dual-lane AI + RTSP/recording, list recordings.
SUITE=${SUITE:-/sdcard/mmcblk0p7/suite_test}
REC=$SUITE/recDual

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
echo "提示: 双路录制需串行保存, 可先 cp 到 saved/"
echo "  TS=\$(date +%Y%m%d_%H%M%S); mkdir -p $SUITE/saved/dual_\$TS;"
echo "  cp $REC/*.mp4 $SUITE/saved/dual_\$TS/"

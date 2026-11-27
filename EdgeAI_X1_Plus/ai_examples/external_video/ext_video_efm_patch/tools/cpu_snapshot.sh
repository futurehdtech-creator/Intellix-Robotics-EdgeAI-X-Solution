#!/bin/sh
# Read-only process/thread snapshot. No cmdline/environ or video reconfiguration.
set -eu
PID=${1:-}
case "$PID" in ''|*[!0-9]*) echo 'Usage: sh tools/cpu_snapshot.sh APPLICATION_PID' >&2; exit 2;; esac
[ -d "/proc/$PID/task" ] || { echo 'Process not running' >&2; exit 2; }
echo "CPU_SNAPSHOT pid=$PID"
date -u
for f in /proc/uptime /proc/stat /sys/devices/system/cpu/online; do
  [ -r "$f" ] || continue
  echo "FILE $f"
  cat "$f"
done
for f in /sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq /sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_governor; do
  [ -r "$f" ] || continue
  echo "FILE $f"
  cat "$f"
done
echo "PROCESS_STATUS"
awk '/^(Name|State|Pid|Threads|VmRSS|VmHWM|Cpus_allowed_list|Mems_allowed_list):/' "/proc/$PID/status" 2>/dev/null || true
echo "PROCESS_CGROUP"
cat "/proc/$PID/cgroup" 2>/dev/null || true
for task in "/proc/$PID"/task/*; do
  [ -r "$task/stat" ] || continue
  echo "THREAD ${task##*/}"
  awk '/^(Name|State|Pid|Cpus_allowed_list):/' "$task/status" 2>/dev/null || true
  cat "$task/stat" 2>/dev/null || true
done

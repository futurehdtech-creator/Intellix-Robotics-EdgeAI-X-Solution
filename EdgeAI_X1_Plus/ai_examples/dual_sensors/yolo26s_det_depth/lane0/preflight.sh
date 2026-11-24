#!/bin/sh
set -eu
MODE=${1:-live}
[ "$(uname -m)" = aarch64 ] || { echo 'ERROR: requires AArch64 CV75 board.' >&2; exit 1; }
[ -r /proc/device-tree/compatible ] || { echo 'ERROR: missing device tree; cannot confirm CV75.' >&2; exit 1; }
COMPAT=$(tr '\000' ' ' < /proc/device-tree/compatible)
case "$COMPAT" in *cv75*|*cv7s*) ;; *) echo "ERROR: not CV75: $COMPAT. Never substitute CV72/CV7 models." >&2; exit 1 ;; esac
if command -v getconf >/dev/null 2>&1; then
  LIBC=$(getconf GNU_LIBC_VERSION 2>/dev/null || true)
  if [ -n "$LIBC" ] && ! echo "$LIBC" | awk '{split($2,v,"."); exit !((v[1]>2)||(v[1]==2 && v[2]>=38))}'; then
    echo "ERROR: this GCC14 runtime requires glibc >=2.38; board reports $LIBC. Rebuild with matching CV75 SDK/sysroot; do NOT replace board libc." >&2
    exit 1
  fi
fi
[ -c /dev/cavalry ] || { echo 'ERROR: missing /dev/cavalry.' >&2; exit 1; }
case "$MODE" in live|probe) [ -c /dev/iav ] || { echo 'ERROR: missing /dev/iav.' >&2; exit 1; } ;; esac
echo 'CV75 target/device preflight passed. IAV must already be PREVIEW/ENCODING for live.' >&2

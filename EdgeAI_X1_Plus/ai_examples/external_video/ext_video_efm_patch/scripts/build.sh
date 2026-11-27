#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${SDK_ROOT:-${SDK:-}}
TC=${TOOLCHAIN_PREFIX:-${TC:-}}
[ -n "$SDK" ] || { echo 'Set SDK_ROOT (or legacy SDK) to the Ambarella SDK root.' >&2; exit 2; }
[ -n "$TC" ] || { echo 'Set TOOLCHAIN_PREFIX (or legacy TC), for example /path/to/aarch64-linux-gnu-.' >&2; exit 2; }
REPO=${BASELINE_REPO:-$(cd "$ROOT/../../.." && pwd)}
EA=$SDK/packages/eazyai
SYS=$SDK/out/amba_out/cv72_gage/sysroot
GS=$SDK/out/global-sysroot/cortex-a76
INC=(-I"$EA/inc" -I"$EA/io/inc" -I"$EA/inference/inc" -I"$EA/postprocess/inc" -I"$SYS/usr/include"
 -I"$SYS/usr/include/generic-header" -I"$SYS/usr/include/ambvideo-header" -I"$SYS/usr/include/board" -I"$SYS/usr/include/libiav-efm"
 -I"$GS/usr/include/gstreamer-1.0" -I"$GS/usr/include/glib-2.0" -I"$GS/usr/lib64/glib-2.0/include")
mkdir -p "$ROOT/build/validation"
for chip in ${TARGETS:-cv72 cv75}; do
 case "$chip" in
 cv72) RT=$REPO/deploy/yolo26s_416x416_cv72_cv75_bytetrack/08_board_packages/cv72_yolo26s_416x416/runtime_2.5.4;;
 cv75) RT=$REPO/deploy/deploy_cv75/build/runtime;;
 *) echo "Unsupported target: $chip" >&2; exit 2;;
 esac
 if [ -d "$ROOT/runtime" ]; then RT=$ROOT/runtime; fi
 mkdir -p "$ROOT/build/$chip"
 "${TC}g++" -std=c++17 -O2 -g -Wall -Wextra -Werror -march=armv8-a -DTARGET_CHIP=\"$chip\" "${INC[@]}" "$ROOT/source/main.cpp" \
  "$RT/libeazyai.so.0" "$RT/libeazyai_postprocess.so.0" "$SYS/usr/lib/libiav_efm.so" \
  "$GS/usr/lib64/libgstapp-1.0.so" "$GS/usr/lib64/libgstvideo-1.0.so" "$GS/usr/lib64/libgstbase-1.0.so" \
  "$GS/usr/lib64/libgstreamer-1.0.so" "$GS/usr/lib64/libgobject-2.0.so" "$GS/usr/lib64/libglib-2.0.so" \
  -Wl,--allow-shlib-undefined -Wl,-rpath-link,"$RT" -Wl,-rpath,'$ORIGIN/../runtime' -lpthread -ldl -lm -o "$ROOT/build/$chip/ext_video_efm"
 "${TC}g++" -std=c++17 -O2 -Wall -Wextra -Werror -march=armv8-a "${INC[@]}" "$ROOT/source/probe_efm.cpp" -o "$ROOT/build/$chip/probe_efm"
 "${TC}strip" --strip-unneeded "$ROOT/build/$chip/probe_efm"
 "${TC}strip" --strip-unneeded "$ROOT/build/$chip/ext_video_efm"
 python3 - "$ROOT" "$chip" <<'PYBUILD'
import hashlib,json,sys
from pathlib import Path
root=Path(sys.argv[1]);chip=sys.argv[2]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files={str(p.relative_to(root)):sha(p) for p in sorted((root/'source').glob('*')) if p.is_file()}
report={'target':chip,'application_sha256':sha(root/'build'/chip/'ext_video_efm'),'source_hashes':files,'compiler_flags':'-std=c++17 -O2 -march=armv8-a -Wall -Wextra -Werror','board_tested':False,'probe_sha256':sha(root/'build'/chip/'probe_efm')}
(root/'build/validation'/('build_'+chip+'.json')).write_text(json.dumps(report,indent=2)+'\n')
PYBUILD
 echo "Built $chip: ARMv8-A application; target GStreamer/plugins and board EFM validation required"
done

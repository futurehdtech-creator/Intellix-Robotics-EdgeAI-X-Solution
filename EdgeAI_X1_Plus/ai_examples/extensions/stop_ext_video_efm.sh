#!/bin/sh
# Compatibility entry. Prefer external_video/stop_external_video_efm.sh.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}
exec "$AI_EXAMPLES_ROOT/external_video/stop_external_video_efm.sh" "$@"

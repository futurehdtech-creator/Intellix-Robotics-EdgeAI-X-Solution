#!/bin/sh
# Compatibility entry. Prefer external_video/prepare_external_video_efm_imx678.sh.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
AI_EXAMPLES_ROOT=${AI_EXAMPLES_ROOT:-$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)}
exec "$AI_EXAMPLES_ROOT/external_video/prepare_external_video_efm_imx678.sh" "$@"

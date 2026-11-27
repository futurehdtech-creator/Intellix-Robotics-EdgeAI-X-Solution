#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BOARD_SUPPORT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
RESOURCE_CFG=${RESOURCE_CFG:-$BOARD_SUPPORT_ROOT/resources/cv75_vin0_1_4k_linear_no_vout.lua}

[ -r "$RESOURCE_CFG" ] || { echo "ERROR: missing resource config: $RESOURCE_CFG" >&2; exit 2; }

init.sh --na
test_aaa_service -a &
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0

test_encode --resource-cfg "$RESOURCE_CFG"


rtsp_server &

test_encode -B -h 1080p -b 1 -e
test_encode -A -H 3840x2160 -e

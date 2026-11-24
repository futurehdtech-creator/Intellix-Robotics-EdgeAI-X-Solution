#!/bin/sh

init.sh --na
test_aaa_service -a&
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0

test_encode --resource-cfg /sdcard/mmcblk0p7/suite_test/board_support/resources/cv75_vin0_1_4k_linear_no_vout.lua


rtsp_server &

test_encode -B -h 1080p -b 1 -e
test_encode -A -H 3840x2160 -e

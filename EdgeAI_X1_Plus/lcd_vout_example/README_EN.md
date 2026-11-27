The `vin_fb0` directory contains a prebuilt binary that can be copied directly to the board and used.

You can also build it yourself with the included Makefile.

For LCD and sensor connections, refer to Chapter 5 of the Quick Start Guide.

The basic test sequence is:

Initialize the LCD → Verify the LCD → Start IMX678 → Run `vin_fb0`

### Step 1: Initialize the LCD

modprobe lcd_jinghong

init.sh --na

test_encode --idle --noprev   --vout-cfg /usr/share/ambarella/lua_scripts/vout0_dsi_800x1280.lua   --vout-possible-map 0x1

modprobe -r ambarella_fb
modprobe ambarella_fb resolution=800x1280

### Step 2: Verify the LCD Independently

test_osd -p /dev/fb0 &

If the screen displays the OSD test image, the following components are generally working correctly:

- Jinghong LCD driver;
- MIPI DSI output;
- LCD power and backlight;
- 800×1280 timing;
- `/dev/fb0`.

You must stop `test_osd` after completing the LCD test:

killall test_osd 2>/dev/null

Otherwise, `test_osd` and `vin_fb0` will write to `/dev/fb0` at the same time, which may cause flickering, image overlap, or a corrupted display.

### Step 3: Start IMX678

When IMX678 is connected to VIN0 using four lanes, run the following commands as appropriate for the actual connection:

modprobe imx678_mipi vinc_id=0 bus_id=3 lane=4 addr=0x1a

init.sh --na

test_aaa_service -a &

test_encode   --resource-cfg /usr/share/ambarella/lua_scripts/cv75_vin0_4k_linear_no_vout.lua   --app-img-profile 0

test_encode -A -h 3840x2160 -e

### Step 4: Display on the LCD

./vin_fb0 -c 0 -f /dev/fb0 -v

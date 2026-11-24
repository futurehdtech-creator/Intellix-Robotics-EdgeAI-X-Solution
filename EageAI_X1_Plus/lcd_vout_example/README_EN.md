# IMX678 LCD Display Example

The `vin_fb0` directory contains a precompiled binary that can be uploaded directly to the board.

You can also compile it yourself using the provided Makefile.

For LCD and sensor connections, refer to Chapter 5 of the *iOnevision X1 Plus Quick Start Manual*.

The basic test process is:

```text
Initialize LCD -> Verify LCD -> Start IMX678 -> Run vin_fb0
```

## 1. Initialize the LCD

```sh
modprobe lcd_jinghong

init.sh --na

test_encode --idle --noprev \
--vout-cfg /usr/share/ambarella/lua_scripts/vout0_dsi_800x1280.lua \
--vout-possible-map 0x1

modprobe -r ambarella_fb
modprobe ambarella_fb resolution=800x1280
```

## 2. Verify the LCD Independently

```sh
test_osd -p /dev/fb0 &
```

If the screen shows the OSD test image, the following components are generally working:

- Jinghong LCD driver
- MIPI DSI output
- LCD power and backlight
- 800x1280 timing
- `/dev/fb0`

After completing the LCD test, stop `test_osd`:

```sh
killall test_osd 2>/dev/null
```

Otherwise, `test_osd` and `vin_fb0` will write to `/dev/fb0` simultaneously and may cause flickering, image overlap, or display corruption.

## 3. Start IMX678

For IMX678 connected to VIN0 with 4 lanes:

```sh
modprobe imx678_mipi vinc_id=0 bus_id=3 lane=4 addr=0x1a

init.sh --na

test_aaa_service -a &

test_encode \
    --resource-cfg /usr/share/ambarella/lua_scripts/cv75_vin0_4k_linear_no_vout.lua \
    --app-img-profile 0

test_encode -A -h 3840x2160 -e
```

## 4. Display the Image on the LCD

```sh
./vin_fb0 -c 0 -f /dev/fb0 -v
```

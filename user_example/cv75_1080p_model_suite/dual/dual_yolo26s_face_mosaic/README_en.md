# dual_yolo26s_face_mosaic Dual YOLO26s face mosaic

## 1 Overview

This model detects faces, applies mosaic to the NV12 image and re-encodes the processed image through EFM. One dual-lane process handles both sensors.

Face cases require the dedicated EFM procedure and cannot use the ordinary single- or dual-lane launcher.

## 2 Deployment and first-time permissions

Extract the complete suite to `/sdcard/mmcblk0p7/suite_test`. Verify the model directory first:

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/dual/dual_yolo26s_face_mosaic
```

After the first extraction or after replacing files, run:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find dual/dual_yolo26s_face_mosaic -type f -name "*.sh" -exec chmod +x {} \;
chmod +x dual/dual_yolo26s_face_mosaic/bin/*
```

## 3 Initialize and start

Run the following steps in order. Reboot the board first:

```sh
sync && reboot
```

After the board finishes booting, reconnect from the PC:

```sh
ssh root@10.0.0.2
```

Initialize both sensors:

```sh
cd /sdcard/mmcblk0p7
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0
```

Allocate 64 MB OVERLAY and 32 MB USR memory, then verify the partitions:

```sh
test_encode --idle --nopreview
sleep 1
test_mempart -m 4 -f ; test_mempart -m 4 -s 0x04000000 -S
test_mempart -m 2 -s 0x02000000
grep -E "IAV_PART_(OVERLAY|USR)" /proc/ambarella/cma
```

Expected: OVERLAY is 65536 KB and USR is 32768 KB.

Take over the EFM resource and start the application:

```sh
cd /sdcard/mmcblk0p7/suite_test/dual/dual_yolo26s_face_mosaic
RESOURCE_CFG=/sdcard/mmcblk0p7/suite_test/extensions/dual_face_efm.lua ./prepare_video.sh --takeover
nohup env OUTPUT_DIR=/sdcard/mmcblk0p7/suite_test/ai_out ./run_dual.sh live > /sdcard/mmcblk0p7/suite_test/logs/dual_face.log 2>&1 &
sleep 20
grep -E "SOURCE|LIVE" /sdcard/mmcblk0p7/suite_test/logs/dual_face.log | tail -8
```

Expected: EFM streams 0/1 are 1920x1080; SOURCE shows manual_feed=1; LIVE frames increase and face counts are reported.

Start the board RTSP service:

```sh
rtsp_server &
sleep 3
```

## 4 View the result

Method 1: start VLC from Windows Command Prompt:

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2/stream1"
```

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

Method 2: in VLC, select **Media > Open Network Stream** and open the RTSP URL(s) above.

Expected result: normal video with mosaic over detected faces.

## 5 Windows preparation: install FFmpeg (first use only)

EFM face streams are recorded with FFmpeg on the Windows PC. If PowerShell reports that `ffmpeg` is not recognized, FFmpeg is not installed or its directory is not in PATH.

Run in Windows PowerShell:

```powershell
winget install --id Gyan.FFmpeg --exact
```

After installation, close PowerShell, open a new window, and verify:

```powershell
ffmpeg -version
```

If `winget` is unavailable, obtain a Windows build from the [official FFmpeg download page](https://ffmpeg.org/download.html). Add the extracted `bin` directory containing `ffmpeg.exe` to PATH, or invoke `ffmpeg.exe` by its full path.

> Install FFmpeg only once on the Windows PC. Do not install it on the CV75 board.

## 6 Recording

Confirm that VLC can open the RTSP stream before recording. Create the output directory first:

```powershell
New-Item -ItemType Directory -Force "F:\ionevision\records"
```

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream1" -c copy -t 60 "F:\ionevision\records\face_dual_cam0.mp4"
```

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream2" -c copy -t 60 "F:\ionevision\records\face_dual_cam1.mp4"
```

- Write the URL as `rtsp://`, not `rtsp\://`.
- Do not append a backslash after the output file name.
- `-t 60` records for 60 seconds and may be changed.
- `-c copy` saves the encoded RTSP stream without re-encoding it on the PC.
- To record both streams at the same time, run the two commands in separate PowerShell windows.

## 7 Stop

```sh
pkill -9 -f face_mask
pkill -9 -f rtsp_server
```

## 8 Technical notes

- EFM modifies and re-encodes processed images and cannot be mixed with the ordinary OSD video path.
- The same encoder stream cannot be occupied by multiple EFM feeders.
- Face size, angle, occlusion, motion blur and lighting affect mosaic coverage.
- Mosaic is not an absolute or irreversible anonymity guarantee.

## 9 Troubleshooting

- No video: verify EFM takeover and the rtsp_server process.
- Video without mosaic: inspect the face log and confirm frames/faces are updating.
- Resource allocation failure: stop old AI/EFM processes and restart the board as described in this document.

## 10 Related files

- `extensions/dual_face_efm.lua`: dual EFM video resource.
- `rtsp_server`: RTSP service provided by the board image.

For board connection, networking and SSH login, see Chapters 2 and 3 of the iOnevision X1 Plus Quick Start Guide.

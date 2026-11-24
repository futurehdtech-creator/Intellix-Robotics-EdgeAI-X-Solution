# iOnevision X1 Plus User Examples

This directory provides the model function test suite for the iOnevision X1 Plus (CV75) board and an example for outputting the IMX678 sensor image to an LCD.

## 1. Included Files

| File or Directory | Description |
|---|---|
| `cv75_1080p_model_suite.tar.gz` | CV75 1080p model test suite, including single-model and dual-model examples, runtime scripts, video resources, RTSP programs, and recording programs. |
| `lcd_vout_example/` | Example for quickly displaying the IMX678 sensor image on an LCD. |
| `README.md` | Chinese documentation. |
| `README_EN.md` | English documentation. |

## 2. Default Board Information

- Board IP: `10.0.0.2`
- Username: `root`
- Password: none
- Fixed model suite deployment directory: `/sdcard/mmcblk0p7/suite_test`

For board connection, network configuration, and SSH login procedures, refer to Chapters 2 and 3 of the *iOnevision X1 Plus Quick Start Manual*.

## 3. Deploy the Model Test Suite

### 3.1 Upload the Archive

In Windows PowerShell, enter this directory and run:

```powershell
scp "cv75_1080p_model_suite.tar.gz" root@10.0.0.2:/sdcard/mmcblk0p7/
```

### 3.2 Log In and Check Existing Directories

```sh
ssh root@10.0.0.2
cd /sdcard/mmcblk0p7
ls -ld suite_test cv75_1080p_model_suite 2>/dev/null
```

If `suite_test` already exists, verify that its models, logs, and recordings need to be preserved. Do not overwrite the existing directory directly.

### 3.3 Extract and Set the Fixed Directory Name

After confirming that there is no existing directory that must be retained, run:

```sh
cd /sdcard/mmcblk0p7
tar -xzf cv75_1080p_model_suite.tar.gz
mv cv75_1080p_model_suite suite_test
```

The top-level directory inside the archive is `cv75_1080p_model_suite`, but the suite scripts use the fixed path:

```text
/sdcard/mmcblk0p7/suite_test
```

Rename the directory after extraction. Do not create a nested directory such as:

```text
/sdcard/mmcblk0p7/suite_test/cv75_1080p_model_suite/
```

The correct directory structure is:

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
/sdcard/mmcblk0p7/suite_test/README_en.md
/sdcard/mmcblk0p7/suite_test/single/
/sdcard/mmcblk0p7/suite_test/dual/
/sdcard/mmcblk0p7/suite_test/extensions/
/sdcard/mmcblk0p7/suite_test/board_support/
```

Verify the directory with:

```sh
test -f /sdcard/mmcblk0p7/suite_test/README_zh.md && echo "suite_test deployment OK"
```

### 3.4 Set Execution Permissions

Run this after extraction or whenever scripts and executable programs are replaced:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find single dual -type f -name "*.sh" -exec chmod +x {} \;
```

After confirming that the suite is complete and the board archive is no longer needed, you may remove the archive to free space:

```sh
rm /sdcard/mmcblk0p7/cv75_1080p_model_suite.tar.gz
```

## 4. Model Test Suite Overview

The model test suite contains:

| Directory | Content |
|---|---|
| `single/` | Eight single-stream model examples. |
| `dual/` | Seven dual-stream model examples. |
| `extensions/` | Start, stop, status, RTSP, and recording orchestration scripts for single-stream and dual-stream models. |
| `board_support/` | Board-side video startup scripts, Lua resources, RTSP and loop-recording programs, and reference source code. |
| `build_reference/` | Build reference materials. |

Supported functions include object detection and tracking, human pose estimation, instance segmentation, relative depth estimation, and face mosaic processing.

After deployment, start with:

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
```

The English documentation is:

```text
/sdcard/mmcblk0p7/suite_test/README_en.md
```

Each model directory also provides `README_zh.md` and `README_en.md`. Startup, viewing, recording, stopping, and model-specific precautions are described in the corresponding model directory.

## 5. IMX678 LCD Display Example

`lcd_vout_example/` provides a quick example for displaying the IMX678 sensor image on an LCD.

It includes:

- A compiled `vin_fb0` program that can be uploaded to the board directly;
- The `vin_fb0` source code;
- A Makefile for recompiling with the provided cross-compilation toolchain.

Refer to Chapter 5 of the *iOnevision X1 Plus Quick Start Manual* for LCD and sensor hardware connections.

For initialization, LCD verification, IMX678 startup, and image display procedures, read:

```text
lcd_vout_example/README_EN.md
```

## 6. Notes

- The model test suite must be deployed at `/sdcard/mmcblk0p7/suite_test`.
- Stop the current model before switching models. Standard dual-stream and EFM face models may require restarting the board according to their README files.
- Standard video paths, EFM face paths, and the LCD display example use board video resources. Test them separately and do not run them concurrently.
- Use the suite and corresponding model README files for actual startup parameters and RTSP addresses.
- Do not overwrite or remove an existing board-side `suite_test` directory until you confirm that its data is no longer needed.

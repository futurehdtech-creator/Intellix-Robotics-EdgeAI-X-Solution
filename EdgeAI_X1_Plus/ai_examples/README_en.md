# EdgeAI X1 Plus AI Examples

## 1. Overview

The EdgeAI X1 Plus AI examples are maintained by iOnevision and provide AI model examples, prebuilt runtime programs, video-pipeline scripts, and board-support files for the EdgeAI X1 Plus development board.

The main supported functions are:

- Single-camera AI inference;
- Dual-camera AI inference;
- Capturing live video with board cameras and analyzing it with AI;
- Analyzing MP4 video files stored on the board;
- Analyzing live video sent by a network camera or computer;
- Streaming video with AI inference results over the network in real time;
- Segmented loop recording of video with AI results on the board;
- Starting, stopping, and checking the status of video pipelines.

These examples are intended mainly for feature evaluation, model validation, and application reference.

Running the existing model examples does not require a model-compilation SDK on the computer. Model conversion, program recompilation, and secondary development require a development environment and SDK that match EdgeAI X1 Plus.

---

## 2. Repository Location

After cloning the complete repository, this directory is located at:

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples
```

For example, if the complete repository is cloned on the board at:

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

this directory is:

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
```

Set the environment variable as follows:

```sh
AI_EXAMPLES_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

If only `ai_examples` is copied elsewhere on the board, set `AI_EXAMPLES_ROOT` to its actual copied path.

The main scripts locate related models and resources relative to their own locations, so the repository does not have to be placed in a fixed directory.

---

## 3. Directory Description

| Directory | Description |
| :--- | :--- |
| `single_sensor/` | Eight single-camera AI models |
| `dual_sensors/` | Seven dual-camera AI model combinations |
| `extensions/` | Startup, stop, status, RTSP output, and recording-control scripts for single-camera, dual-camera, and video pipelines |
| `extensions/board_support/` | Board video-initialization scripts, Lua resources, RTSP/recording programs, and reference source code |
| `external_video/` | MP4 and RTSP video decoding, AI inference, and EFM output functions |

See the README in each directory for detailed instructions.

---

## 4. Initial Preparation

### 4.1 Set the Examples Directory

Set `AI_EXAMPLES_ROOT` to the actual `ai_examples` path:

```sh
AI_EXAMPLES_ROOT=<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

For example:

```sh
AI_EXAMPLES_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

### 4.2 Set the Runtime Data Directory

Store logs, recordings, and temporary output in a separate directory:

```sh
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data
export STATE_ROOT
```

A separate runtime directory prevents logs and recordings from being mixed with program files and makes cleanup and backup easier.

### 4.3 Set Execute Permissions

After the first clone, copy, extraction, or file replacement, run:

```sh
find "$AI_EXAMPLES_ROOT" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT" \
  -type f \
  -path '*/bin/*' \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT" \
  -type f \
  -path '*/tools/*' \
  -exec chmod 755 {} +
```

### 4.4 Check Storage Space

Before running models and recording, check the partition containing the data directory:

```sh
mkdir -p "$STATE_ROOT"
df -h "$STATE_ROOT"
```

Recordings and external-video results can continuously consume storage. Make sure that the target partition has sufficient capacity.

---

## 5. Basic Workflow

Use this directory in the following order:

1. Clone or copy the complete repository to the development board;
2. Set `AI_EXAMPLES_ROOT`;
3. Set `STATE_ROOT`;
4. Set execute permissions on scripts and programs;
5. Select a single-camera, dual-camera, or external-video function;
6. Read `README_en.md` in the corresponding model or function directory;
7. Start the function according to that README;
8. View results with VLC or another RTSP-compatible player;
9. Run the corresponding stop script after testing;
10. Stop recording before copying or saving MP4 files.

Refer to the README in the corresponding model directory for startup arguments, RTSP URLs, recording locations, and troubleshooting.

---

## 6. Runtime Data

The following data may be generated at runtime:

- AI runtime logs;
- Video-pipeline logs;
- Model output;
- Single-camera recordings;
- Dual-camera recordings;
- External-video processing results;
- Temporary runtime state.

This data is not part of the model program itself.

Single-camera, dual-camera, and external-video scripts support `STATE_ROOT` for selecting the runtime data directory. Some external-video functions also support `--out-dir` for selecting a separate output directory.

Recommended setting:

```sh
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data
export STATE_ROOT
```

See the corresponding model or function README for directory structures and file names.

Before copying recordings from the board, run the corresponding stop script so that the final MP4 file is finalized.

---

## 7. Recommendations

- Set execute permissions on scripts and programs before the first run;
- Confirm that the board has sufficient storage before running;
- Before using a dual-camera function, confirm that both sensors and cables are connected securely;
- Stop the current video pipeline before switching between single-camera, dual-camera, and external-video functions;
- Do not hot-switch the underlying IAV, EFM, or recording pipeline while the video pipeline is running;
- When switching between models with different video-memory configurations, stop the function and reboot the board;
- Run the corresponding stop script before copying recordings;
- Do not delete models, configuration files, or runtime libraries from model directories;
- Keep shell scripts in LF line-ending format;
- When an error occurs, first consult the logging and troubleshooting sections in the corresponding model directory.

A video stream reaching its specified frame rate does not mean that AI inference reaches the same rate. Different models and dual-camera combinations share compute, memory, and video-processing resources on the board.

---

## 8. Troubleshooting

### Script Cannot Run

Set execute permissions again and confirm that the script uses LF line endings.

### File or Directory Not Found

Check:

```sh
echo "$AI_EXAMPLES_ROOT"
ls -la "$AI_EXAMPLES_ROOT"
```

Confirm that `AI_EXAMPLES_ROOT` points to the actual `ai_examples` directory.

### VLC Cannot Connect

Check:

- The computer and development board can communicate;
- The RTSP URL, port, and path are correct;
- The corresponding video service has started;
- The corresponding logs contain no relevant errors.

### Only One Dual-Camera Feed Is Available

Check:

- Both sensors are connected securely;
- Both recording files continue to grow;
- The lane0 and lane1 logs continue to update.

Stop the current function, reboot the board, and test again.

### MP4 Cannot Be Played

The recording may not have been finalized. Run the corresponding stop script before copying it.

### Insufficient Storage Space

Check:

```sh
df -h
du -sh "$STATE_ROOT"
```

Remove logs, recordings, and test output that are no longer needed, or place `STATE_ROOT` on a larger partition.

---

## 9. Documentation Navigation

### Single-Camera Models

```text
single_sensor/<model-name>/README_en.md
```

### Dual-Camera Models

```text
dual_sensors/<model-combination>/README_en.md
```

### Video-File and Network-Video Analysis

```text
external_video/README_en.md
```

### Extension Control Scripts

```text
extensions/README_en.md
```

### Board-Support Files

```text
extensions/board_support/README_en.md
```

For Chinese documentation, open the corresponding:

```text
README_zh.md
```

For board connection, networking, SSH login, and development-environment information, refer to the device delivery documentation.

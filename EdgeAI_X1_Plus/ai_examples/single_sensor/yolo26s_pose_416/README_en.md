# YOLO26s human pose estimation

## 1. Model description

This example uses the YOLO26s model to perform single-channel human pose estimation on the EdgeAI X1 Plus development board.

The model can output:

- Human body detection frame;
- 17 key points of human body;
- Human skeleton connection;
- Key point confidence.

The human body key points output by the model can be used as input for applications such as action analysis, posture judgment, and fall detection. However, this example itself does not contain complete action recognition or fall judgment business logic.

## 2. Model directory

After the user clones the complete warehouse, this model is located at:

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolo26s_pose_416
```

When ordinary users run the camera example, it is recommended to use:

```text
extensions/run_rtsp_record_ai.sh
```

The unified portal prepares the video link, runs the model, starts RTSP output, and performs loop recording.

## 3. Preparation before operation

### 3.1 Hardware and environmental requirements

Running this example requires:

- EdgeAI X1 Plus development board;
- Correctly connected camera;
- Available board-end storage space;
- A computer that communicates with the board network;
- VLC or other RTSP-enabled player.


### 3.2 Set path

Assume the complete repository is located at:

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

Set on the board:

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolo26s_pose_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT
export AI_EXAMPLES_ROOT
export MODEL_ROOT
export STATE_ROOT
```

If the warehouse is located in another directory, please change`REPOSITORY_ROOT`to the actual path.

Check the model directory:

```sh
test -d "$MODEL_ROOT" && echo "model directory OK"
```

### 3.3 Set execution permissions

Execute after cloning, copying, decompressing or overwriting the file for the first time:

```sh
chmod 755 \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$AI_EXAMPLES_ROOT/extensions/status_rtsp_record_ai.sh" \
  "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```

Set model script permissions:

```sh
find "$MODEL_ROOT" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +
```

Set model program and tool permissions:

```sh
find "$MODEL_ROOT/bin" \
  -type f \
  -exec chmod 755 {} +

find "$MODEL_ROOT/tools" \
  -type f \
  -exec chmod 755 {} +
```

Set board end support program permissions:

```sh
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" \
  -type f \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +
```

## 4. Start the model

If the board has just run a dual-channel model, external video function, face mosaic function or other models with different video memory configurations, it is recommended to stop the original function and restart the board:

```sh
sync
reboot
```

After logging in to the board again, the path variable needs to be reset.

Start human pose estimation:

```sh
AI_EXAMPLES_ROOT="$AI_EXAMPLES_ROOT" \
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  yolo26s_pose_416 \
  1 \
  1 \
  8560 \
  /pose
```

The command will complete:

1. Check necessary documents;
2. Prepare board-side video link;
3. Start YOLO26s human pose estimation;
4. Plot AI results to video footage;
5. Start RTSP video output;
6. Start the board end loop recording;
7. Check model, RTSP and recording status.

After startup is complete, the script should display the check results.

## 5. View AI results

Assume that the board IP is:

```text
10.0.0.2
```

The RTSP address is:

```text
rtsp://10.0.0.2:8560/pose
```

If the board uses a different IP address, replace it with the actual address.

### 5.1 Using the VLC graphical interface

Select in VLC:

```text
Media → Open Network Stream
```

enter:

```text
rtsp://10.0.0.2:8560/pose
```

### 5.2 Using VLC command line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8560/pose"
```

The normal screen should show:

- Human body detection frame;
- 17 key points on the human body;
- Human skeleton wiring.

Model effects may be affected by lighting, distance, occlusion, character size, and motion blur.

## 6. Recording, logging and output

### 6.1 Loop recording

```text
$STATE_ROOT/recordings/single/
```

Video files are usually:

```text
recD_*.mp4
```

By default:

- Each video is approximately 5 seconds long;
- Keep up to 5 paragraphs;
- After the number is exceeded, the earlier recordings will be looped over.

Check the video:

```sh
find "$STATE_ROOT/recordings/single" \
  -type f \
  -name 'recD_*.mp4' \
  -exec ls -lh {} \;
```

Before copying the video, you should stop the model and video recording function.

### 6.2 AI log

```text
$STATE_ROOT/logs/ai_yolo26s_pose_416.log
```

Check:

```sh
tail -100 \
  "$STATE_ROOT/logs/ai_yolo26s_pose_416.log"
```

### 6.3 RTSP and video logs

```text
$STATE_ROOT/logs/loop_8560.log
```

Check:

```sh
tail -100 \
  "$STATE_ROOT/logs/loop_8560.log"
```

### 6.4 AI output

```text
$STATE_ROOT/output/
```

## 7. Stop the model

After the test is completed, execute:

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```
The stop script will try to end the recording program normally so that the last MP4 file can be encapsulated.
Before copying video files or switching to other models, you should execute the stop command first.

## 8. Copy the video to your computer

The following examples assume:

```text
Board IP: 10.0.0.2
Board user: root
STATE_ROOT: /sdcard/mmcblk0p7/intellix-edgeai-data
```

### 8.1 Windows PowerShell

Create a local directory:

```powershell
New-Item `
  -ItemType Directory `
  -Force `
  "E:\edgeai_records\pose"
```

Copy video:

```powershell
scp `
  "root@10.0.0.2:/sdcard/mmcblk0p7/intellix-edgeai-data/recordings/single/recD_*.mp4" `
  "E:\edgeai_records\pose\"
```

If the board IP, user or`STATE_ROOT`is different, please replace it with the actual value.

## 9. Adjustable parameters

Human detection confidence default value:

```text
0.45
```

Default value of human body key point confidence:

```text
0.25
```

If you need to temporarily modify it, you can set it before starting:

```sh
POSE_CONF_THRESHOLD=0.45
KPT_THRESHOLD=0.25

export POSE_CONF_THRESHOLD
export KPT_THRESHOLD
```

Then execute the normal startup command.

Raising the threshold reduces low-confidence results but may miss small, occluded, or unclear bodies.

Lowering the threshold can show more results, but may increase false detections and unstable keypoints.

## 10. Technical description

- The video screen is 1920×1080;
- The model input size is 416×416;
- Video resolution is not equal to model input size;
- The video output frame rate is not equal to the actual AI inference frame rate;
- The model outputs 17 human body key points;
- The model does not directly provide action classification;
- The model does not directly provide fall warning;
- Posture judgment, action recognition and fall detection require additional business logic;
- Model effects are affected by lighting, distance, occlusion and motion blur;
- The actual performance and resource usage are subject to the target board test results.

## 11. FAQ

### 11.1 Script prompts for insufficient permissions

Re-execute the command in "Set Execution Permissions".

examine:

```sh
ls -l \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$MODEL_ROOT/run.sh"
```

### 11.2 Prompt that the model file does not exist

examine:

```sh
ls -lh "$MODEL_ROOT/model/model.bin"
```

Confirm that the complete model directory has been copied to the development board.

### 11.3 Environment pre-check failed

Execute alone:

```sh
"$MODEL_ROOT/preflight.sh" live
```

examine:

```sh
uname -m
ls -l /dev/cavalry /dev/iav
getconf GNU_LIBC_VERSION
```

This model requires an AArch64 CV75 environment and matching board driver.

### 11.4 VLC cannot connect

examine:

- Whether the computer and development board are interconnected;
- Whether the board IP is correct;
- Whether port 8560 is listening;
- Whether the video service process is running;
- Is there an error in`loop_8560.log`.

### 11.5 There is video but no human body key points

examine:

- Whether there is a clear and complete human body in the picture;
- Whether the human body is too small or severely obscured;
- Whether the AI ​​process is still running;
- Whether the AI ​​log is continuously updated;
- Are the Canvas ID and Stream ID correct?
- Whether the confidence level is set too high.

### 11.6 Video files cannot be played

Stop the model first:

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```

Then copy the video file.

### 11.7 Insufficient storage space

examine:

```sh
df -h "$STATE_ROOT"
du -sh "$STATE_ROOT"
```

Clean up logs, recordings, and test output that are no longer needed.

## 12. Related documents

| document | illustrate |
| :--- | :--- |
| `manifest.json` | Model, input and output and running environment information |
| `config/model.env` | Model type and runner configuration |
| `config/video.env` | Camera and EFM configuration |
| `run.sh` | Model running entrance |
| `preflight.sh` | Board environment check |
| `prepare_video.sh` | Video resource preparation |
| `SHA256SUMS.txt` | File integrity check |

Unified video link entrance:

```text
extensions/run_rtsp_record_ai.sh
```

Status check script:

```text
extensions/status_rtsp_record_ai.sh
```

Stop the script:

```text
extensions/stop_rtsp_record_ai.sh
```

Board connection, network settings and SSH login information are subject to the device delivery materials.

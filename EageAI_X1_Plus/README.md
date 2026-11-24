# iOnevision X1 Plus用户示例

本目录提供iOnevision X1 Plus（CV75）板卡的模型功能测试套件，以及IMX678 Sensor画面输出到LCD的示例。

## 1 交付内容

| 文件或目录 | 说明 |
|---|---|
| `cv75_1080p_model_suite.tar.gz` | CV75 1080p模型功能测试套件，包含单路模型、双路模型、运行脚本、视频资源以及RTSP和录像程序。 |
| `lcd_vout_example/` | 将IMX678 Sensor画面快速显示到LCD的示例。 |
| `README.md` | 本说明文档。 |
| `README_EN.md` | 对应的英文说明文档。 |

## 2 默认板卡信息

- 板卡IP：`10.0.0.2`
- 用户名：`root`
- 密码：空
- 模型套件固定部署目录：`/sdcard/mmcblk0p7/suite_test`

板卡连接、网络配置和SSH登录方法，请参考《iOnevision_X1_Plus快速使用手册》第2章和第3章。

## 3 部署模型测试套件

### 3.1 上传压缩包

在Windows PowerShell中进入本目录，然后执行：

```powershell
scp "cv75_1080p_model_suite.tar.gz" root@10.0.0.2:/sdcard/mmcblk0p7/
```

### 3.2 登录板卡并检查旧目录

```sh
ssh root@10.0.0.2
cd /sdcard/mmcblk0p7
ls -ld suite_test cv75_1080p_model_suite 2>/dev/null
```

如果已经存在 `suite_test`，请先确认其中的模型、日志和录像是否需要保留。不要直接覆盖已有目录。

### 3.3 解压并设置固定目录名

确认当前不存在需要保留的同名目录后执行：

```sh
cd /sdcard/mmcblk0p7
tar -xzf cv75_1080p_model_suite.tar.gz
mv cv75_1080p_model_suite suite_test
```

压缩包内部的顶层目录名是 `cv75_1080p_model_suite`，但套件脚本使用的固定路径是：

```text
/sdcard/mmcblk0p7/suite_test
```

因此，解压后必须将目录重命名为 `suite_test`。不要形成以下多层目录：

```text
/sdcard/mmcblk0p7/suite_test/cv75_1080p_model_suite/
```

正确目录应为：

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
/sdcard/mmcblk0p7/suite_test/README_en.md
/sdcard/mmcblk0p7/suite_test/single/
/sdcard/mmcblk0p7/suite_test/dual/
/sdcard/mmcblk0p7/suite_test/extensions/
/sdcard/mmcblk0p7/suite_test/board_support/
```

可以执行以下命令确认目录：

```sh
test -f /sdcard/mmcblk0p7/suite_test/README_zh.md && echo "suite_test deployment OK"
```

### 3.4 设置执行权限

首次解压或替换脚本、程序后执行：

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find single dual -type f -name "*.sh" -exec chmod +x {} \;
```

确认套件解压完整且不再需要板端压缩包后，可选择删除压缩包以释放空间：

```sh
rm /sdcard/mmcblk0p7/cv75_1080p_model_suite.tar.gz
```

## 4 模型测试套件简介

模型测试套件主要包含：

| 目录 | 内容 |
|---|---|
| `single/` | 8个单路模型示例。 |
| `dual/` | 7个双路模型示例。 |
| `extensions/` | 单路和双路模型的启动、停止、状态、RTSP及录像编排脚本。 |
| `board_support/` | 板端视频启动脚本、Lua资源、RTSP和循环录像程序及参考源码。 |
| `build_reference/` | 编译参考资料。 |

套件支持的功能包括目标检测与跟踪、人体姿态估计、实例分割、相对深度估计和人脸马赛克等。

部署完成后，首先阅读：

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
```

英文说明为：

```text
/sdcard/mmcblk0p7/suite_test/README_en.md
```

每个模型目录内也提供对应的 `README_zh.md` 和 `README_en.md`。模型的启动、查看、录像、停止以及注意事项，以对应模型目录内的说明为准。

## 5 IMX678 LCD显示示例

`lcd_vout_example/` 用于将IMX678 Sensor画面快速显示到LCD。

该示例包含：

- 已编译的 `vin_fb0` 程序，可上传到板卡直接使用；
- `vin_fb0` 源码；
- Makefile，可配合交付的编译工具链重新编译。

LCD和Sensor的硬件连接请参考《iOnevision_X1_Plus快速使用手册》第5章。

具体初始化、LCD验证、IMX678启动和画面显示步骤，请阅读：

```text
lcd_vout_example/README.md
```

英文说明为：

```text
lcd_vout_example/README_EN.md
```

## 6 注意事项

- 模型测试套件必须部署为 `/sdcard/mmcblk0p7/suite_test`。
- 切换模型前应停止当前模型；普通双路和EFM face模型应按照对应README的要求重启板卡。
- 普通视频链路、EFM face链路和LCD显示示例会使用板卡视频资源，建议分别测试，不要同时运行。
- 模型的实际启动参数和RTSP地址，以套件及对应模型目录内的README为准。
- 不要在未确认数据是否需要保留的情况下覆盖或删除板端已有的 `suite_test` 目录。

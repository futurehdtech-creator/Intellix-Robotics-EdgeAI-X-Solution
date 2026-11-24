============================================================
 board_support 板端运行支持文件
============================================================

一、作用
  本目录保存模型测试套件需要的板端视频启动脚本、视频资源、
  RTSP/循环录像程序及其参考源码。普通情况下由 extensions 中的脚本调用，
  客户不需要单独执行这些程序。

二、目录
  bin/        RTSP 推流与循环录像程序
  scripts/    双 Sensor 视频启动脚本
  resources/  视频资源 Lua
  src/        RTSP/循环录像程序参考源码

三、文件说明
  bin/test-venccap-rtsp-loop-record
    普通单路 RTSP 推流和循环录像程序。

  bin/test-venccap-rtsp-loop-record-multilane
    支持 --interpipe-name 的多实例版本，用于双路独立推流和录像。

  scripts/cv75_run_2_vin_imx678_imx662.sh
    初始化 IMX678、IMX662、视频资源、编码流和 rtsp_server。

  resources/cv75_vin0_1_4k_linear_no_vout.lua
    双 Sensor 标准视频资源配置。

  src/*.c
    两个 RTSP/循环录像程序的参考源码。

四、执行权限
  cd /sdcard/mmcblk0p7/suite_test
  chmod +x board_support/bin/* board_support/scripts/*.sh

五、运行环境
  板卡系统需要具备对应 Sensor 驱动、GStreamer、amba_gst_helper、
  init.sh、test_encode、test_aaa_service 和 rtsp_server。

六、完整性
  SHA256SUMS.txt 记录本目录交付文件的 SHA256，可在板端使用 sha256sum -c 检查。

七、授权
  各文件来源和分发注意事项见 LICENSE_NOTES.md。

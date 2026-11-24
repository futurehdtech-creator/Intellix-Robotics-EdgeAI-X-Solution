============================================================
 extensions 扩展脚本与资源说明
============================================================

一、作用
  本目录负责组织普通单路和普通双路模型的视频初始化、AI 启动、
  RTSP 推流、循环录像、状态检查和停止操作。

二、文件
  run_rtsp_record_ai.sh      普通单路模型一键启动
  stop_rtsp_record_ai.sh     普通单路模型停止
  status_rtsp_record_ai.sh   普通单路模型状态检查
  run_dual_all.sh            普通双路模型一键启动
  stop_dual_all.sh           普通双路模型停止
  dual_1080p_v4.lua          普通双路 1080p 视频资源
  dual_face_efm.lua          双路 face EFM 视频资源

三、使用范围
  普通单路模型使用 run_rtsp_record_ai.sh。
  普通双路模型使用 run_dual_all.sh。
  单路和双路 face 模型使用专用 EFM 流程，不能使用上述普通一键启动脚本。

四、路径
  套件固定部署在：
    /sdcard/mmcblk0p7/suite_test

  本目录脚本调用 board_support 中的启动脚本和 RTSP/录像程序，
  并从 single 或 dual 目录加载对应模型。

五、权限
  cd /sdcard/mmcblk0p7/suite_test
  chmod +x extensions/*.sh

具体模型的命令、端口、RTSP 地址和预期效果，请阅读对应模型目录下的 README.txt。

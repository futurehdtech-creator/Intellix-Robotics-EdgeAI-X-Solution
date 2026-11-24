vin_fb0文件夹里面已经有编译过的bin可以传到板卡上直接使用

也可以自行进行编译，里面已经有Makefile



首先lcd和sensor的连接可以参考快速使用手册的第5章

测试的基本流程如下：

先初始化LCD → 验证LCD → 启动IMX678 → 运行vin_fb0

### [第一步：初始化]()LCD

modprobe lcd_jinghong  
  
init.sh --na  
  
test_encode --idle --noprev \  
--vout-cfg  /usr/share/ambarella/lua_scripts/vout0_dsi_800x1280.lua \  
--vout-possible-map 0x1  
  
modprobe -r ambarella_fb  
modprobe ambarella_fb resolution=800x1280

### [第二步：单独验证]()LCD

test_osd -p /dev/fb0 &

如果屏幕能够显示OSD测试画面，说明以下部分基本正常：

• Jinghong LCD驱动；

• MIPI DSI输出；

• LCD供电和背光；

• 800×1280时序；

• /dev/fb0。 完成LCD测试后必须停止 test_osd：

killall test_osd 2>/dev/null

否则 test_osd 和 vin_fb0 会同时写入 /dev/fb0，可能造成闪烁、画面覆盖或者显示混乱。

### [第三步：启动]()IMX678

IMX678连接VIN0、使用4 Lane时（需按照具体连接执行命令）：

modprobe imx678_mipi vinc_id=0 bus_id=3 lane=4 addr=0x1a  
  
init.sh --na  
  
test_aaa_service -a &  
  
test_encode \  
    --resource-cfg /usr/share/ambarella/lua_scripts/cv75_vin0_4k_linear_no_vout.lua \  
    --app-img-profile 0  
  
test_encode -A -h 3840x2160 -e

### [第四步：显示到]()LCD

./vin_fb0 -c 0 -f /dev/fb0 -v

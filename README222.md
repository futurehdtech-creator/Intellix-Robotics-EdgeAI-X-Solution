# iOnevision X1 Plus配套资料说明

本目录为iOnevision X1 Plus板卡的配套资料包，包含应用开发SDK、Windows端辅助工具和用户功能示例。

使用前请根据实际需求进入对应目录，并优先阅读目录内的 `README.md`。

## 1 目录说明

| 目录 | 说明 |
|---|---|
| `sdk/` | 应用开发SDK，包含AArch64交叉编译工具链、EazyAI开发组件和amba_gst_helper视频开发组件，适用于应用程序编译和二次开发。 |
| `tools/` | Windows端辅助工具，包含串口驱动以及Windows 10、Windows 11使用的Type-C虚拟网卡驱动。 |
| `user_example/` | 板卡功能示例，包含CV75 AI模型功能测试套件和IMX678 Sensor画面输出到LCD的示例。 |

## 2 建议使用顺序

1. 首次连接板卡时，先阅读 `tools/README.md`，根据电脑系统安装所需驱动。
2. 需要直接测试AI模型或LCD显示功能时，阅读 `user_example/README.md`。
3. 需要编译或开发应用程序时，阅读 `sdk/README.md`。
4. 板卡连接、系统登录、视频链路和模型测试等操作，可参考《iOnevision_X1_Plus快速使用手册》。

## 3 详细说明入口

- 开发SDK：`sdk/README.md`
- Windows辅助工具：`tools/README.md`
- 用户示例：`user_example/README.md`

各目录的文件用途、安装方法和操作步骤，以对应目录内的README为准。

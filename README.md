# 玉米叶病害检测 · corn_leave_detect

本分支的独立项目位于 [corn_leaf](corn_leaf/README.md)。XIAO 负责视频回传和 D0 输出，PC 负责本地识别和网页设置。使用 [CornCamera 固件](corn_leaf/firmware/CornCamera/CornCamera.ino)，PC 启动入口为 [Windows](corn_leaf/start.cmd) 和 [macOS](corn_leaf/start.command)。首次运行需要训练后的模型，详见[安装与验证说明](corn_leaf/README.md)。

---

# ASTRA · XIAO ESP32-S3 Sense 遥控车

用手机连接小车的 Wi-Fi 热点，在浏览器里看实时画面、控制转向和前进倒车。车端使用 XIAO ESP32-S3 Sense、base1-F1 控制板、SG90 舵机和 N20 减速电机。

**V1 里程碑**　原 130 电机支架配合 N20 转接套和实心九齿轮，已在实车上跑通。当前记录覆盖基本运行，尚无持续负载、齿轮寿命和续航数据。

## 从哪里开始

| 目标 | 文件 |
| --- | --- |
| 烧录、连接驾驶台、查看引脚和控制逻辑 | [主控固件说明](astra_car/README.md) · [Arduino 工程](astra_car/astra_car.ino) |
| 打印电机转接套和齿轮 | [尺寸、文件和装配顺序](model/README.md) |
| 查看原理图、PCB、物料和首板测试步骤 | [控制板工程](eda/README.md) |
| 单独验证开发板、局域网或摄像头 | [串口与 LED](helloWorld/README.md) · [Wi-Fi LED](wifiLedWeb/README.md) · [摄像头](wifiCameraWeb/README.md) |
| 了解备选传动方案 | [金属通轴后桥草案](docs/astra-v1-后桥试装.md) |

## 首次运行

1. 在 Arduino IDE 中安装 Espressif 的 esp32 开发板包。当前验证版本为 3.3.10。选择 `XIAO_ESP32S3`，启用 OPI PSRAM 和 USB CDC On Boot。
2. 将 [astra_car/Secrets.example.h](astra_car/Secrets.example.h) 复制为同目录的 `Secrets.h`，在副本中设置热点密码。各联网示例使用各自目录的配置，已有本机配置时无需覆盖。
3. 按[第一次上板](astra_car/README.md#第一次上板)的顺序接线和烧录。先架空车轮，确认松手、急停和失联时能撤销驱动，再落地测试。
4. 手机加入 `Astra-Car`，保留无互联网连接，打开 [192.168.4.1](http://192.168.4.1)。驾驶台在端口 80，MJPEG 视频在端口 81。视频上限为 VGA、25 FPS。

## 本地验证

配置好主控工程的 `Secrets.h` 后，在仓库根目录编译。此命令只生成固件。

```sh
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi,CDCOnBoot=default astra_car
```

具备 C++ 编译器时可独立运行[驱动逻辑测试](tests/astra_drive.cpp)，检查锁定、反向等待、超时和故障处理。退出码为 0 表示通过。

```sh
c++ -std=c++17 tests/astra_drive.cpp -o drive-check
./drive-check
```

PowerShell 下可运行 [LED 静态检查](tests/wifi_led_web_static_check.ps1) 和[摄像头编译检查](tests/wifi_camera_web_static_check.ps1)。摄像头检查需先配置 `wifiCameraWeb/Secrets.h`，可通过 `-ArduinoCli` 指定可执行文件路径。

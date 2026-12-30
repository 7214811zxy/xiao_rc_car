# 玉米叶病害检测

XIAO ESP32-S3 Sense 建立热点、发送 VGA 视频并控制 D0。PC 上的 Python 服务使用 OpenCV DNN 和已训练的 YOLOv8n ONNX 模型，浏览器仅访问本机。运行推理无需 CUDA 或外网。没有其他硬件控制依赖。

## 运行 PC 端

**已配置的 Windows 电脑**　连接 `XIAO-Camera`，打开 [本地检测页](http://127.0.0.1:8765/)。服务未启动时双击 [start.cmd](start.cmd)，或在本目录运行 `conda run --no-capture-output -n corn-leaf python app.py`。关闭手动启动的终端或按 Ctrl+C 可以停止服务。

**换电脑**　将 `local/CornLeaf-PC.zip` 复制到目标机，完整解压。安装 64 位 Python 3.11 或 3.12，第一次启动时保留互联网连接以安装依赖。Windows 双击 `start.cmd`，macOS 13+ 在解压后的 CornLeaf 文件夹打开终端，运行 `sh start.command`。后续使用相同命令。Mac 的 Intel 和 Apple Silicon 版本已验证 Python 3.11 依赖可解析，尚未在 Mac 真机运行。

**源码运行**　克隆本分支后即可使用 [corn.onnx](models/corn.onnx) 和 [corn.json](models/corn.json) 进行推理，无需下载数据集或重新训练。[best.pt](models/best.pt) 是同一轮训练的最佳权重，可用于微调或重新导出。启动和打包时，若存在 `local/corn.onnx`，优先使用它和配套的 `local/corn.json`，否则使用 `models/` 中的版本。程序会核对 SHA-256。便携包只含 PC 端文件及推理模型，不含训练权重、照片或热点密码。

1. 接通已烧录的 XIAO，PC 连接 `XIAO-Camera` 并保留无互联网连接。热点密码沿用本机相机配置。只允许一台设备加入，不要另开视频流。
2. 打开网页，确认显示“已连接”、帧号更新。让叶片占画面较大区域，尽量避免强反光。画面中的框随对应帧一起显示，页面标明置信度和计算时间。
3. 保持时间默认 **1 秒**，可选 0.1～60 秒。置信度默认 **15%**，可选 10%～95%。点击“保存设置”写入本机，新设置从下次检测生效。实际环境误报较多时先提高阈值再复核漏检。
4. 启动时 **D0 自动输出关闭**。确认外接电路允许接收 3.3 V 逻辑信号后，点“启用自动输出”。任一病害框通过阈值就触发，即使同帧也有健康叶。只检测到健康叶或无目标均不续时。未检出不代表健康。
5. 重复检出会重新计时，持续检出可能持续为高。仅停用时等待本次计时到期。“复位并停用”立即请求拉低。页面停止刷新超过 2 秒后 PC 停止续时，超过 5 秒释放视频连接。重新打开后需再次启用。断网或程序退出时，XIAO 按最后一次已接收的时长自动拉低。网页剩余时间根据应答估算，无法测量实际引脚电压。

## 固件与通信

本项目只烧录 [CornCamera](firmware/CornCamera/CornCamera.ino)。首次构建将同目录的 `Secrets.example.h` 复制为 `Secrets.h` 并设置独立热点密码，已有配置保留。选 XIAO_ESP32S3、OPI PSRAM、USB CDC On Boot，已用 Arduino ESP32 3.3.10 验证。在本目录执行，端口按实际设备替换。

```sh
arduino-cli board list
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi,CDCOnBoot=default firmware/CornCamera
arduino-cli upload -p COM4 --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi,CDCOnBoot=default firmware/CornCamera
```

- SoftAP 信道 6，`GET http://192.168.4.1:81/stream` 直接开流。MJPEG 640×480，质量参数 30，PSRAM 双缓冲，25 FPS 上限。沿用摄像头方向。每帧加 `X-Session` 和 `X-Frame`。PC 只推理最新帧，不积压。
- `POST http://192.168.4.1/api/output` 使用空请求体和 `X-Corn-Output: 会话号,帧号,毫秒数`。同一会话内只接受递增且最近 800 ms 内的有效帧，时长 100～60000 ms、步进 100 ms。复位用当前会话号和两个零。GET 同一路径只返回最近接受的帧号与剩余毫秒数。接口仅用于私有热点，不应转发到公网。
- [D0 对应 GPIO1](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)，固件初始化为低。引脚只提供逻辑信号。外设驱动与电源需另行设计。不要将模型结果直接当作病原诊断依据。

## 训练与评估

数据集来源为 [Ultralytics 上的玉米叶病害数据集](https://platform.ultralytics.com/robin-quail/datasets/dataset)。训练前从该页面导出最新的 `dataset.ndjson`，将下方缓存命令的示例路径替换为本地文件路径。仓库只记录数据集主页，图片、含临时签名链接的清单和应用压缩包均保留在本地。

本机为 RTX 5070 12 GB，使用独立 Conda 环境 `corn-leaf`、Python 3.11、PyTorch 2.8.0+cu128、Ultralytics 8.3.230。下列步骤在源码目录执行。Windows 需要支持相应 CUDA 运行时的驱动。一般运行 PC 端可跳过。

```sh
conda create -n corn-leaf python=3.11 pip
conda activate corn-leaf
python -m pip install torch==2.8.0 torchvision==0.23.0 --index-url https://download.pytorch.org/whl/cu128
python -m pip install -r requirements.txt ultralytics==8.3.230 onnx==1.17.0 requests Pillow
python cache.py "/path/to/dataset.ndjson"
python audit.py
python prepare.py
python train.py
# 将路径换为这次训练实际输出的最佳模型路径
python evaluate.py local/runs/corn/weights/best.onnx
python package_pc.py
```

已有 `local/index.ndjson` 与 `local/images/` 可跳过缓存。原图片签名链接到期时间为 2027-01-05 06:00 UTC。训练前将官方 [yolov8n.pt](https://github.com/ultralytics/assets/releases/download/v8.3.0/yolov8n.pt) 和用于 AMP 自检的 [yolo11n.pt](https://github.com/ultralytics/assets/releases/download/v8.3.0/yolo11n.pt) 放入 `local/`。执行 evaluate.py 会替换本机部署模型和校验配置，切换后重启程序。每次训练会新建输出目录。本次采用 `local/runs/corn2/weights/best.pt`，16 轮基线位于 `corn/`。

原清单 6,979 条，7,561 个框。内容去重后 6,946 张，其中 33 张有框测试图另有无框训练副本，61 张完全无框。保留 6,885 张有框图。原验证和测试缺少健康、灰斑病。按文件名来源及感知哈希距离分为 4,057 组，每组固定随机选一张，再按组的主要类别分层。训练、验证、测试分别 3,247、405、405 张。来源分组不能保证不同拍摄日期、地块或植株完全独立。

| 训练配置 | 相同 640 输入下验证 mAP50 | 验证 mAP50–95 |
| --- | ---: | ---: |
| 512，16 轮 | 62.45% | 27.46% |
| 640，32 轮，部署版本 | 69.53% | 49.14% |

部署版本在 405 张测试图上的检测框 mAP50 为 **69.35%**，mAP50–95 为 **46.51%**。下表是各类检测框 AP50。

| ID | 原标签 | AP50 | 触发 D0 |
|---|---|---:|---|
| 0 | Maize Lethal Necrosis | 61.55% | 是 |
| 1 | Maize Streak Virus | 91.69% | 是 |
| 2 | Northern Leaf Blight | 36.69% | 是 |
| 3 | Healthy | 89.50% | 否 |
| 4 | Gray Leaf Spot | 82.84% | 是 |
| 5 | Northern Leaf Spot | 53.81% | 是 |

另用 OpenCV 跑完整验证集，以健康误触发数、病叶漏检数依次最小为准，同分取较高阈值，得到 15%。测试集中 359 张含病害的图片均产生至少一个病害预测，46 张仅健康图有 1 张误触发。此项只看是否触发，不检查病种是否正确或框位置是否准确。数据缺少大量真实背景、空场和非玉米样本，且不同类别的拍摄来源有差异。现场误报和漏检仍需用 XIAO 实拍数据验证，尤其留意大斑病。

## 验证记录

- Windows 实机接收 100 帧约 23.5 FPS。i7-14700F 使用 OpenCV CPU，网页一次采样显示约 17.4 次推理/秒。机型、画面和无线环境会影响速度。
- 板端接受 300 ms 请求，拒绝重复帧，自动计时和复位后均报告剩余 0 ms。未用示波器测量，也未用实物病叶验证整个触发过程。
- `python test_detection.py` 运行离线回归测试。源码有缓存时使用 `python app.py --demo --port 8766` 验证样本识别，强制禁止输出。[计时模拟页](timing.html) 可独立演示重复触发。视频空闲时使用 `python probe.py --camera` 测接收帧率。

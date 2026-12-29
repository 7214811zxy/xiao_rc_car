# 玉米叶病害检测 · 可行性与首版范围

**结论**　可进入原型阶段。XIAO ESP32-S3 Sense 负责发送视频和控制一路数字输出，Windows 或 macOS 上的 PC 在本地识别。已跑通 Windows 模拟视频接收、六类模型结构测速和网页计时模拟。实际检出效果、Mac 性能、无线延迟和 D0 波形仍需实测。本轮未训练模型，未修改或烧录固件。

直接用浏览器打开 [D0 时序模拟](timing.html)，把保持时间设为 2 秒，点“连续检出”，再点“停止检出”。观察最后一次检出后的倒计时。此页不联网，不操作引脚。

## 工作流程

1. **XIAO 发视频。** 独立固件沿用 [wifiCameraWeb](../wifiCameraWeb/wifiCameraWeb.ino) 的 SoftAP、信道 6、VGA 640×480、JPEG 质量参数 30、双缓冲、取最新帧和 25 FPS 上限。PC 直接连热点，单路读取 `http://192.168.4.1:81/stream`。新固件拟在连接视频时直接开流，不提供板上网页、LED 控制或模型推理。
2. **PC 检测。** 本地 Python 进程解码视频，保留最新帧。按比例补边至 640×640，用 OpenCV DNN 执行六类 YOLOv8n ONNX，去除重复框并映射回原图。视频接收与推理解耦，检测框只叠在对应画面。首次安装和准备权重后，现场可断外网运行。
3. **PC 提供网页。** 仅监听 `127.0.0.1`。网页展示实时画面、病害框、类别、置信度、连接状态、最近一次触发与板端应答，提供保持时间和复位控件。拟将设置保存在 PC 本地。PC 进程负责向板端发送结果，浏览器不直连板端。丢帧、无模型或断线时显示原因，不用旧帧重复触发。
4. **XIAO 控制 D0。** 任一疾病框通过阈值即触发。同帧多个框只发一次，有健康框共存仍触发。仅健康、无目标、低置信度均不续时。无目标不能判定为健康。输出暂定 D0 / GPIO1、3.3 V 逻辑信号，未占用[摄像头引脚](../wifiCameraWeb/CameraPins.h)。引脚对应关系见 [Seeed 引脚表](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)。外部负载及驱动电路不在本阶段范围内。

## Web 设置与引脚协议草案

| 项目 | 拟定行为 |
| --- | --- |
| 保持时间 | 默认 1.0 秒，范围 0.1～60.0 秒，步进 0.1 秒。修改后从下一次有效检出开始生效 |
| 触发 | PC 对端口 80 发送 `POST /api/output`，携带当前视频会话标识、递增帧号和 `hold_ms`。XIAO 收到有效结果立即拉高并从本次重新计时 |
| 约束 | 只接受当前会话的新鲜帧。拟在 MJPEG 分段头中增加会话标识和帧号，保持 JPEG 内容不变。拒绝过期、重复、乱序及越界请求，不延长输出。应答回显帧号、逻辑电平和剩余时间 |
| 到期 | XIAO 本机非阻塞计时，按无符号时间差处理计数回绕。视频发送阻塞、断网、PC 异常退出都不影响到期拉低。上电初始化为低，复位命令立即拉低并使旧请求失效 |

设置 2 秒，在 0.0 秒和 1.5 秒各检出一次，输出将连续保持至 3.5 秒。持续检出可能使输出一直为高。若保持时间小于两次有效检出的间隔，期间会短暂变低。[模拟页](timing.html)的连续检出间隔为 200 ms。真实设备应按实测推理间隔配置。本轮未实现板端接口，模拟页只验证交互和时序定义。

## 数据集检查

输入为 `dataset.ndjson`，任务为目标检测，框格式为归一化的类别、中心坐标、宽、高。共 6,979 条记录、7,561 个框。下载后按文件内容 SHA-256 复核得到 **6,946 张不同的 JPEG**，合计 668,974,876 字节，全部可解码且尺寸符合清单。原始尺寸为 600×600 或 640×640。

下表统计的是框数，保留原类别 ID。

| ID | 原始标签 | train | val | test | 触发 D0 |
| --- | --- | ---: | ---: | ---: | --- |
| 0 | Maize Lethal Necrosis | 2,258 | 307 | 126 | 是 |
| 1 | Maize Streak Virus | 2,120 | 204 | 112 | 是 |
| 2 | Northern Leaf Blight | 529 | 4 | 305 | 是 |
| 3 | Healthy | 485 | 0 | 0 | 否 |
| 4 | Gray Leaf Spot | 544 | 0 | 0 | 是 |
| 5 | Northern Leaf Spot | 317 | 239 | 11 | 是 |

**训练前要解决的数据问题**

- 原 train / val / test 各 5,899 / 654 / 426 条。33 张测试图片有框，同图的训练副本无框。按哈希合并这类记录并保留有框版本。另有 61 张完全无框，先隔离复核。剩余 6,885 张有框，包含 3 张健康和病害共存的图。
- 健康和灰斑病在原验证、测试集中都缺失，无法评估健康误报和灰斑病召回。按文件名 `.rf.` 前缀初步归为 4,058 个有框来源组，再核查相似图及同株连拍。拟按组分层重划约 80/10/10，确保六类均覆盖。先冻结测试集，再做训练增强和验证集调阈值。
- 部分样本框覆盖整片叶，另一些只标局部。类别 0、1 多为 640 方图，其余类别为 600 方图，需防范模型记住拍摄环境。首版限定为五种可见病害提示，不能由框面积推算严重程度。另采 XIAO 的健康叶、非玉米背景、病叶、逆光和运动模糊样本做独立验证。

## 验证结果与下一阶段验收

| 验证 | 结果与限制 |
| --- | --- |
| 视频 | 按现有固件的 HTTP chunked、multipart 和 Content-Length 格式，本机回放 100 帧全部解码，约 24.6 FPS。发送端限速 25 FPS，未经过真实 Wi-Fi |
| CPU | Windows、i7-14700F、OpenCV 4.11、6 线程，随机初始化 YOLOv8n，固定输入 1×3×640×640，输出 1×10×8400。预热 5 次后测 100 次，预处理加前向中位 54.8 ms、P95 69.5 ms。未包含网络、后处理、网页显示或 GPIO 延迟，无精度结论 |
| Web | Chrome 验证单次检出、续时、自动拉低、复位和越界输入。没有读取真实引脚 |
| 跨平台 | 计划共用 Python、OpenCV CPU 和浏览器，不要求独显。本机已有 ONNX Runtime 导入崩溃，本轮用 OpenCV 读取 ONNX。Windows 已验证上述链路，macOS 待测。[OpenCV 安装包](https://pypi.org/project/opencv-python/4.11.0.86/#files)提供 Windows x64、macOS 13+ ARM64 和 x86-64 版本 |

下一阶段先用已知结果验证 PC 到 D0 的闭环，测单次、重复、断联、复位和视频阻塞时的电平及持续时间。再用 [YOLOv8n](https://docs.ultralytics.com/models/yolov8/) 迁移训练并[导出 ONNX](https://docs.ultralytics.com/modes/export/)，核对导出前后检测框。分别在 Windows 和 Mac 上跑实机流，记录有效推理帧率、从拍摄到拉高的 P95 延迟、各类召回率、健康场景每分钟误触发数及漏检事件。通过实拍验证集选择置信度阈值，当前不承诺精度或实时帧率。

## 本地复现

以下命令在仓库根目录、独立 Python 环境内运行。macOS 可用 `python3`。图片、索引、复核清单和测速模型保存在 Git 忽略的 `corn_leaf/local/`，切换电脑需单独复制 `images/` 和 `index.ndjson`。

```sh
python -m pip install requests Pillow numpy opencv-python==4.11.0.86
# 已有缓存时跳过此行。首次下载时替换为实际路径。
python corn_leaf/cache.py "/path/to/dataset.ndjson"
python corn_leaf/audit.py
python corn_leaf/probe.py
```

原签名链接标注到期时间为 2027-01-05 06:00 UTC。缓存脚本支持断点续传，索引不保存签名 URL。`audit.py` 离线核对校验和并生成 `local/review.json`，其中 ID 对应 `local/images/<id>.jpg`。如用现有独立相机固件实测，连接 `XIAO-Camera` 后先访问 `http://192.168.4.1/api/stream/start`，再运行 `python corn_leaf/probe.py --camera`。不要同时用浏览器占用视频流。

仅复现模型结构测速时需额外安装导出工具。下列命令不会训练，生成的 `untrained-probe.onnx` 不能用于识别或触发 GPIO。

```sh
python -m pip install ultralytics==8.3.230 onnx==1.17.0
python corn_leaf/export_probe.py
python corn_leaf/probe.py --benchmark
```

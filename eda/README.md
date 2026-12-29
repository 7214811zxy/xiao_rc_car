# 遥控车控制板 V1

第一版基线为 `base1-F1`，已投板并完成采购。N20 版本沿用此控制板。焊接和上电步骤见[首板测试说明](remote-car/base1-F1/首板焊接与上电测试.md)和[回流后测试卡](remote-car/base1-F1/整板回流后测试卡.md)。

## 工程与物料

- 用嘉立创 EDA 专业版打开 [XIAO Remote Car Controller.eprj3](<remote-car/base1-F1/XIAO Remote Car Controller.eprj3>)。复制或交付时保留整个 `base1-F1` 文件夹。
- Board2 包含 Schematic3 的 Power、XIAO、Motor、ServoPower 四页和 PCB3。板框为 26 × 45 mm。
- [Board2-BOM.xlsx](remote-car/Board2-BOM.xlsx) 是设计 BOM，共 20 个物料编号、32 件，其中 C6 焊在电机两端。采购替代件和实装差异以实物记录为准。

## 首板接线

| 接口 | 连接 |
| --- | --- |
| J1 | 带保护的 1S 锂电池，1 脚正、2 脚地 |
| J3 | XIAO 的 BAT 引线，1 脚为开关后的 VBAT、2 脚地 |
| J4、J5 | XIAO 排母。J5 的 1 脚 5V 悬空、2 脚地、3 脚 3V3 |
| J6 | SG90，1 脚地、2 脚约 4.8V、3 脚 PWM |
| J7 | 预留 I²C，1 脚 SDA、2 脚 SCL |
| J8 | 有刷电机焊线（原 130，现用 N20），1 脚 MOTOR_A、2 脚 MOTOR_B |

D0 控制舵机，D1 和 D3 控制电机方向，D6 控制使能，D7 读取故障信号。首次插入 XIAO 前，用万用表确认 J3 线束末端极性及电压。

## 版本与恢复

后续改版可复制整个工程到同级新目录。要从 Git 单独导出第一版工程和 BOM，在仓库根目录执行以下命令。

```powershell
git archive --format=zip --output=astra-v1-eda.zip HEAD eda/remote-car
```

`archive/` 和自动生成的备份目录仅保留在本机。

保留 [cli.py](cli.py) 供嘉立创 EDA 命令行调用。运行 `python eda/cli.py doctor` 可检查环境，运行日志自动写入已忽略的 `eda/validation/`。

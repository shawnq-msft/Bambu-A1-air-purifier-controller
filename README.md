# Bambu A1 air purifier controller

ESP32-C3 OLED、EC11 和 ARCTIC P14 Pro 的四线风扇控制器。**v0.2.0 支持拓竹局域网打印联动，也可离线手动使用。** 默认不需要云账号，不控制打印机本身。以 A1 / A1 mini、P1、X1 系列的本地 MQTT 状态协议为兼容目标，并非每个机型和固件均已实测。不含 RGB；与 Bambu Lab / ARCTIC 无隶属关系。

![控制器外壳 CAD 渲染：左为三件合装，右为分解图](docs/cover/enclosure.png)

## BOM｜做一台需要什么

以下是 **P14 Pro 直连版** 的用料；不含打印机、滤芯或净化器风道。

| 部件 | 数量 | 规格 / 选型要点 |
|---|---:|---|
| 主控与屏幕 | 1 | ESP32-C3 OLED 一体小板，USB-C；板载屏接 SDA GPIO5、SCL GPIO6。不同外形的 C3 板不保证能装入前壳。 |
| 风扇 | 1 | ARCTIC P14 Pro，140 mm、12 V、0.35 A，标准四针 PWM；本版不测速。 |
| 旋转编码器 | 1 套 | EC11 带按压开关，配匹配轴型的旋钮帽、固定螺母和垫圈。 |
| 隔离电源 | 1 | 12 V DC 输出，覆盖风扇启动及主控负载；台架可用封闭式 12 V 适配器。内置模块须核对外壳和出线位置。 |
| 降压模块 | 1 | 12 V → 稳压 3.3 V buck；核对 C3 板允许从 V3 供电，USB 烧录时断开外供。 |
| 万能板 | 1 | 2.54 mm 独立焊盘，按[镜像焊接图](docs/direct/A1-P14-direct.pdf)留 18×10 孔。 |
| 风扇座 / 编码器插接件 | 各 1 套 | 标准带定位导轨 4Pin 风扇公座；J2 五针卧式座和配套线端插头，[核对插合面针序](docs/J2-5P-horizontal.png)。 |
| 配线与绝缘 | 1 套 | 绝缘导线、热缩管、可断开的 3.3 V 接点；风扇 12 V 供电不经 C3 板。 |
| 壳体螺钉 | 4 | CAD 名义规格 M2×4；先核对头径和长度，避免顶穿盲孔。 |
| 打印件 | 各 1 | [前壳 R11.10、后壳 R11.8、TPU 护线套 R11.12](mechanical/print)。护线套用 TPU，不能当作经认证的电源线固定件。 |

**直连版不装驱动三极管和测速上拉电阻。** 此选择只适用于已核对 PWM 电平和上掉电条件的风扇，详见下方接线说明。

## 下载与烧录

[下载 v0.2.0 完整包](https://github.com/shawnq-msft/Bambu-A1-air-purifier-controller/releases/tag/v0.2.0)：源代码、中文图纸、可打印 STL、OpenSCAD 和预编译固件。原始编码器诊断仍在 [encoder-test](encoder-test/README.md)。

- **从源码构建**：推荐 PlatformIO，在 `fan-direct` 下运行 `pio run -e c3`，或 `pio run -e c3 -t upload`；无需改源码填写秘密。
- **预编译**：完整包 `firmware/fan-direct-4mb.bin` 是 ESP32-C3 / 4 MB 合并镜像；esptool v4 示例：`esptool.py --chip esp32c3 --port PORT write_flash 0x0 firmware/fan-direct-4mb.bin`。替换 PORT；会覆盖已有引导、分区表及应用。不要把合并镜像刷到应用分区。
- **首次配置 / 更换打印机**：[本地配网与打印机连接指南](docs/printer-lan.md)。手动填写 2.4 GHz Wi-Fi、打印机地址、序列号、LAN 访问码和 TLS 信任信息。一次跟随一台，不会自动发现或绑定云账号。不配网也能用旋钮。
- **使用**：旋钮调风速，短按切状态/设置页，长按 1 秒手动开关。自动模式在准备、打印、暂停期间净化；收到本次任务的结束状态后继续 10 分钟，再关闭。下一次任务接管手动覆盖。OLED 的打印百分比来自打印机，`MAN`/`AUTO` 后的百分比是风扇指令而非 RPM。失去状态报告时不把断线当作完成。
- **上机验收**：首连核对状态，再依次检查打印、暂停、结束倒计时、倒计时中开始下一单、打印中拔网但风扇不停；未通过前不要将目标机型记作已实测。

## 电路板模块组装图

![电路板正反面 CAD：OLED、USB-C、EC11、风扇座和背面电源](docs/cover/module-stack.png)

左侧是操作面，右侧是同一组件从电源侧看的样子。[侧视堆叠图](docs/cover/module-side.png) 可对照板间高度。这是 M2 机械布局参考：电源以外形包络表示，未画飞线、焊锡或电源内部；接线以本版 PDF 为准。

## 接线与图纸

[直连原理图与镜像焊接图（两页 PDF）](docs/direct/A1-P14-direct.pdf) · [逐孔 CSV](docs/direct/wires.csv) · [EC11 插头方向](docs/J2-5P-horizontal.png)。18×10 孔图是参考载板，不是实物尺寸或安全认证。

![直连原理图](docs/direct/02-schematic.png)

- 风扇 Pin 1 公共地、2 接 12V、3 测速悬空、4 接 GPIO0。GPIO0 以 25 kHz 开漏、不反相输出；0% 持续拉低、100% 释放。EC11 A/B/按键接 GPIO4/7/3；板载 OLED SDA/SCL 为 GPIO5/6。
- **只对已验证的直连组合使用此接法。** 原型作者报告本只 P14 Pro 开路复测约 2.6 V，并确认直连测试通过；这不是对所有风扇的保证。[ARCTIC 手册](https://support.arctic.de/p14-pro)允许 PWM 开路电压最高 5.25 V。其他样机需核对电平、上掉电瞬态及 C3 断电时反灌；未知时用缓冲驱动。旧 [2N3904 反相参考图](docs/A1-NPN-18x10.pdf) **不匹配本固件极性**。
- 使用隔离的 12 V 低压供电，市电不进万能板。由 buck 外供 V3 前确认该开发板支持、测准电压，USB 和外供互斥。先做断电试配；壳体和护线件不代表获得绝缘、阻燃、抗拉或温升认证。

## 外壳与开源文件

[可打印 STL](mechanical/print)：前壳 R11.10、后壳 R11.8、TPU 护线套 R11.12。对应可编辑源码在 [mechanical](mechanical)。护线套 STL 自带平放姿态，保留姿态、开缝朝上，参考 [打印说明](mechanical/README.md)。打印件先试配，不附设备 G-code。

## 验证与许可

已编译 ESP32-C3 目标；占空比边界及编码器主机回归通过。图纸生成器检查孔号、PWM 通路与 TACH 悬空。这些不是整机电气认证或对新版固件实物波形的测量。本项目原创代码、图纸和模型沿用 [MIT](LICENSE)；第三方工具和固件组件按各自许可。

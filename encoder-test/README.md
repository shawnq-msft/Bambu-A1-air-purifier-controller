# ESP32-C3 编码器独立测试

## 先测串口（默认，不启用 OLED）

| 编码器触点 | ESP32-C3 |
|---|---|
| A | GPIO4 |
| B | GPIO7 |
| SW（按键另一端） | GPIO3 |
| A/B 公共端 + 按键公共端 | GND |

A、B、SW 都是 `INPUT_PULLUP`；裸机械触点不用接 VCC。**只用 USB 给 C3 供电。风扇信号和电源都保持断开，不把测到 9.6 V 的风扇线接到任何 GPIO，也不接市电。** 本程序没有风扇输出或 Wi-Fi；默认也不配置 GPIO5/6。

1. 在 Arduino IDE 安装 Espressif 的 **esp32** 板卡支持。打开本目录中的 `encoder-test.ino`；保持 `EncoderLogic.h` 在同一目录。
2. 选择 **ESP32C3 Dev Module**（或已确认的具体板型）。设 **Tools → USB CDC On Boot → Enabled**。若板型提供 USB Mode，C3 原生 USB 用 **Hardware CDC and JTAG**。选择所用 USB 数据线连接后的端口，上传。
3. 上传后如端口变更，重选新端口；打开 **115200** 串口监视器。错过 `READY` 时，发送 `?` 读取当前计数，不清零。
4. 慢转一格顺时针，应打印 `CW`、净计数 `+1`、CW 累加；反转一格应打印 `CCW`、净计数 `-1`、CCW 累加。按下保持超过 25 ms，`PRESS` 只出现一次；持续按住和松开不计数。`press` 是按下次数。若方向反了，只把 `kReverse` 改为 `true`。默认 `kEdgesPerClick = 4`；若固定每两格才记一次，试 `2`；若 `2` 每格记两次，恢复 `4`。

## 可选：验证并校准现有板载 OLED

默认 `ENCODER_OLED_MODE = 0`。**先核对实际板子的原理图或丝印再启用**。有文档的 [ABRobot 板型](https://github.com/zhuhai-esp/ESP32-C3-ABrobot-OLED/tree/336cc562a9d3546eeb9fa53816b5f7f04b2c5c5d/Document) 是 SDA=GPIO5、SCL=GPIO6，72×40 SSD1306；同尺寸外观并不保证相同。无需安装 OLED 库，无需改接现有板载屏。

1. 用 `ENCODER_OLED_MODE = 3` 上传，只扫描已确认的 I²C 总线，不发送显示初始化命令。读 `I2C ACK:`（也可发 `?`）；`0x3C` 或 `0x3D` 是地址线索，不证明是 SSD1306。找不到设备时回到 `0`，重新核对板型、引脚和板载电源。
2. 已确认 SSD1306 后，将 `kOledAddress` 设为扫描所得的 7 位地址，用模式 `2` 显示校准图。ABRobot [原始示例](https://github.com/zhuhai-esp/ESP32-C3-ABrobot-OLED/blob/336cc562a9d3546eeb9fa53816b5f7f04b2c5c5d/C3-ABrobot-OLED/src/main.cpp#L6-L28) 采用 128×64 画布，边框 `(30,12,72,40)`，所以初值 `kX = 30, kY = 12`。应看清四条边、左上 `TL`、右下 `BR`，且这些文字方向正确。偏移每次改一轴，每次一两个像素再上传，合法范围 `kX=0…56`、`kY=0…24`。若全黑、翻转、乱码或怎么调都缺边，先核实控制器/映射，别把偏移当成通用修复。`OLED=ACTIVE` 只说明初始化命令获得 ACK，不代表肉眼能看到内容。
3. 边框正确后用模式 `1`：显示最近一次事件、净计数和按下次数。任何模式均保留串口；地址无响应或 OLED 通信失败时只用串口。日常先保持模式 `0`，直到确认屏幕可用。

## 软件验证

已用 Arduino CLI 1.6.0 / Espressif Arduino Core 4.0.0 为 `esp32:esp32:esp32c3:CDCOnBoot=cdc` 编译四种模式，并运行主机测试。以下命令可复测：

```sh
# 位于 encoder-test 目录；无须接板
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc .
# 例如额外编译 OLED 校准分支（不修改默认模式）
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc \
  --build-property compiler.cpp.extra_flags=-DENCODER_OLED_MODE=2 .

g++ -std=c++11 -Wall -Wextra -Werror -pedantic host/encoder_logic_test.cpp -o "${TMPDIR:-/tmp}/c3-encoder-host"
"${TMPDIR:-/tmp}/c3-encoder-host"
```

主机测试覆盖双向全步、半步、反向开关、触点抖动、半途反转、非法跳变、启动位相、按键消抖、开机按住不计和计时回绕。编码器是轮询式手动测试，快速转动或 I²C/串口阻塞时可能漏边沿。软件测试不能确认实物方向、每格边沿数、USB 枚举或 OLED 点亮；没有上传或接触硬件。

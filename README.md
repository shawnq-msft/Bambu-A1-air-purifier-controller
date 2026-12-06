# Bambu A1 air purifier controller

**原型测试版：先用 USB 验证旋钮。** 设计目标是为 Bambu Lab A1 打印作业联动四线风扇。此版固件只测试 EC11（可选板载 OLED），不连接打印机、不输出风扇 PWM，也不是已认证的市电产品。

## 在另一台电脑上测试

1. 从本页 **Code → Download ZIP** 下载，先完整解压。用 Arduino IDE 打开 `encoder-test/encoder-test.ino`，不要只下载单个 `.ino`；同目录的 `EncoderLogic.h` 也要保留。
2. 仅 USB 供电；断开市电、外部 buck 与控制板的连接、风扇电源和信号。使用可传数据的 USB 线。
3. 安装 Espressif 的 **esp32** 板卡包（已编译版本 4.0.0）。若板卡管理器中找不到，在 IDE 首选项的附加开发板管理器网址加入 `https://espressif.github.io/arduino-esp32/package_esp32_index.json`。选 **ESP32C3 Dev Module**，设 **USB CDC On Boot → Enabled**，选端口并上传。
4. 打开 **115200** 串口监视器，发送 `?` 查看计数。顺转一格、反转一格、按一次，应分别看到 `CW`、`CCW`、`PRESS`，净计数回到起点。默认 OLED 不亮是正常现象。若无输出，先检查上传后串口号有无变化。
5. [详细测试手册](encoder-test/README.md)：方向反转、每格计数校正、板载 OLED 地址扫描和四边校准、主机测试命令。

## 电路与接口

**USB 测试电路（裸 EC11，无外接 VCC）：**

```text
电脑 USB ────────── ESP32-C3 OLED 板 USB-C
旋转 A ── J2-1 ─── GPIO4  INPUT_PULLUP
公共 C ── J2-2 ─── GND
旋转 B ── J2-3 ─── GPIO7  INPUT_PULLUP
按键 D ── J2-4 ─── GPIO3  INPUT_PULLUP
按键 E ── J2-5 ─── GND
```

![EC11 五针卧式插座：板侧与插头插合面镜像](docs/J2-5P-horizontal.png)

**[整机低压原理图、元件布局和单面万能板走线图（PDF）](docs/A1-NPN-18x10.pdf)** 是 18×10 孔、2N3904 反相驱动的参考设计，不是对手焊实物的连通性证明。照片版摆位与早期参考图可不同；以实物复核，勿对着参考图直接开壳孔。

- 四线风扇：1 地，2 +12V，3 测速留空，4 接驱动管集电极。本样机曾测得风扇 PWM 线开路 9.6V；不要直连 ESP32，也不要用 1G07 替代图中驱动。编码器测试完全不需要风扇。
- 市电端不进低压万能板。黑色电源可露出绝缘壳体，带电端子不可外露；绝缘、固定和线缆应力释放未经确认时不要带市电使用。
- 测试逻辑已做主机回归，四种固件模式已为 C3 编译；尚未确认实物编码器方向、OLED 点亮或整机安全。打印联动和风扇控制不在本次固件范围。

## 开源许可证

本仓库的原创代码和文档采用 [MIT License](LICENSE)。

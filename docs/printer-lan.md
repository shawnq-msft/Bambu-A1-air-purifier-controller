# 局域网打印联动与 USB 配置

默认未配网；不配置也能手动使用。控制器只跟随一台打印机，不需要云账号，不开配网页、不自动发现设备，也不会发打印、暂停或停止命令。唯一发送到打印机的应用消息是请求当前状态的 `pushall`。此功能面向支持本地 MQTT 状态读取的拓竹固件；A1/A1 mini、P1、X1 是兼容目标，并非每个机型和固件均已实测。

## 准备资料

- 控制器使用 **2.4 GHz** Wi-Fi。手机/电脑、打印机和控制器需处于可互通的网络；关闭会隔离设备的访客网络或 AP 隔离。需要放行控制器到打印机的 **TCP 8883**，不用向公网转发端口。
- 在打印机端按该机型/固件的要求开启局域网访问，记录 **IPv4 地址、准确的序列号（区分大小写）和 LAN 访问码**。建议在路由器上为打印机设 DHCP 保留地址。不同固件的 LAN/开发者模式、权限和菜单可能不同；如果固件不允许本地 MQTT 读取，控制器不会绕过限制。
- 用数据 USB 线连接 C3，关掉占用同一串口的串口监视器。固件使用 USB CDC，串口速率设为 115200；Linux 端口例如 `/dev/ttyACM0`，Windows 例如 `COM7`。如果这个板由外接 V3 供电，按主 README 的接线要求先断开外供，再接 USB。

## 1. 确认打印机证书指纹

在仓库根目录执行（以下 IP 仅为示例，替换为自己的打印机地址）：

```sh
python3 fan-direct/host/printer-provision.py fingerprint --printer 192.168.1.50
```

输出是对打印机所展示的 TLS **叶证书完整 DER** 计算的 SHA-256（64 个十六进制字符）。这里**仅观测**证书，不会发送 Wi-Fi 密码、访问码或 MQTT 数据；它不能证明应答的是你的打印机。优先从可信渠道取得指纹；如果没有独立来源，只在隔离、受你控制、没有不受信设备的局域网中，用打印机屏幕/路由器确认 IP 后采集。不要在公共或可疑网络上首次信任所见指纹。已有可信的打印机叶证书 PEM 时也可离线计算：

```sh
openssl x509 -in printer-leaf.pem -noout -fingerprint -sha256
```

运行时 ESP32 在 TLS 握手内核对所保存的精确叶证书指纹，并要求服务器证明持有对应私钥；校验失败时不发送 MQTT 登录信息。指纹代替公开 CA、主机名及证书有效期检查，不依赖 NTP/互联网。打印机证书重新签发、更新或换机后，即使 IP 不变也可能需要重新确认并配置指纹。意外变化时，应先查证原因，不要直接信任新指纹。没有跳过 TLS 认证的运行模式。

## 2. 配置或更换打印机

Python 3 和 `pyserial` 只用于电脑端 USB 配置，固件不需要附加 Arduino 库。用你自己的端口、IP、序列号及已确认的指纹替换下面参数。Windows 可把 `python3` 换为 `py -3`。

```sh
python3 -m pip install pyserial
python3 fan-direct/host/printer-provision.py set \
  --port /dev/ttyACM0 --printer 192.168.1.50 --serial YOUR_PRINTER_SERIAL \
  --pin YOUR_VERIFIED_SHA256_FINGERPRINT
```

在真正的交互终端里按提示输入 Wi-Fi 名称、Wi-Fi 密码和 LAN 访问码；不回显，不上命令行，不写配置文件。SSID 为 1–32 字节、Wi-Fi 密码至多 64 字节（开放 Wi-Fi 留空）、访问码为 1–64 字节；按 UTF-8 字节数而不是字符数限制，Wi-Fi 密码仍需符合接入点所用的认证方式。仅支持普通站点模式，不支持企业 802.1X、需网页登录的网络、DNS/IPv6、非 8883 端口或需要客户端证书的代理。

`NET OK saved` 表示配置已写入 C3 的非易失存储并启用，**不等于已连上**。不需要重启、修改源码或重刷。等打印机和 Wi-Fi 可用后查询：

```sh
python3 fan-direct/host/printer-provision.py status --port /dev/ttyACM0
```

`configured=1` 表示保存了配置，`wifi=1` 表示 Wi-Fi 已连，`online=1` 表示 MQTT 已连且最近收到有效打印状态或进度。首次查询 `online=0` 可能只是尚未收到报告；它不是只有关联 Wi-Fi 就显示在线。`mqtt=tls-or-transport-error` 要检查 IP/端口、LAN 权限和指纹；`mqtt=broker-refused` 也应检查访问码；`mqtt=subscribe-refused` 或 `mqtt=waiting-report` 但始终不在线，要检查序列号、固件 MQTT 报告权限及实际打印时是否有报告。`dropped` 是主循环未及时读取时的队列溢出计数，正常应为 0。状态命令不返回地址、序列号或凭据。普通串口终端也可发 `NET STATUS` 或 `NET OFF`（以 LF 或 CRLF 结尾）。

## 3. 离线手动使用

```sh
python3 fan-direct/host/printer-provision.py offline --port /dev/ttyACM0
```

`NET OK offline` 表示已删除有效的网络配置并断开网络；重新启用时再执行 `set`。空白固件从未配置时无需执行此命令。配置凭据通过物理 USB 传输，存于 ESP32 NVS；默认不保证闪存加密，也不要把删除配置当成安全擦除。转让设备前可擦除闪存、重刷固件，并重置旧的访问码/密码（视风险）。

## 协议和实机验收

- ESP32-C3 Arduino-ESP32 **2.x / ESP-IDF 4.x**，使用内置 ESP-MQTT、ESP-TLS/mbedTLS、cJSON、Wi-Fi 和 NVS。TCP 8883 上采用 TLS 1.2 和 MQTT 3.1.1（用户名 `bblp`），只订阅 `device/<准确序列号>/report`，必要时向 `device/<准确序列号>/request` 发 `pushall`，等订阅成功后才发。无有效报告时至多每 30 秒重试一次同步。
- 只采集 `print.gcode_state` 和 `print.mc_percent`（0–100 的整数），合并增量而不是把缺省字段当空值。断线或 90 秒无有效字段使网络状态变为不在线。忽略 MQTT 保留消息及大于 16 KiB 的报告；连续同状态快照可合并，最多保留 16 个待取快照。固件不会伪造缺失进度或结束事件。
- 实机依次核对：自动联动开始、暂停和恢复、结束与后运行、后运行期间开下一单、打印中拔网但风扇不把断线当完成。还应验证错误指纹不会进入在线状态，正确指纹恢复工作，`offline` 与断电重启后保持设置。仅通过编译不能替代这些检查。

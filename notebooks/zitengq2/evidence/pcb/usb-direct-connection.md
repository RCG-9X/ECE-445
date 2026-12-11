# 主板 USB-C 直接连电脑 — R3

## 硬件变化

J9 是主板上的 GCT USB4105-GF-A USB-C 母座，USB2 全速数据连接到 ESP32-S3 的原生 USB Serial/JTAG：

| 信号 | 主控模组脚 | 板上连接 |
|---|---|---|
| USB D− | U1-13 / GPIO19 | J9 A7/B7 → U8 I/O2 → R54 22Ω → GPIO19 |
| USB D+ | U1-14 / GPIO20 | J9 A6/B6 → U8 I/O1 → R55 22Ω → GPIO20 |
| CC1 / CC2 | 不接 MCU | 各自单独 5.1kΩ 到 GND，支持正常 C→C 连接；不互相短接。 |
| USB VBUS 5V | 不接系统电源 | 只接 USB ESD 保护 U8 的 VBUS 和 C67；与系统 +5V、+3V3 分开。 |
| GND / 插座壳 | GND | 与主板及实验室电源负极共地，不是隔离式 USB。 |

不需要 CP2102、CH340、外置 USB 转串口板、外部 USB PHY 或另一个 ESP32。J5 仍保留为可选 UART0 维修口；正常使用不需要购买其转换器。

## 首次使用

1. 按 BRINGUP_AND_TEST.md 先检查焊接、极性、短路，限流给 J1 提供稳压 12V，确认 5V 和 3.3V 正常。**只插 USB 而不接 12V，主板不会启动。** 首次检查不接电机/视觉线。
2. 用具有 USB2 数据功能的 USB-A→C 或 C→C 线，将电脑接到 J9。纯充电线不行。调试前检查实验室电源接地/负极是否可与电脑 USB 地安全共地；不能把正极接 USB 地。
3. 如尚未枚举或应用把 USB 禁用了：按住 BOOT，短按并释放 RESET，松开 BOOT；查看电脑端串口。Windows 通常显示 COM 端口，Linux 通常为 `/dev/ttyACM*`，macOS 通常为 `/dev/cu*`。首次识别/驱动安装仍须到货实测。
4. 安装并选择 ESP32-S3 开发环境。通过该 USB Serial/JTAG 端口使用 Espressif esptool 或 ESP-IDF 下载。第一次可只读取芯片 ID 来验证连接，而不是立即带电机执行投喂。
5. 下载完成后按 RESET。若串口号改变，重新选择正确的 USB 端口。

## 让日志和命令真正走 USB

ESP-IDF：`idf.py set-target esp32s3`，在 menuconfig 的控制台选项选择 **USB Serial/JTAG**（`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG`），再编译、下载、monitor。仅选择 secondary USB 日志适用于输出；双向输入控制台请设为主控制台。项目要正确配置 N8R8 的 8MB Flash / 八线 PSRAM；不要使用保留 GPIO35/36/37，不要随意烧写 USB 相关 eFuse。

Arduino ESP32：按所使用 core 版本选择 ESP32-S3、正确 Flash/PSRAM 配置，启用 **USB CDC On Boot**，选择硬件 CDC/JTAG 模式（而不是占用同一内部 PHY 的 USB-OTG/TinyUSB 模式）；上传后 `Serial` 输出才能成为 USB 日志。菜单名称随 core 版本变化，以当前官方文档为准。

主板应用必须保留 GPIO19/20 的 USB 功能。若将它们改成普通 GPIO、禁用 USB 或进入深睡眠，电脑端口会消失；BOOT+RESET 可恢复 ROM 下载。调试时先禁止自动轻睡眠/深睡眠。UART0 输出不会自动转发到 USB。

这次交付是 USB **硬件及接线修改**，不包含完整主控/视觉应用固件。运行逻辑、显示重量、设置餐次、视觉结果和故障日志还需在固件中实现。视觉 XIAO 自己的 USB-C 接口用于它自己的固件下载；主板 J9 不会自动通过 UART 给另一颗 ESP 烧录。

## 供电边界

主板 USB 不给系统供电，不能带动电机；默认也不替视觉供电。保持主板 R52 和视觉接口板 D1 不装。正常运行时主板用 12V，视觉用自身 USB 5V；与电脑的主板数据连接仍只需一根 USB。若后续希望“一个电源给整机”，那是另一项需要电源隔离/切换审查的修改，不能靠直接短接 5V 完成。

USB 5V、系统 5V 不硬并联这一连接已在 CAD 中检查，但 USB 枚举、插拔、信号质量、ESD 和各种供电顺序仍未经实物验证。此原型不声称 USB-IF 认证。

## 原厂依据

- Espressif 原生 USB Serial/JTAG（GPIO19/20，下载与控制台）：https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/usb-serial-jtag-console.html
- Espressif USB 电路检查（22/33Ω 预留建议）：https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html#usb
- ST USBLC6-2 数据手册： https://www.st.com/resource/en/datasheet/usblc6-2.pdf
- GCT USB4105： https://gct.co/connector/usb4105

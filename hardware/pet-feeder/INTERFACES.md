# 接口合同与待确认项

下表是本次主板和视觉板的明确接线。自研模块的内部器件引脚、实现方式没有确定；相应连接器为可修改的主板接口提案。

## Main ↔ Vision

Main J5 ↔ Vision J4：JST XH 6 pin，2.5mm pitch，候选 B6B-XH-A。对应线束用适配壳体/触点，禁止镜像接线。视觉供电 1A 目标；选线径、触点和长度后检查压降。JST XH 系列手册 3A 规格的条件是 AWG22，不能套用到任意线束。

| 引脚 | 网络 | 方向/用途 |
|---|---|---|
| 1 | 3V3_V | Main 独立视觉 buck → Vision |
| 2 | GND | 电源回流 |
| 3 | M_TO_V | Main GPIO17 → Vision 输入缓冲 → GPIO18 |
| 4 | GND | UART 返回参考 |
| 5 | V_TO_M | Vision GPIO17 → Main 输入缓冲 → GPIO18 |
| 6 | GND | 返回参考 |

UART：3.3V，115200，8-N-1，12 字节回复，CRC/序号/心跳由固件实现。两端 TX 有 33Ω 串阻，接收端 SN74LVC1G17 由本端供电。不是 RS-232，不能外接 ±12V 收发器。缓冲器有 Ioff 但不是理想零漏电隔离；仍需断电实测。

## 未来称重模块（Main J6，10 pin）

| 引脚 | 网络 | 合同 |
|---|---|---|
| 1 | A3V3 | 模拟供电，负载预算 TBD |
| 2 | GND | 模拟回流；布线避免电机电流 |
| 3 | 3V3_M | ADC 数字域供电，数字供电分配/隔离 TBD |
| 4 | GND | 数字参考 |
| 5 | ADC_SCLK | Main GPIO12，SPI mode 1 |
| 6 | ADC_MOSI | Main GPIO11 |
| 7 | ADC_MISO | Main GPIO13 |
| 8 | ADC_CS_N | Main GPIO14，10k 上拉 |
| 9 | ADC_DRDY_N | Main GPIO15，期望 ADS1220 的低有效 DRDY |
| 10 | GND | 返回参考 |

尚需确定：模块接插件/内部 ADC 引脚、A3V3/数字供电电流、ADC 上电与 DRDY 状态、输入保护、参考 Kelvin 感测路径、模拟/数字回流、桥线屏蔽处理。ADS1220、ADA4528-2、外部增益/滤波都没有在本工程内实现。Analog LDO 的辅助 0.1A 预算包含 LDO 地电流和 620Ω 最小负载电流，不能把完整 0.1A 分给模块。

Load Cell 外部规划：四线 `E+ / E- / S+ / S-`，端子位于未来 AFE；实际传感器线色、极性、连接器和屏蔽连接 TBD。不能按网图猜线色。

## A4988 电机电路（已画入主板）

| 主控 GPIO | 网络 | 连接 |
|---|---|---|
| 4 | M_STEP | U12 STEP16；R29=10k下拉 |
| 5 | M_DIR | U12 DIR19；R30=10k下拉 |
| 6 | M_WAKE | U12 RESET12/SLEEP14；R18=10k下拉 |
| 8 | M_DRIVE_EN | R26/Q1反相到ENABLE_N2；R17默认低 |

J7现为电机四线端子：1 OUT1A、2 OUT1B、3 OUT2A、4 OUT2B，候选JST B4B-XH-A；核对绕组对、插头方向和载流。电机供电直接来自VM_12，不再经过旧J8电源接口。A4988没有FAULT脚，也不需要外部20kHz斩波时钟。M_WAKE上升后等待2ms，STEP高/低与DIR setup/hold取≥5µs；事务内称重间隙禁用输出，保持WAKE避免相位索引复位。

## 可选无线收发接口（Main J8，6 pin；仅预留）

| J8引脚 | 网络 | 主控 GPIO / 提案 |
|---|---|---|
| 1 | 3V3_M | 电源预算和负载待定 |
| 2 | GND | 参考 |
| 3 | RF_RX_DATA_TBD | 7，未来接收数据/状态输入 |
| 4 | RF_RX_EN_TBD | 9，未来接收控制输出 |
| 5 | RF_TX_DATA_TBD | 10，可选发射数据输出 |
| 6 | RF_TX_EN_TBD | 38，可选发射控制输出 |

只预留逻辑/供电连接器，不画收发、RF振荡、天线匹配、解调或项圈电路。没有新增RF芯片或固定协议；3.3V兼容性、有效电平、默认偏置、供电电流、协议和实际连接器均需以后冻结。RF载波不能直接接GPIO。项圈发射器的电源和本地控制接口待其设计时另定。BLE仍是当前功能基线，J8不用时固件保持这些引脚为高阻；启用替代方案前重新定义并验证行为。

## 相机（Vision J5，20 pin，物理连接器 TBD）

这是逻辑适配头定义，不是任何具体 OV2640 FPC 的编号。裸传感器不能直接接上。

| 引脚 | 网络 | Vision GPIO |
|---|---|---|
| 1 / 2 | 3V3_V / GND | 模块供电/地 |
| 3–10 | CAM_D0–D7 | 4–11 |
| 11 | CAM_PCLK | 12 |
| 12 | CAM_VSYNC | 13 |
| 13 | CAM_HREF | 14 |
| 14 | CAM_XCLK | 15，经 33Ω |
| 15 / 16 | CAM_SDA / CAM_SCL | 1 / 2 |
| 17 | CAM_PWDN | 16，10k 上拉 |
| 18 | CAM_RESET_N | 21，10k 下拉 |
| 19 / 20 | GND / GND | 返回参考 |

必须确认：模块准确型号、针脚/排线方向、板载稳压器、各 I/O 电压及 VOH/VIH 最差值、SCCB 已有上拉、RESET/PWDN 极性、XCLK 范围、峰值电流及上电时序。文档要求带板载传感器电源调节的模块；这不自动证明 DVP 与 SCCB 都是 3.3V 兼容电平。需要电平转换时在适配板或接口页加入有证据的转换电路，再重新 ERC。

## MCU 引脚约束

两颗 MCU 都将 GPIO19/20 专用于原生 USB，GPIO43/44 用于 UART0，GPIO39–42 用于 JTAG。GPIO0 保留 BOOT；GPIO45/46 以 10k 拉低；GPIO3 不连接外设以保留默认 strap。N8R8 的 GPIO35/36/37 属于 PSRAM 保留引脚，本次均有理由明确的 NC。完整模块物理引脚与网络映射见 `pin-allocation.csv`。

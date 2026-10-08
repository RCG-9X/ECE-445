# 工程依据、计算与限制

所有电路为设计候选；下列计算不是实测结果。项目保留两 MCU、独立视觉处理和闭环称重/一次事务架构。本次恢复 A4988 电机驱动 IC 及外围；称重与 BLE 替代无线收发内部电路按用户指示保持 undrawn，仅预留接口。

## 电源

采用文档的 12V/4A 外部适配器、独立 3.3V/1A 数字支路与 5V/0.1A 辅助支路。按文档电机 28.8W 上界、两路数字各 3.3W、辅助 0.5W、逻辑 1W，以及 85% buck 效率假设：

`Iin = 28.8/12 + 2*(3.3/(12*0.85)) + 0.5/(12*0.85) + 1/12 = 3.18A`。

85% 是预算假设，特别在辅助轻载状态不能当作保证值。满载、电机斩波和相机/无线并发的实际输入电流、启动冲击及温升需要测量。

| 方案 | 计算/作用 | 本次选择及代价 |
|---|---|---|
| 12V 直接 LDO 到数字 3.3V | 1A 时每路耗散 `(12-3.3)*1=8.7W` | 不采用；两路 buck 降低热负担 |
| 固定输出 AP63203 / AP63205 | 反馈直接接输出，无反馈分压误差/开路支路 | 采用；分别完整画出 BST、L、输入输出电容；布局仍决定 EMI/稳定性 |
| 串联二极管反接保护 | 3.18A 时损耗 `3.18*Vf`，Vf 依器件/温度 | 不采用；选反向安装 P-MOS，减少稳态压降 |
| IRF4905 反接 PMOS | 参考 25°C、VGS=-10V、RDS(on) 最大 0.02Ω：约 `3.18²*0.02=0.202W` | 采用；热态电阻、插拔和门极钳位动态仍需验证 |
| TVS + 保险丝 | 吸收有限瞬态；保险丝必须与适配器限流/TVS I²t 配合 | 采用；不宣称能无限承受持续过压 |

3.3V buck 取 6.8µH；以 12.6V、1.1MHz 的 CCM 初估：
`ΔIL = Vout*(1-Vout/Vin)/(L*f) = 0.326A`，1A 时 `Ipeak≈1.163A`。
5V 辅助取 4.7µH，估算 `ΔIL≈0.583A`；0.1A 轻载会进入不同工作模式，不能把 CCM 公式当作轻载波形预测。电感饱和额定选择还要覆盖 IC 限流/启动角落；本次要求候选 Isat≥5A，但尚未给出未核实的真实电感料号。精确 DCR、温升和封装 TBD。

每路 buck 使用 2×10µF/50V 输入、3×22µF/25V 输出及 100nF BST。必须从所选电容 DC bias 曲线确认有效输入≥10µF、输出≥44µF，不能以标称总和代替。已补齐 [Diodes 完整数据手册 DS41326 Rev3-2（2024-11）](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf)：EN 可直接接 VIN；输入工作范围 3.8–32V；固定 3.3V 输出在 CCM 下为 3.27–3.33V；高侧峰值限流最大 3.1A、低侧谷值限流最大 3.9A。所选 Isat≥5A 是覆盖限流角落的候选要求，不是已购买电感的规格。

完整手册 Table2/3 的典型电感为 3.9µH/4.7µH；应用章节允许约 2.2–10µH。3.3V 保留 EVB 的 6.8µH 起点以降低纹波，仍需检查负载瞬态；5V 采用完整手册的 4.7µH。这也解决了旧 EVB 指南文字与 BOM 电感值不同的来源问题。电感 DCR、有效容量、稳定性、温升和瞬态最终由准确料号及台架验证决定。

模拟电源采用 TPS7A8300RGWR 的 ANY-OUT：`0.8+0.1+0.8+1.6=3.3V`，无外部反馈比值误差。输入 5V，NR/SS 10nF、FB→OUT 10nF、两只 47µF 输出；需核实有效电容。它在规定条件下的整体输出误差可达 ±1%，因此对文档“含瞬态 ±1%”目标没有完整最差值余量。必须实测并采取必要的器件筛选/更严格精度方案，不能以 ERC 宣称满足。

620Ω、1% 常驻负载的最小电流为 `3.3*0.99/(620*1.01)=5.217mA`，覆盖数据手册精度条件的 5mA 最小负载。其典型功耗约 17.6mW。5V/0.1A 辅助预算扣除此电流及 LDO 地电流后，未来称重模块能用的电流小于 0.1A，须在接口冻结时重算；LDO 典型压降耗散按实际负载 `1.7*Iload` 计算。

## 控制、RTC 与接口

EN 的 10k/1µF 和 BOOT 手动按键采用 Espressif 推荐起点。慢上升、电源抖动、快速断电复电情况下仍需复位时序测量；只有失败才增加监督器，避免无收益复杂化。

RTC 选 DS3231MZ+ 的 8 引脚封装。RST 自带上拉，不接外部上拉或 MCU EN。CR2032 是主电池，不添加充电路径。I²C SDA/SCL 的 2.2k 上拉在 100pF 假设下给出 `tr≈0.8473*2.2k*100pF=186ns`，在 400kHz 的 300ns 目标以内；允许总电容约 161pF，须实测。3.3V 时上拉电流约 1.5mA，不把任意总线长度视为可行。

UART 采用接收端 SN74LVC1G17 而不是直连，收益是减少异步断电时的输入倒灌；其 Ioff 有非零上限。33Ω 发送串阻控制边沿而非改变波特率。12 字节、每字节 10 位在 115200 波特率下用时 `120/115200=1.042ms`。CRC、序号、心跳和视觉失联策略属于固件，原理图不会自动实现。

原生 USB 使用模组固定 GPIO19/20、22Ω 串阻及 USBLC6-2SC6。USB VBUS 没有接到板上稳压输出。UART0 RX 另有断电缓冲，EN/BOOT 的外接编程信号限制为开漏。此设计不承诺任意外部编程器都不会倒灌；P5 必须覆盖实际编程器、USB-only 和 adapter-only 测试。视觉自供电 USB 连接/枚举条件也需实际固件验证，必要时利用未分配 GPIO 增加 VBUS 检测。

相机仅给出受控 GPIO 分配和逻辑接口。确认具体模块的电压/时序后才能宣称摄像头电气兼容。没有因摄像头未确定而更换 N8R8 或占用 GPIO35–37。

## 一手资料与证据定位

| 器件/事项 | 资料与定位 | 使用范围 |
|---|---|---|
| ESP32-S3-WROOM-1 | [Espressif v1.8](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf)，Table1-1、Table3-1、启动配置章节 | N8R2/N8R8、模组引脚、PSRAM 保留脚、strap |
| EN/USB | [Espressif schematic checklist](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html) | 推荐 RC、原生 USB 管脚及串阻 |
| DS3231MZ+ | [ADI Rev7](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231M.pdf)，第7页 Pin Description、备电章节 | 8脚引脚、开漏 IRQ、RST 内部上拉、备电 |
| AP63203 | [Diodes EVB guide](https://www.diodes.com/assets/Evaluation-Boards/AP63203-EVB-User-Guide.pdf)，第2–4页 | 引脚、固定 FB、BST、电感和电容起点 |
| AP63205 | [Diodes EVB guide](https://www.diodes.com/assets/Evaluation-Boards/AP63205-EVB-User-Guide.pdf)，第2–4页 | 5V 独立支路；文字/BOM 电感差异记录 |
| AP6320x 完整数据手册 | [Diodes DS41326 Rev3-2](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf)，第2、4–5、11、13–17页 | 引脚、EN 直连 VIN、工作/绝对额定、限流角落、CCM 输出精度、L/C、封装和订货号 |
| TPS7A8300RGWR | [TI SBVS197F](https://www.ti.com/lit/ds/symlink/tps7a8300.pdf)，第4–7、19、24、40–42页 | 全部引脚、ANY-OUT、最小负载、精度、RGW0020A EP3.15mm |
| IRF4905PbF | [Infineon Rev2.1](https://www.infineon.com/assets/row/public/documents/24/49/infineon-irf4905-datasheet-en.pdf)，额定值/电气特性/封装 | D/S/G、参考导通损耗；热态及瞬态待验证 |
| SMBJ15A | [Littelfuse SMBJ](https://www.littelfuse.com/assetdocs/littelfuse_tvs_diode_smbj_datasheet.pdf) | VRWM15V；脉冲钳位依电流与波形，不是固定最大系统电压 |
| BZT52C12 | [Diodes datasheet](https://www.diodes.com/_files/datasheets/ds18004.pdf) / [器件页](https://www.diodes.com/part/view/BZT52C12) | SOD123、12V 门源钳位候选；低电流/瞬态性能待检 |
| SN74LVC1G17DBVR | [TI RevY](https://www.ti.com/lit/ds/symlink/sn74lvc1g17.pdf)，Pin Configuration、Recommended Conditions、Electrical Characteristics | DBV 引脚、输入容限、Ioff、去耦 |
| USBLC6-2SC6 | [ST](https://www.st.com/resource/en/datasheet/usblc6-2.pdf)，引脚/应用连接 | 两组直通信号脚、VBUS/GND |
| JST XH | [JST 系列手册](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf)，第1页及头座尺寸 | 2.5mm / 3A(AWG22)；具体 legacy 型号和线束仍需采购复核 |

供应商库存、价格和实验结果均未编造。PCB 阶段还需核对原理图到焊盘、热焊盘、天线净空、回流路径和制造规则。本次不运行 DRC，因为没有 PCB。

## A4988 修订（2026-10-07）

U12 为 A4988SETTR-T 裸 IC，ET QFN28 + EP29；两个内部 H 桥和电流调节由 IC 实现。R22/R23 各0.10Ω、1%、0.5W；R24/R25 为29.4k/10k、0.1%，来自3V3_M。VREF=0.83756V，ITripMAX=VREF/(8Rs)=1.04695A；全步每相名义电流为70.71%，约0.740A。外部电源±5%、分压0.1%、分流1%的组件上限约1.112A，未包括芯片误差与瞬态。数据手册电流精度条件为VREF=2V，不作为0.838V处的保证。相峰≤1.2A和载荷转矩必须实测。

MS1/2/3与ROSC接地。C35/C36各100nF为充电泵外围，C37为220nF VREG去耦；C38为VDD去耦，C39/C40为VM陶瓷/电解，C41为REF旁路。Q1=MMBT3904LT1G，R26基极10k、R27 ENABLE上拉10k、R28基极下拉100k。R17默认M_DRIVE_EN低，R18默认M_WAKE低；M_DRIVE_EN高才把ENABLE_N拉低。RESET/SLEEP共用M_WAKE，首次STEP前等待2ms。STEP高/低和DIR建立/保持都取≥5µs。事务内称重间隙仅关闭ENABLE，保留WAKE，以免复位translator。

A4988无FAULT输出；删除了外部相方向/斩波时钟/未定义故障输入，不声称自研比较器锁存保护。内部热/欠压/短路保护不能替代实际PCB热设计和系统故障处理。所选标准库QFN候选EP3.1mm，需对照Allegro推荐land3.15mm和stencil/thermal要求后冻结；EP必须焊接。

一手资料：[Allegro A4988 Rev8](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf)，p1外围、p4电气/精度条件、p6时序/全步、p9电流/ROSC、p10 sleep/protection、p12布局、p18引脚、p19封装；[onsemi MMBT3904](https://www.onsemi.com/download/data-sheet/pdf/mmbt3904lt1-d.pdf)，p1 SOT23 B/E/C引脚。

J6仅预留称重SPI/电源；J8仅预留可选无线3.3V逻辑/电源。未绘制模拟称重链、RF振荡/调制/接收/天线匹配或项圈电路。接口为提案，不宣称已确定协议、范围或无线识别。

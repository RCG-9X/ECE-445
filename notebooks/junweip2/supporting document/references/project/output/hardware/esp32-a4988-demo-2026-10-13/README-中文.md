# ESP32-S3 面包板喂食器｜独立运行接线与操作指南

更新 2026-11-30。正式运行由主控通过 USB 直读 34461A，计算重量、运行定时和控制 A4988。电脑只用于称重标定、烧录和调试。原故障 PCB 脱离系统并保持断电。本文与 [恢复方案](../../../Feeder_Breadboard_Recovery_Plan.md) 是现行版本。同目录早期《面包板集成版》是历史草稿，运行架构以本文为准。旧 A4988 文档存档见 [原文备份](README-%E4%B8%AD%E6%96%87.backup-2026-11-30.md)。

**已报告可用**为 A4988 电机、Pluto BLE、双 ESP32 UART、Wi-Fi 和 Vision。**待实验**为称重标定、开发板 Host 角色/VBUS、34461A 实机 USBTMC 互通、各功能同时运行和脱离电脑后冷启动。**待实现**为主控仪表采样/换算、NTP、NVS 防重复及闭环联锁。

## 1. 完整系统与独立供电

```mermaid
flowchart LR
    P5[独立稳压 5 V] -->|E+ / E−| LC[TAL220B]
    LC -->|S+ / S−| DMM[Keysight 34461A]
    AC[实验室市电] --> DMM
    DMM <-->|USB-B 到原生 USB Host：USBTMC / SCPI| ESP[主控 ESP32-S3]
    USB[独立 USB 5 V] -->|UART 桥接口供电| ESP
    ESP -->|STEP / DIR / 低有效 EN，3.3 V| A[A4988 StepStick]
    P12[限流 12 V] -->|VMOT / GND| A
    A --> MOTOR[步进电机 / 绞龙]
    ESP <-->|3.3 V UART / 共地| X[XIAO ESP32S3 Sense + 本地相机]
    ESP <-->|BLE| P[Pluto reply v2]
    ESP <-->|Wi-Fi| N[NTP 与现有上报端]
```

| 起点 | 终点 | 电压和方向 | 接线要求 |
|---|---|---|---|
| 独立 USB 稳压电源 | 主控标 `UART` 的 USB 桥接口 | 5 V → 主控 | 先按实板型号核实该口供电路径。烧录/调试时可换成 PC 数据线，正式运行只接独立电源 |
| 主控原生 Host USB-C | 34461A 后面板 USB-B | 5 V VBUS 由 Host 提供，USB 数据双向 | 预定 USB 2.0 Type-C 公对 Standard-B 公，B 端 Pin 1 VBUS、2 D−、3 D+、4 GND 由线缆直接连接；先通过 §4 确认 CC、VBUS 和角色 |
| 34461A 电源线 | 34461A 后面板市电入口 | 仪表自身供电 | 使用原电源线及保护接地，USB VBUS 仅为 USB 接口供电/连接条件 |
| 独立稳压 5 V | TAL220B 激励端 | 5.00 V → 称重桥 | 独立支路；不从 ESP32 3V3 或 USB VBUS 取电，保持标定时设置与布线 |
| 限流电机电源 | A4988 VMOT、功率 GND | 暂定 12 V → 电机支路 | 功率地用可靠短线直接回电源负端，主控并入共同的信号参考。保留 §2 近端电容 |
| XIAO 的独立 USB 电源 | XIAO USB-C | 5 V → 视觉端 | 主控和 XIAO UART 共地，电源正极各自独立，不互接 3V3/5V |
| Pluto 原独立 5 V 电源 | Pluto 电源口 | 5 V → Pluto | 使用已有 reply v2 自启动配置，保留工作天线。主控与 Pluto 只走 BLE |

DMM 的保护地保持原样，USB 线自带信号地。称重激励负端没有必要额外绑到 ESP32 或电机地，DMM 的输入 LO 也不额外短接到 E− 或保护地。先核对台式电源负端与保护地的关系，避免重复地线。软件和低压逻辑通过后才送 VMOT，关机时先停电机、关 VMOT，再关各路逻辑电源。电机不带电插拔。

## 2. 已有 A4988 接线与独立电机检验

**保留 GPIO4→STEP、GPIO5→DIR、GPIO8→低有效 EN、全部拨位和绕组接法。** 工作区的 `A4988BasicDemo.ino`、`PlutoBleReceiver.ino` 和 `PlutoBleQuery.ino` 均用该映射。旧 PCB 的 6/7/15 高有效 RUN 版本不用在 StepStick 上。

### 2.1 上电前所需物品与证据

- ESP32-S3 开发板、USB 数据线、Arduino IDE。
- HiLetgo A4988 模块，排针焊接可靠；模块正反面清晰照片。
- 四线双极步进电机；铭牌或购买资料能确认额定每相电流、步距角。
- 与驱动和实际电机适配的外部电源，本方案暂定 12 V；优先实验室可限流电源。
- 万用表、面包板或可靠转接座、短接线、可靠电机接头。
- VMOT 附近电解电容：建议 100 µF/35 V；12 V 原型至少 47 µF、耐压至少 25 V，注意极性。它不能保证消除所有电压尖峰。
- ENABLE 至 VDD 的 10 kΩ 上拉；STEP 和 DIR 各一只 10 kΩ 下拉。
- 确認 VDD 的本地 100 nF 去耦；模块已有合适去耦时不必重复。
- 温度计/热电偶用于温升验收；示波器或逻辑分析仪用于信号时序验收。有条件再补齐，不把未测的项目标成通过。

模块朝向必须按实物丝印核对，不能依据 PCB 颜色、网络图片或电位器位置判断。插入面包板前检查不会把两侧引脚接到同一导电排。电机供电回流从驱动直接返回电源负端，避免经由 ESP32 的小信号地线承担绕组电流。

### 2.2 StepStick 接线表

电机单测只连接 ESP32-S3 开发板、A4988 StepStick、四线步进电机和外部限流电源。ESP32 的 USB 供电方式见 §1，外部电机电源暂按 12 V，须确认模块、电机与限流设置后再上电。

下面按 A4988 模块上印的名字接线，不按“从上往下第几脚”猜位置。现在没有实物照片，尚不能确认你这块 HiLetgo 的左右排针朝向。

ESP32 的 GPIO4 指板上标有 4、IO4 或 GPIO4 的引脚，GPIO5 和 GPIO8 同理；数字是 GPIO 编号，不是排针顺序。若实物确为 Espressif ESP32-S3-DevKitC-1 v1.0，官方表中 GPIO4/5 分别位于 J1-4/J1-5，GPIO8 位于 J1-12；其他品牌或版本不要套用这些物理位置。当前程序使用 STEP=GPIO4、DIR=GPIO5、ENABLE=GPIO8。

**A4988 的 EN 和 ESP32 开发板的 EN 不相连。** A4988 的 EN 控制电机驱动；ESP32 的 EN 控制芯片复位。本演示把 A4988 EN 接 GPIO8。

| A4988 模块上印的引脚 | 具体接到哪里 | 用什么线 / 作用 |
|---|---|---|
| VDD | ESP32 开发板的 3V3 引脚 | 一根跳线，逻辑供电 |
| VDD 旁 GND | ESP32 开发板的 GND；加入公共地 | 一根地线，逻辑参考 |
| VMOT | 外部电源正端 +，暂定 +12 V | 电机供电线，不接 ESP32 的 3V3/5V |
| VMOT 旁 GND | 外部电源负端 -；加入公共地 | 功率回流线，直接回电源负端 |
| STEP | ESP32 的 GPIO4 | 一根跳线；该点另接 10 kΩ 至 GND |
| DIR | ESP32 的 GPIO5 | 一根跳线；该点另接 10 kΩ 至 GND |
| ENABLE / EN | ESP32 的 GPIO8 | 一根跳线；该点另接 10 kΩ 至 3V3/VDD；LOW 驱动，HIGH 释放 |
| RESET / RST | SLEEP 引脚，并接 3V3/VDD | 短跳线，保持 HIGH 退出复位 |
| SLEEP / SLP | RESET 引脚，并接 3V3/VDD | 短跳线，保持 HIGH 正常工作 |
| MS1 | 公共 GND | 一根短跳线 |
| MS2 | 公共 GND | 一根短跳线 |
| MS3 | 公共 GND | 一根短跳线；三个均 LOW 为整步模式 |
| 1A | 电机第一组绕组的第一根线，临时标记 A1 | 电机线，不能根据颜色猜  原记录线色：红。 |
| 1B | 同一组绕组的第二根线，临时标记 A2 | 电机线；A1 与 A2 必须属于同一绕组  原记录线色：蓝。 |
| 2A | 电机另一组绕组的第一根线，临时标记 B1 | 电机线  原记录线色：绿。 |
| 2B | 另一组绕组的第二根线，临时标记 B2 | 电机线；B1 与 B2 必须属于同一绕组  原记录线色：黑。 |

A1/A2/B1/B2 是给你实际电机线做的临时标签，不是已知线色。断电测出两组绕组后再贴这些标签。电机的四根线只接 A4988 的四个输出，不接 ESP32 GPIO、GND 或电源端。

**公共地怎么接：** ESP32 GND、A4988 两个 GND、外部电源负端电气上连通。电机功率回流从 A4988 的 VMOT 旁 GND 直接接电源负端，ESP32 GND 再接到同一地节点；不要让电机回流穿过 ESP32 板或一根细小的 ESP32 地跳线。

**电容怎么接：** 100 µF/35 V 电解电容的正极接 VMOT，负极接 VMOT 旁 GND，尽量贴近模块。负极通常标有条纹，仍须核对实物。电容是跨接在电源两端，不串在电源线中。

**三个 10 kΩ 电阻怎么接：** GPIO 到模块直接用导线；电阻是该信号点额外接出的支路，不串在 GPIO 与模块之间。

```text
ESP32 GPIO4 ───┬──── A4988 STEP
              └── 10 kΩ ── GND

ESP32 GPIO5 ───┬──── A4988 DIR
              └── 10 kΩ ── GND

ESP32 GPIO8 ───┬──── A4988 ENABLE
              └── 10 kΩ ── 3V3（A4988 VDD）

ESP32 3V3 ────┬──── A4988 VDD
              ├──── A4988 RESET
              └──── A4988 SLEEP

电源正端 + ───┬──── A4988 VMOT
              └──── 电解电容 +
电源负端 - ───┬──── A4988 VMOT 旁 GND
              ├──── 电解电容 -
              └──── 公共地（含 ESP32 GND 与 A4988 逻辑 GND）
```

先在断电状态完成接线与核对。模块采样电阻和电机额定相电流目前仍未知；下面的限流辨识与设置步骤完成前，不给电机上电运行。

### 2.3 断电确定绕组

1. 断开 USB 和外部电源，确认 VMOT 电容已放电；电机四根线从驱动断开。
2. 万用表电阻档测所有线对。属于同一绕组的两根线之间有稳定有限电阻；不同绕组之间应不导通。
3. 标记两组，并记录各组电阻。只按这些结果接 1A/1B、2A/2B，不按线色猜测。
4. 绕组电阻只能帮助分组和检查异常，不能单独确定额定电流。

### 2.4 核对已有 VREF，换件时重新限流

Allegro A4988 的关系为 I_trip,max = V_REF/(8 R_s)，整步模式两相各约为 0.7071 I_trip,max。须核对实物确为对应芯片、两个采样电阻及模块电路后使用。R050 通常表示 0.050 Ω，R068 表示 0.068 Ω，R100 表示 0.100 Ω；标记读不清时不能猜。普通两线万用表在板测量毫欧级电阻不足以可靠识别它们。

保持已经正确设置并有记录的 VREF；本指南不指定新的值。后续初始电流应低于已确认的电机额定相电流，并在模块散热能力以内；计算 V_REF = 8 R_s I_trip,max。不要把最终 PCB 的 0.838 V 参考直接用于未知版本的 StepStick。

确认模块说明允许相应调节方式后：

1. 断电，先不接电机；ENABLE 保持 HIGH，停止 STEP。
2. 核对正负极、电容和模块朝向，再用限流电源给正确的 VDD/VMOT 供电。
3. 万用表直流电压档：黑表笔夹住 GND，红表笔测已确认的 VREF 测试点。电位器金属顶部是否就是 VREF 必须核对，不能假定。
4. 用绝缘调节工具小幅调节并重新测量；没有绝缘工具时断电调节、再上电测量。不要假定顺时针必然增大，也不要强转到底。
5. 达到计算值后断开两路电源，确认 VMOT 电容放电，再接电机。
6. 短时低速运行并检查温升、电源是否仍处于稳压状态。电源输入电流不等于绕组电流，不能用它校准绕组限流。

没有确认额定电流或模块关键参数前，停在断电辨识阶段。供电后不得插拔电机、切换绕组或插入电流表。电机不转时先查接线与速度，不能盲目提高电流。

USB 只供主控逻辑时，先确认 STEP 低、EN 高、驱动 VDD 约 3.3 V。再接通限流 VMOT，先空载短动确认转向、停止、超时和复位默认禁用，记录现有 VREF 与温升；接绞龙先空料测试并装护罩。

独立电机测试打开 [A4988BasicDemo.ino](A4988BasicDemo/A4988BasicDemo.ino)；下面是现有码的台架命令，开发用串口以 115200 baud、New Line 操作。独立测试结果见 [verification](verification/)。

串口波特率 115200：

| 命令 | 行为 |
|---|---|
| `f` | DIR=HIGH，发出 200 个整步脉冲后释放 |
| `r` | DIR=LOW，发出 200 个整步脉冲后释放 |
| `f 5` / `r 3` | 指定正转/反转时长，整数 1～15 秒 |
| 1 / 2 / 3 | 后续运动请求速度 50 / 100 / 200 步每秒 |
| s | 运动时停止并释放绕组；闲置时保持释放 |
| t | 空载、已验证温升条件下进行正向 15 秒超时测试 |

上电不自动运动。等待上一条运动命令打印 DONE 后再发送 f/r 或速度命令；运行过程中只接受 s，其余输入被丢弃。STEP 高电平 5 µs；独立电机 sketch 为阻塞式台架程序，实际速度仍需测量。默认 200 步仅在电机为 1.8°、整步模式、无失步时等于一圈。

可用 moveSteps(direction, steps, frequency) 改变命令步数，例如 50 步；DEMO_STEPS 为 f/r 默认步数。默认允许 50–200 步每秒。串口日志记录的是命令脉冲数，不是编码器位置。ENABLE=HIGH 释放保持力，转子可能因负载移动；需要保持力的工况应另行评估。

每条命令有约 15 秒的软件运行上限；在本程序的调度下，退出可能晚一个步周期及少量执行时间，演示验收允许到 15.05 秒。该上限依赖固件持续执行；没有独立硬件计时关断。它也不是最终整餐累计 15 秒的预算实现。

### 2.5 电机故障定位

| 现象 | 区分办法 |
|---|---|
| 只抖动不转 | 断电重测绕组配对；检查某一相是否断线或接触不良 |
| 完全没反应 | 测 VDD/VMOT、公共地、EN 低有效、RESET/SLEEP 高，及 STEP 是否有脉冲 |
| 供电进入限流、ESP32 重启 | 测驱动端电压及地线回流，检查电源能力、接触和去耦；电源限流不是绕组限流 |
| 空载也无力 | 在正确配对和低速条件下核对额定相电流、Rs 与 VREF；不要直接增大电流 |
| 运行一段时间停、冷却后恢复 | 可能热保护；测温和电源电压，以区别热关断与掉电 |
| 低速正常、高速失败 | 先降低频率；启动加速度、共振、负载及电压/电流均可能相关 |
| 空载成功、接机械后失败 | 检查摩擦、对中和所需转矩；不能用大电流硬顶 |
| STEP 数正确但轴角度错误 | 检查微步设置、步距角、轴释放/滑动与失步；命令步数不能证明实际运动 |

## 3. 阶段一｜TAL220B 独立标定

此步骤由一名组员完成，ESP32、电机与称重台架暂不连接。线色来自 [TAL220B 规格书](https://cdn.sparkfun.com/assets/e/5/f/5/6/TAL220B.pdf)，按手头实物型号与线标核对。

| 起点 | 终点 | 电压 / 方向 | 外围与接法 |
|---|---|---|---|
| 独立稳压电源 `+` | TAL220B `E+ / EXC+` 红 | 5.00 V，电源 → 桥 | 断电接线。约 1 kΩ 桥的理论电流约 5 mA，核对实物后可从 10 mA 限流起步 |
| TAL220B `E− / EXC−` 黑 | 同一电源 `−` | 激励回流 | 单独回本电源 |
| TAL220B `S+ / A+` 绿 | 34461A 前面板 `INPUT VΩ HI` | mV/µV 级差分信号，桥 → DMM | 短线，和 S− 绞合并远离电机线 |
| TAL220B `S− / A−` 白 | 同组 `INPUT VΩ LO` | 差分信号参考，桥 → DMM | 选择 `Front` 输入，不用 `SENSE HI/LO`、电流孔或通电电阻档 |

1. 固定传感器底座端，受力端装碗，中段可挠曲，碗和线缆不能由外壳承重。预热后测桥端激励。仪表以 DCV、100 mV 固定量程、10 NPLC、Auto Zero ON 起步，固定输入阻抗（可用 HighZ），关闭仪表相对值/Null。对 HI−LO 原始值直接标定。
2. 从装好的空碗（净重 0 g）到多个已知质量点，逐次加载/卸载，记录稳态差分电压、重复读数和加砝码时刻。可用电脑记录和拟合 `V_diff = k × Weight + b`，单位为 V、g、V/g、V。保留斜率符号，记录独立验证点。
3. 用未参与拟合的砝码重点验证 5 g、10 g、20 g 变化，记录偏差、重复性、回零/随时间漂移和响应时间。5 kg、标称 1 mV/V 的桥以 5 V 激励理论约 1 µV/g。10 NPLC 在 60 Hz 的积分单项约 167 ms，读取还包括自动调零和传输。不能据此宣称达到 10 SPS、0.5 g 准确度或任何实测响应时间。
4. 冻结已验证的激励电压、受力装配、接线、量程、NPLC、Auto Zero、输入阻抗和采样方法。正式固件写入实测 k/b、仪表序列号、设置/标定版本、有效质量/电压范围和后续验证出的稳定门限。运行按 `Weight = (V_diff − b) / k`。激励、机械或 DMM 设置改动后需重新复核，不能中途对残粮去皮。

## 4. 阶段二｜核对主控 USB Host 与 VBUS，再接 34461A

[本项目烧录记录](usb-bringup-f7f5cdb1/REPORT-%E4%B8%AD%E6%96%87.md) 只确认 ESP32-S3 v0.1、8 MB Flash、2 MB PSRAM 和 `303A:1001` 原生 USB 设备模式。IDE 选择 `ESP32S3 Dev Module`，旧记录中的 `W8R2` 与 USB 枚举都不能识别实板品牌/版本，两个 USB-C 先按丝印和实物核对。官方 DevKitC-1 参考板使用双 Micro-USB，Espressif 说明其 VBUS 只向板内供电，故不能把该参考板的连接器、供电路径或电阻配置推断成手上的实物。 [官方 DevKitC-1 参考](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.0.html) · [Espressif VBUS 说明](https://github.com/espressif/esp-dev-kits/issues/71)

| 项目 | 确认可用的条件 | 未通过时 |
|---|---|---|
| UART 桥口 | 只接这个口到 PC 能识别桥接芯片 COM、用 UART0 烧录和看日志。再以独立 5 V 连接同一口冷启动 | 核对板上 USB-UART 芯片、标签与实际电源路径。5 V 上电检查在 VMOT 断开时完成 |
| 原生数据路径 | 设备模式历史记录显示 USB 功能。核对原生口确实连 GPIO19/D−、GPIO20/D+。芯片 Host 是 USB Full Speed 12 Mbit/s，实机仍须成功以 Full Speed 枚举 34461A | GPIO19/20 留给 USB，避免被 GPIO、外设或原生设备模式占用。仪表的实际枚举速度、端点和配置描述符以实测为准 |
| USB-C 方向/角色 | 原生口的接口电路应能声明 Source/DFP（CC 用符合规范的 Rp，或经双角色控制器/厂商 Host 模式切到该角色）。合规 C→USB 2.0 B 数据线的 C 插头有 Rd，线不会替开发板建立 Host 供电 | 若板口固定 Rd 或只做设备/电源输入，先按实板原理图/厂商手册查是否有 Host 开关或适用的外置 Host 端口。普通 C→A OTG 头不能修复固定的板端角色，不能据接口能插就判通过 |
| 5 V VBUS | 仅用 UART 桥的正式 5 V 电源给主控上电，用合适的 USB-C 测试转接板（具备所需 CC 终端或在实际连通状态测量）测 Host 端和仪表端 VBUS–GND，确认正确连接后的 VBUS 约 5 V 且在通信负载下稳定。检查供电路径、限流和防回灌，避免直接用表笔碰 Type-C 细针 | VBUS 无或掉压时别继续接仪表。根据该板设计用适配的、限流且防回灌的独立 VBUS/Host 转接路径，或借明确有 Host 电源的板。不要把板上 5 V 盲接原生口或短接二极管；有源 hub 也需要可工作的上行 Host 和检测供电 |
| 端口选择与独立供电 | 主控原生 USB Host → 34461A **后置 USB-B Device**。仪表背后另接市电，前面板 USB-A 属于仪表 Host | 不连接两个 Host 口。若借到 USB-A Host 端口，则用现有 A→B 数据线。普通转接头是否需要，由实际接口/角色决定 |

USB Host 与 USB Serial/JTAG 共用 ESP32-S3 本机内部 PHY，因此原生口做 Host 后，**烧录和调试日志移至 USB-UART 桥**。兼容性试编使用 `ESP32S3 Dev Module`、`USB Mode = USB-OTG (TinyUSB)`、`USB CDC On Boot = Disabled`、MSC/DFU On Boot 禁用、可见时 `Upload Mode = UART0 / Hardware CDC`（实际选桥接 COM）；不启动 TinyUSB 的设备或 Host 栈，仅由 EspUsbHost 接管。现有 Arduino 3.3.12 在 CDC 禁用时将 `Serial` 映射到 `Serial0`。已知电机 4/5/8 和参考视觉 17/18 不与 19/20 重叠。若借用带 Host 电源开关或 USB mux 的板，重新核对其控制 GPIO，例如 Espressif 独立 USB-OTG 评估板使用 GPIO17/18 管 Host 电源/切换，会与参考 UART 映射冲突，不能直接复制其板级配置。 [USB-IF Type-C→B 接线](https://www.usb.org/sites/default/files/USB%20Type-C%20Spec%20R2.0%20-%20August%202019_0.pdf#page=80) · [ESP-IDF USB Host](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/api-reference/peripherals/usb_host.html) · [ESP32-S3-USB-OTG 评估板](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-usb-otg/user_guide.html)

## 5. USBTMC / SCPI 实现及独立测试

[EspUsbHost v2.11.1](https://github.com/tanakamasayuki/EspUsbHost/releases/tag/v2.11.1) 支持 Arduino-ESP32 的 ESP32-S3，已安装的核心 3.3.12 满足上游最低版本。其 [USBTMC 示例](https://github.com/tanakamasayuki/EspUsbHost/tree/main/examples/Vendor/EspUsbHostUsbtmcScpi) 已对 **KIKUSUI PMX18-5A 电源**验证，不能据此判定 34461A 互通。本次将发行版示例在临时目录用本机 Arduino CLI、Arduino-ESP32 3.3.12 和 §4 设置编译成功（482,129 B 程序空间、36,448 B 静态 RAM）。此结果仅覆盖上游示例的编译链接，未上传或连仪表。 Keysight 将 34461A 后置 USB 接口标为 USBTMC/488，手册示例 VID/PID 为 `0957:1A07`，接口匹配仍以本机描述符和实测回复为准。 [Keysight Truevolt 手册](https://www.keysight.com/zz/en/support/34461A/digital-multimeter-6-5-digit-truevolt-dmm.html)

- USBTMC 承载命令和响应。复用示例 `UsbtmcProtocol.hpp` 的消息头、bTag 与反码、长度和四字节对齐，以及 `UsbtmcDevice.hpp` 的 `begin()`、`write()`、`query()`。先按接口 `FE/03` 和实际 Bulk IN/OUT 显式认领接口，再用控制端点 `GET_CAPABILITIES` 查看 USB488/TermChar。SCPI 字符串封装为 USBTMC OUT，随后请求设备数据并读 Bulk IN，核对响应 tag、长度、EOM 及必要的分片。根据仪表实测确定换行、TermChar 及结束处理；`Serial` 只用于调试。
- 34461A 侧写专用 SCPI 封装（下节列文件）。不要烧录电源示例原样操作仪表：`ScpiPmx.hpp` 与示例 `connect()` 会使用电源的电压/电流/输出命令。上游 `query()` / `clear()` 可能等待，放到独立任务。上游示例的 CLEAR/端点 toggle 恢复有仪器相关取舍，不能照搬为已验证恢复策略。先保持电机禁用，通过受控的取消、清状态、重新打开接口/枚举和读回设置验证恢复。
- 先关 VMOT。电脑可通过 UART 桥读日志。DMM 上电，从前面板 `Utility → I/O Config → USB Settings` 确认 `USB SCPI = On`。用 USB Host 独立 sketch 只做枚举，记录板号、CC/VBUS、设备地址、VID/PID、速度、接口类别和两个 Bulk 端点。
- **第一条 SCPI 查询只发 `*IDN?`**，记录原始回应，确认型号字段 `34461A` 和序列号；失败先查 Host 角色、VBUS、接口或 USBTMC 会话。重复查询确认无混包、超时及截断，再进入 DCV 读取。
- 用与标定相同的参数设定仪表。例如标定采用该初始设置时，按顺序发 `CONF:VOLT:DC 0.1`、`VOLT:DC:NPLC 10`、`VOLT:DC:ZERO:AUTO ON`、`TRIG:SOUR IMM`、`TRIG:COUN 1`、`SAMP:COUN 1`。按保存配置核对 Front、Input Z（低量程 HighZ 可使用 `VOLT:DC:IMP:AUTO ON`）和 Null 关闭，并读回关键设置、查 `SYST:ERR?`；有错误先修。最后用 `READ?` 触发新的单样本，每次请求完成后再发下一次，避免旧 `FETCh?` 数据。对照面板和砝码记录电压、换算重量、端到端耗时及最大间隔。
- 模拟 USB 拔线、仪表断电、延迟和异常数值，确认主控立即撤销数据授权并在恢复后重新识别、配置和获取新测量。最后拔 PC，UART 桥换独立 5 V，从彻底断电状态启动。此流程是验收步骤，未取得实机结果。 [Keysight SCPI 和接口说明](https://www.keysight.com/zz/en/support/34461A/digital-multimeter-6-5-digit-truevolt-dmm.html) · [Keysight USB SCPI 开关](https://www.keysight.com/us/en/assets/9018-07011/release-notes/9018-07011.pdf#page=14)

## 6. 保留 BLE、UART、Wi-Fi、Vision 与 NTP 分工

| 功能 | 连接和核查 |
|---|---|
| 视觉 UART | 参考主控 GPIO17 TX → XIAO D7/RX(GPIO44)，XIAO D6/TX(GPIO43) → 主控 GPIO18 RX，GND 共接。3.3 V、115200 8N1 是旧项目参考，实际已工作接线、帧与 ACK 按在用双端程序或抓包确认，不能拿旧 CRC-8 文档/后来的 CRC-16 草案当实际协议。两端分别供电，若使用无掉电隔离的直连，断电前不要让一端继续驱动另一端 |
| BLE | 保留 `FEEDQ → PET01` 及原 RSSI 判定，BLE 只服务观察。仓库查询版默认每 2 s 查询，三轮符合条件后 NEAR 锁存暂停，整合时由观察窗口重置/结束，不从锁存推断 FAR。Pluto reply v2 有用户记录的独立供电冷启动验证。 [Pluto 记录](../../../hardware/pluto-ble-reply/README-%E4%B8%AD%E6%96%87.md) |
| Vision | 保留 XIAO Sense 相机和实际模型；预期在 XIAO 本地捕获/推理，UART 回传结果。找回实际 sketch，核对模型是否随固件或在本地存储、相机是否等待 PC 串口命令/打开监视器、是否调用 PC 推理接口。拔电脑后冷启动并以实际画面确认 UART 结果。源码缺失，尚不能确认所有这些条件 |
| Wi-Fi | 复用已运行的网络/上报，网络用普通 AP 或独立热点服务。核对不是 PC 开热点、PC 本地服务端或人工点击连接。无网络时可本地保存待上传事件，已同步且时钟仍可信时继续本地排程。重量始终来自 USB |
| NTP / DS3231 | 软件替代无需接线；Wi-Fi 后调用 `configTzTime()`，Champaign 时区用 `CST6CDT,M3.2.0/2,M11.1.0/2`。可信同步前和断电重启尚未同步时禁止自动送料。短断网只在已测的保有时间内继续，超时/跳钟暂停。时长及故障看单调时钟，不用可跳变的 NTP 时间。 [Espressif 系统时间](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/system_time.html) |

本地工作区的 `PlutoBleQuery.ino` 只有 USB 控制台和 `CAMERA_START_REQUEST ... LOG_ONLY`，没有实际 Vision UART、Wi-Fi 或模型。以团队正在运行的双端程序为集成基线并保存副本；主控与 XIAO 通讯不直接授权电机。

## 7. 后续固件文件、函数及安全策略

以下是接入位置和建议新增接口，当前源码保留原状。

| 文件或位置 | 要做的工作 |
|---|---|
| 新建独立台架 sketch，建议 `Dmm34461aHostDemo/Dmm34461aHostDemo.ino` | Arduino-ESP32 3.3.12、EspUsbHost v2.11.1、其自带的 ESP-IDF USB Host 与 FreeRTOS。用 UART0 日志验证 §5；借用 `UsbtmcProtocol.hpp`、`UsbtmcDevice.hpp`，另做 `Scpi34461a.h/.cpp`，拟定 `identify()`、`configureDcv()`、`readVoltage()`、`recover()` |
| 新集成版的 `WeightService.h/.cpp`（拟新增） | 用 USB 采样任务/FreeRTOS 队列实现 `startWeightService()`、`requestWeight()`、`takeFreshWeight()`，加载并校验 NVS 中 k/b 等参数。发布 USB 会话代号、请求编号、测量起止单调时间、校验状态和 `weight_g`。仅接受当前会话的单个有效响应。检测超时、断链、非有限、溢出、范围异常或配置错时清空授权，重连生成新会话。剔除断线前排队数据 |
| 实际主控 `setup()` / `loop()`（工作区参考 [PlutoBleQuery.ino](../../../hardware/esp32-pluto-ble-query/PlutoBleQuery/PlutoBleQuery.ino)） | 先禁用 GPIO8/EN，启动 UART0 控制台、仪表任务、既有 UART/Wi-Fi。用 `serviceSchedule()`、`serviceMeal()` 接入本地称重和时间。移除任何启动时等待 PC 主机的逻辑。USB 回调只通知状态，所有仪表等待和网络重试移出控制循环；日志缓冲满时跳过低优先级日志。主控直接消费重量结果，无串口重量文本解析器 |
| 参考 `PlutoBleQuery.ino` 的 `startMotor()`、`serviceMotor()`、`stopMotor()` 与 [ControlLogic.h](../../../hardware/esp32-pluto-ble-query/PlutoBleQuery/ControlLogic.h) 的 `MotorRun` | 保留 StepStick 低有效和现有非阻塞脉冲调度。自动启动前验证有效重量和已提交的餐次，运行中每次 STEP 前检查故障。USB 失联、重量过期/无效或运行超限调用 `stopMotor()`。若队友版有 HX711/RTC 接口，用本地重量服务/时间服务替换调用与初始化，不占用 4/5。旧 PCB 的 `FeederMainBle.ino` / `MainBoardIo.h` 另有 6/7/15、高有效 RUN，不能直接移植 |
| 调度/NVS（拟新增 `MealSchedule.h/.cpp`、`MealState.h/.cpp`） | 使用 Arduino `time.h` / `configTzTime()` 与 [Preferences/NVS](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/preferences.html)。`loadMealState()` / `commitMealState()` 保存固定计划 ID＋本地日期、结果、标定参数及版本。先写入并确认 `STARTED` 才允许首次使能；达标、跳过、故障分别记 `DONE`、`SKIPPED`、`FAULT`。写入失败不送料。重启中断餐标记为故障，NTP 回拨/夏令时同一餐次不重发，错过的餐不自动补投 |
| 实际 BLE/视觉接口与 XIAO 工程 | 将主控 `serviceSamples()` / `serviceRadio()` 的 NEAR 事件仅用于观察模式。复用队友已验证串口发送/解析函数，在观察阶段选择相机模式。日志中的 `LOG_ONLY` 不是相机联动。XIAO 若已本地推理，无需为称重修改模型或协议 |

**每个自动送料步段都从已稳定且新鲜的重量出发。** 到点预称重，重量已够则跳过。需要补粮时先提交餐次，执行有步数和时长上限的短步段，然后先让 EN=HIGH、STEP=LOW，等落粮和机械稳定。等待结束后发起新的 `READ?`，取一个由实测定义的稳定窗口，才决定下一段。运动期间的读数可用于确认测量连接存活，不能用于闭环决策。启动和运动中均用单调时钟检查新鲜度，故障立刻锁定本餐，不使用旧样本或回拨时钟延长有效期。新鲜度、稳定门限和超时以实测确定，尚无可用标定参数。每餐另外限制累计使能时间（设计上限 15 s）、总步数、尝试次数和总等待时间。

**断线或异常要停止送料。** USB 断开/超时、数据过期或异常时在下一步脉冲前禁用电机，记录 FAULT，禁止自动续投本餐。重新枚举必须重新核对仪表设置、标定版本和取得新样本。视觉不可用只影响观察结果，不能授权电机；重量失效禁止闭环。电机和仪表任务的有限等待、独立 VMOT 断电和复位默认禁用均要台架验证。

## 8. 调试到独立 Demo 的顺序

1. **并行**做第 3 节独立标定与第 4 节 Host/供电核对。保留已运行的固件、模型和线束记录。
2. **VMOT 关闭**，通过 UART0 看 USB Host 枚举，先过 `*IDN?` 再过 `READ?`。对照砝码和前面板确认电压/重量，记录连续读取、漂移与稳定时间。仪表链路失败就分开复测角色/供电、USBTMC、SCPI 和桥输出。
3. **验证调度和故障**。先 VMOT 关闭干跑 NTP/NVS，再做短步段加粮。用逻辑分析仪或示波器观察 GPIO8 EN、STEP，验证暂停复称、USB 中断、过期/坏样本在下一步前禁用，以及重启不重复送料。记录实际延时和重量误差。
4. **拔掉 PC 后全部冷启动**。主控 UART 桥正式供电，34461A 用自身市电，XIAO/Pluto 用独立电源。无 PC 热点、进程或串口监视器仍能自动运行一次“到点→称重→补粮→BLE/视觉观察→记录/上报”。检查上报端点与 NTP 可达，断网测已同步时的本地行为。
5. 若 Host 或小重量标定尚未过线，周二 Demo 可独立展示仪表实验与已运行模块，闭环按待验证报告。开环示范需独立秤校验并标注估算。使用台式 DMM 的课程认可和现场电源安排需确认。

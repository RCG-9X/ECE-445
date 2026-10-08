# ECE445 智能视觉辅助喂食器：原理图工程

本目录包含两个真实、可编辑的 KiCad 9 原理图工程。用 KiCad 打开以下工程，再打开同名顶层原理图；双击层级图纸进入各电路页。

- `main_control/pet_feeder_main.kicad_pro`：Main Control PCB，13 张图纸（顶层 + 12 个子图）。
- `vision/pet_feeder_vision.kicad_pro`：Vision PCB，5 张图纸（顶层 + 4 个子图）。

本阶段没有 PCB、走线或生产文件。文档中的数字指标是验收目标，尚未进行仿真或台架验证。摄像头实际模块/连接器、电感、保险丝和部分连接器仍需完成选型，因此这是可继续开发的电气设计草稿，不是可直接投板的发布版本。

## 依据和范围

用户指定的 `ECE_445_Design_Document(1).pdf` 未找到。在用户指示“继续”后，采用项目中 `ECE_445_Design_Document.pdf`（23 页，462918 字节；修改时间 2026-10-06 21:16:05），其 Table 1、Section 2.7.1/2.7.2 编号与请求一致。不能据此声称两份文件内容相同。源文件哈希和验证状态见交付报告。

已经绘制：12V 输入、保险丝、反接 PMOS、瞬态 TVS、储能/去耦；三路独立 buck（主控 3.3V、视觉 3.3V、辅助 5V）；模拟 3.3V LDO；N8R2/N8R8 模组的供电、EN/BOOT/启动电阻、USB ESD/串阻、UART0/JTAG 接口；DS3231MZ+ 与 CR2032 备用电源；跨板 UART 接收缓冲和连接器；OV2640 逻辑 DVP 接口；称重与可选无线收发电路的预留供电/信号接口；A4988 裸 IC 电机驱动和外围电路。

2026-10-07 修订：A4988 已恢复，见 `main_control/motor_driver.kicad_sch`，包含裸 IC、采样电阻、VREF 分压、充电泵/去耦、默认关闭接口、J7 四线电机输出和测试点。未绘制 HX711 替代称重 AFE/ADC 和 BLE 替代收发内部电路，只保留 J6 称重接口和 J8 可选无线逻辑接口；HX711、ADS1220 和无线前端均未实例化。BLE 保留为当前功能基线，可选无线方案尚未冻结。

## 工程约定

每条已连接引脚都有明确线段和网络标签。全局标签在各自 KiCad 工程内部跨子图连接；两个独立工程之间通过真实线缆连接，不会因为同名标签而自动成为同一 PCB。

- `3V3_M` 仅供主控数字域，`3V3_V` 由独立 buck 经线缆供视觉板，`A3V3` 仅供未来称重模拟域。
- 统一 `GND`，将来布局必须分开大电流回流与模拟测量路径，而不是让信号跨越断开的地平面。
- `M_TO_V` 是主控发、视觉收；`V_TO_M` 是视觉发、主控收。两端线缆同号接线。
- `*_TBD` 明确表示未冻结合同，不能直接当作最终自研模块接口。
- NC 用于有意不用的 GPIO、可选 RTC 输出、厂家要求悬空的 LDO 设置脚和 USB ID。厂家已定义的隐藏 NC 引脚没有再添加多余 NC 标记。每个理由记录在 `pin-ledger.json`。
- `source-spec.json` 是初始创建记录；后续 ERC 修复、PWR_FLAG 更新和文字整理通过 owner CLI 完成，并另存编辑日志。最终 KiCad 文件及导出的网表是交付依据，不能用初始 spec 覆盖现有工程。
- PWR_FLAG 仅表示实际电源来源：外部输入、反接保护后电源、buck 电感后的输出、RTC 电池、视觉板外部供电。未用 PWR_FLAG 掩盖缺失的电源电路。
- USB VBUS 不连接数字或模拟稳压器输出，板子必须外部供电才能烧录。UART0 引脚 6 只是电压参考，禁止外部烧录器从此供电；EN/BOOT 必须手动或开漏驱动。

## 符号和封装

绝大部分符号来自本机 KiCad 库。TPS7A8300 在安装库中没有对应符号，因此在 Main 工程内附带真实器件的 `Feeder.kicad_sym` 和 `sym-lib-table`；20 个引脚及 EP21 按 TI SBVS197F 第 4 页核对，封装按 RGW0020A 的 5×5mm、0.65mm pitch、3.15mm EP 核对。它不是占位 IC 方框，也不是把另一个 LDO 改名。

已赋值的封装均能在本机 KiCad 库找到。USB、电池及电解电容的封装属于明确记录的候选，需要与购买的具体料号复核；没有确定的相机、自研模块、高电流端子、电感和保险丝封装保留 TBD。原理图不等于完成生产 BOM。

## 验证和后续工作

ERC、网表、BOM、引脚表、图面预览和连接验证在 `output/hardware/pet-feeder/`（项目根目录下）。文件包内对应 `reports/`。可执行复查命令使用项目本地 `.agents/bin/kicad-tool.cmd`，不得手工搜索/修改原理图 S 表达式。

```
kicad-tool sch erc main_control/pet_feeder_main.kicad_sch -o main-erc.rpt
kicad-tool sch erc vision/pet_feeder_vision.kicad_sch -o vision-erc.rpt
kicad-tool sch netlist main_control/pet_feeder_main.kicad_sch -o main.net
```

未来修改任何现有原理图前先备份整个对应工程，包含子图、工程设置、本地库和库表。项目中已保存独立 SHA-256 备份清单，不依赖 Git 回滚。新增自研模块之后必须重新运行顶层 ERC/网表；PCB 完成后再设置板厂规则并运行 DRC。

剩余工作的优先顺序：确认相机硬件/电平和接插件；冻结称重与可选无线模块接口；确定电感/保险丝/电容的准确料号；完成模拟精度和电源台架验收；再进行 PCB 设计。详细计算和风险见 `ENGINEERING.md`，测试见 `TEST_PLAN.md`。

2026-10-07 A4988 修订的最新 BOM、引脚表、ERC/网表和图面证据见 `output/hardware/a4988-2026-10-07/`（项目根目录）；当前导出共151个元件位置（主板114、视觉板37，含18个测试焊盘）。旧 output 中其余未重导出的报告属于初始版本，不能代替本次最终报告。新增本地库为 `main_control/FeederMotor.kicad_sym`。

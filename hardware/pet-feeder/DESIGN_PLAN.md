# 当前修订：2026-10-07 A4988恢复与接口预留

A4988裸IC及外围已加入主控motor_driver页。称重HX711替代和BLE替代收发仅保留J6/J8接口，内部电路未画。主控13页、114位置；视觉37位置、连接不变；总151位置（含18测试焊盘）。最新证据见项目根output/hardware/a4988-2026-10-07/REPORT.md。以下内容保留为初始交付记录；出现排除A4988或旧电机接口时，以当前修订及最终网表为准。

# 原理图实施范围

当前项目此前没有本次喂食器 KiCad 工程。依据用户“继续”指令，使用现有 `ECE_445_Design_Document.pdf`；请求中的 `(1)` 文件名没有找到。本文档和最终交付会保留这一差异。

```
原状态：Design Document -> 尚无本次范围的电气 CAD

Main Control PCB
12V connector -> fuse -> reverse PMOS -> protected VM -> future motor power
                                      |-> 3V3_M buck -> N8R2 / RTC / logic
                                      |-> 3V3_V buck -> Vision cable
                                      `-> AUX_5V buck -> quiet A3V3 LDO -> future AFE
N8R2 <-> RTC I2C / IRQ
N8R2 <-> SPI + DRDY future weighing connector
N8R2 -> phase commands / DRIVE_EN / chop; <- future fault
N8R2 UART <-> receiver Ioff buffers / cable <-> N8R8 UART

Vision PCB
3V3_V cable -> local decoupling -> N8R8
N8R8 <-> provisional regulated-OV2640 DVP adapter interface
Both boards: EN / BOOT / straps, native USB ESD + series resistors,
             UART0 programming header, JTAG header
```

板级：两个独立 `.kicad_pro`，不设计 PCB。Main 的两路数字 buck 分别供主控和视觉板；跨板只有视觉电源、UART 和地。

图纸级：电源输入、三路 buck、模拟 LDO、MCU、烧录、RTC、跨板、预留接口分别成页。全局网络标签仅在所属工程内连接子图。实际线缆由两端连接器同号引脚定义。

区域级：IC 为锚点；去耦、上下拉和连接器按功能分组，避免一页塞满所有电路。生成后先检查功能连接，再渲染和整理文字。布局优化不允许改变网表。

明确不画自研 AFE/ADC 和 H 桥内部；摄像头准确模块、物理接口与电平仍是 TBD。需要真实型号但文档未指定的辅助器件按数据手册选候选并记录证据。没有确定的封装不冒称已经完成生产选型。

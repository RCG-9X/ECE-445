# ESP32-S3 原生 USB 通信实测记录

日期：2026-10-13。结果：原生 USB 上传和命令回复验证通过，电机测试未进行。

- 电脑端口：COM5，USB VID/PID 303A:1001，USB-Serial/JTAG。
- 芯片读取结果：ESP32-S3 revision v0.1，8 MB Flash，片内 2 MB PSRAM。没有据此确认开发板品牌或模组完整订货号。
- 开发环境：Arduino IDE 2.3.10；Espressif esp32 3.3.12；esptool 5.3.1。
- 源代码与工作区 A4988BasicDemo.ino 经换行归一化比较一致，没有改动控制逻辑。
- 编译配置：Hardware CDC and JTAG、USB CDC On Boot Enabled、PSRAM Disabled。镜像沿用 IDE 的 4 MB Flash 配置，物理 Flash 为 8 MB。
- 测试前用户确认 Arduino 串口监视器与外部 12 V 电源均关闭。

## 检查与修复

读取检查发现板上应用镜像与本次编译应用不一致，分区表一致。启动加载程序最初的比较也不一致，但其镜像头会受烧录参数影响，因此不单凭这一项断定错误。

备份覆盖范围为 0x00000000–0x00058FFF，共 364544 字节。使用 ROM 读取方式保存备份后，以设备端摘要校验确认备份一致。常规 stub 的首次大块备份读取中断，4 KB 小块读取成功；改用 ROM 读取完成备份。没有据此确定中断的根因。

按 IDE 的 flash_args 写入启动加载程序、分区表、boot_app0 和应用镜像；未执行整片擦除。所有写入均通过 esptool 数据校验，详见 upload-log.txt。代码里的 GPIO4/5/8 没有变化。

## 运行验证

通过 COM5、115200 发送 `2\n`，收到：

```text
Requested steps/s=100
```

这验证了当前程序执行和原生 USB 命令收发。未发送 f/r/t 等运动命令；不证明 STEP 实际时序、限流、接线、电机转动或温升。测试工具已关闭并释放 COM5，用户可重新打开 Arduino 串口监视器。

## 保存的证据

- manifest.json：编译参数和捕获的镜像 SHA-256。
- backup-manifest.json：Flash 备份范围、大小、SHA-256 和设备校验状态。
- before-flash-0x00000000-0x00059000.bin：上传前被覆盖区域的备份。
- upload-log.txt：实际写入和校验日志。
- runtime-test.txt：实际串口回复。
- README-before-usb-bringup.md：更新操作指南之前的副本。

下一步保持外部 12 V 关闭，完成 A4988 采样电阻、电机额定相电流、绕组配对和近端电容核对，再设置限流并开展运动测试。

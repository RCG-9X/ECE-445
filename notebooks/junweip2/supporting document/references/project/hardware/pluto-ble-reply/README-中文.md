# Pluto FEEDQ 接收与 PET01 应答版

当前修复版为 `2026-11-10-reply-v2`，与 v1 分开保留。这是独立新工程，旁边的 `hardware/pluto-ble-pet01` 原周期广播工程没有修改。ESP32 新版工程也没有改动。

本工程包含原生 ARM/Linux 程序、接收测试、默认模式切换、自启动安装和回退脚本。设备部署与运行均由用户手动执行；本机工具只做编译、回归测试和用户采样文件分析，没有通过工具连接、写入或重启 Pluto。用户实测结果和待验证事项见下方各节；整机功耗尚未测量。

2026-11-10 最终部署状态：v2 已安装到持久目录，保存的默认模式为 reply。用户已确认 Pluto 断电后重新使用独立 5 V 供电、未连接电脑数据 USB 时，仍能自动启动并向 ESP 回复 PET01。旧周期广播和应答 v1 备份保留。

## 当前修复：v2 包头筛选

用户已实测 v1 的采样与接收格式，抓取回本机的 2.4 秒原始 IQ 证实 ESP 在发 FEEDQ。实际 PDU 为：

```text
22 0D BD 8D 52 B3 B6 68 06 09 46 45 45 44 51
```

广播地址为 `68:B6:B3:52:8D:BD`，完整名字为 FEEDQ，计算并核对的 CRC 为 `EF 26 31`（白化前的传输字节表示）。首字节是 0x22，低 4 位的 PDU Type 仍为 0x2，即 ADV_NONCONN_IND。v1 错误地要求整个字节等于 0x02 或 0x42，在开始 CRC 校验之前就丢弃了这个查询。v2 在解码器与查询筛选两个位置按低 4 位判断类型；保留原始头字节参与 CRC，继续验证长度、CRC 和 AD 名称。字段定义见 [Bluetooth Core 6.1，Vol 6 Part B §2.3](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-61/out/en/low-energy-controller/link-layer-specification.html)。

对同一份 SHA256 为 `54f0a3b0a227f80ffbea03f49785d75e9d6654b2fb4fe6fe090a1d08bb5c61d1` 的实际 IQ，v1 的查询数为 0，v2 为 4；另用 NumPy 解调及 Python 去白化/CRC 独立核对这 4 个包。修复还通过了 96 种合成 IQ 组合和错误 CRC、错误频道、错误名字等回归检查。结果见 `dist/REPLY_V2_BUILD.json`。这些结果证明已修复本次捕获数据上的错误筛选；用户随后确认实际收发与独立供电自启动可工作，精确响应时间尚未定量测量。

v1 源码和 dist/pluto_ble_reply、旧发布包均保留；v2 是 `native/pluto_ble_reply_v2.c`、`native/ble_receiver_v2.h` 与 `dist/pluto_ble_reply_v2`。ESP 无需重新烧录。

已经完成 v1 安装的设备，保持 ESP 每 2 秒查询，按以下两步临时测试 v2。不会改变开机默认模式，不覆盖已安装程序：

```powershell
scp -O hardware/pluto-ble-reply/dist/pluto_ble_reply_v2 root@192.168.20.1:/tmp/
```

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh stop && chmod 755 /tmp/pluto_ble_reply_v2 && /tmp/pluto_ble_reply_v2 --input /mnt/jffs2/pet01-reply/pet01-ch37-sps4.bleiq --run --seconds 30 --gain -20'
```

先确认程序版本为 2026-11-10-reply-v2，再观察 QUERY_RX、REPLY_START/REPLY_DONE，以及 ESP 的 PET01 回复。临时测试自动结束，只有执行持久更新才会改变安装版本。2026-11-10 用户反馈此前台测试已通过，并已按下节完成持久安装与冷启动验证。当前 v2 仅隔离修复已证实的包头筛选错误；v1 已观测到的实时处理吞吐不足仍需在后续性能测试中检查，不能宣称连续实时接收率或整机节能已验证。

## v2 通电自启动：前台测试成功后执行

已经安装的 autorun 入口会调用 `/mnt/jffs2/pet01-reply/pluto_ble_reply`。此前测试的 v2 仅在 `/tmp`，会在断电后消失，因此不能只执行 set reply 就结束；需要先将已验证的 v2 装入持久目录。旧周期广播仍在 `/mnt/jffs2/pet01`，不会被本次更新替换。

1. 等待前台 30 秒测试结束，在项目根目录上传三个文件：

```powershell
scp -O hardware/pluto-ble-reply/dist/pluto_ble_reply_v2 hardware/pluto-ble-reply/dist/REPLY_V2_BUILD.json hardware/pluto-ble-reply/install_reply_v2.sh root@192.168.20.1:/tmp/
```

2. 校验并安装 v2，再保存 reply 模式并启动：

```powershell
ssh -t root@192.168.20.1 'sh /tmp/install_reply_v2.sh && sh /mnt/jffs2/pet01-reply/pluto_mode.sh set reply && sh /mnt/jffs2/pet01-reply/pluto_mode.sh status'
```

更新脚本先核对 v2、构建记录和波形的 SHA256，以及当前已安装版本和开机入口。它保留 v1 的可执行文件、构建记录、校验表和原模式于 `/mnt/jffs2/pet01-reply/backups/reply-v1/`，然后更新运行文件和校验表并执行 sync。重复执行不会用 v2 覆盖 v1 备份。脚本不强杀仍在运行的临时 v2 测试；遇到它会提示先让测试结束。只有全部安装步骤成功，后面的 set reply 才会执行。

预期看到 V2_INSTALLED、Saved default mode=reply、Reply running pid=...。这表明持久安装、默认模式和当前后台进程均已设置；断电自启动还要实际验证。

3. 检查当前后台版本和监听日志：

```powershell
ssh root@192.168.20.1 'head -n 8 /tmp/pet01-reply.log'
```

应包含 `PET01 reply build=2026-11-10-reply-v2` 和 LISTEN。此后只要 Pluto 通电，就应按保存的 reply 模式启动：先监听，收到 FEEDQ 后回复 PET01。

4. 安装命令完成后验证独立供电。Pluto 重新上电并只接标有电源图标的 5 V 供电口；ESP 暂时继续接电脑看串口。如果 ESP 已处于 NEAR_HOLD，在串口发送 q 重新开始查询。确认未连接 Pluto 数据 USB 时 ESP 仍收到 PET01，才算通过断电后独立启动验证。

本机已在模拟目录中检查更新、v1 保留、重复执行、校验失败、陌生入口、未知程序、停止失败和备份异常等路径，见 `output/hardware/pluto-ble-reply-2026-11-10/reply-v2/INSTALLER_TEST_RESULT.json`。设备上的更新和冷启动由用户手动执行：安装日志已确认 V2_INSTALLED、Saved default mode=reply 和后台进程运行，随后用户确认独立供电冷启动可工作。记录见同目录的 `USER_LIVE_VERIFICATION_AND_AUTOSTART_PLAN.json`。

## 设备连接

- Pluto 的 RX、TX 两个 SMA 口各接一根适合 2.4 GHz 的天线。之前只发射时只用 TX，这次 RX 也要接。
- 调试时电脑接 Pluto 数据 USB；ESP32 运行相邻工程的 `PlutoBleQuery.ino`，默认每 2 秒查询。
- 两台设备通过无线通信，无需额外导线或公共地。
- 本机此前使用的 Pluto IP 是 `192.168.20.1`。如果实际 IP 改过，请替换下列命令。

## 程序行为

| 项目 | 方案 |
|---|---|
| 接收 | 频道 37，2402 MHz，LE 1M；RX 使用 Pluto 原生 ADC/IIO |
| 样本率 | RX/TX 都为 4 MS/s，4 samples/bit；与旧 8 MS/s 广播波形分开保存 |
| 解调 | 流式差分相位近似鉴频，4 个符号采样相位，同时搜索两种 IQ 极性 |
| 验证 | 前导码、广播 Access Address、PDU 长度、频道 37 去白化、CRC24、完整名字 FEEDQ |
| 查询 PDU | 接受公开/随机地址的 ADV_NONCONN_IND；可以额外指定 ESP MAC |
| 回复 | 与原版相同的 PET01 名称和 CA:17:9E:8D:57:F0 静态随机地址 |
| 回复调制 | LE 1M GFSK，BT=0.5、h=0.5，使用已有编码器生成独立 4-MS/s 波形 |
| 回复开始 | 解码到有效查询后约等待 450 ms，给 ESP 约 300 ms 查询广播及收发切换留时间 |
| 回复时长 | 约 800 ms，期间按 100 ms + 0–10 ms 随机间隔重复 PET01 |
| 防重复 | 这一轮回复期间不接收；到查询后约 1500 ms 再恢复 RX，避免同轮多份 FEEDQ 反复触发 |
| 初始 gain | −20 dB 的驱动设置；不是实测输出 dBm，可在前台命令中调整 |

ESP 默认在查询广播停止后扫描 1.2 秒。这个回复时间安排旨在覆盖该窗口，实际解码、缓冲和收发切换耗时仍需联调测量。CRC 通过是正确包的必要条件，名字匹配不提供身份认证。

三轮 NEAR 后 ESP 停止查询，Pluto 也就没有新的查询可触发回复；Pluto 仍保持监听。减少 TX 活动不等于已证明整机节能，连续 RX/DSP 和 Linux 仍耗电。

## v1 基线安装记录：在项目根目录 PowerShell 执行

以下为先前 v1 的安装记录。已完成安装的设备请使用上方 v2 临时联调步骤；不要用下面的旧发布包覆盖 v2。每条命令单独执行，按提示输入 Pluto 密码。不要跳过错误输出继续下一步。

### 1. 看持久存储空间

```powershell
ssh root@192.168.20.1 'df -k /mnt/jffs2'
```

部署文件约 80 KiB，建议至少留 150 KiB 可用空间。这里只向现有 `/mnt/jffs2` 放程序文件，不烧录系统固件、不格式化存储。

### 2. 复制发布包到临时目录

```powershell
scp -O hardware/pluto-ble-reply/dist/pluto-ble-reply.tar root@192.168.20.1:/tmp/
```

### 3. 解包并安装模式入口

```powershell
ssh -t root@192.168.20.1 'mkdir -p /mnt/jffs2/pet01-reply && tar -xf /tmp/pluto-ble-reply.tar -C /mnt/jffs2/pet01-reply && sh /mnt/jffs2/pet01-reply/install_modes.sh'
```

此设备的 BusyBox tar 不支持 -z，所以发布包改用未压缩 USTAR，命令用 -xf。安装器会校验 SHA256、以仅检查模式运行 ARM 程序，并备份原 `/mnt/jffs2/autorun.sh`，再安装模式分派入口。它只接受已知旧 hook 或自己的 hook；遇到其他用户自定义 hook 会保留并拒绝覆盖。

原 `/mnt/jffs2/pet01/pluto_ble_tx`、波形、启动脚本和 disabled 状态均保留。初次默认仍是 broadcast；若原版被禁用则默认 off。本步骤不停止或启动当前无线程序，重装也不重置已保存模式。

### 4. 先前台测试 30 秒

先在 ESP 串口监视器输入 `q` 并回车，让它重新开始每 2 秒查询。然后在电脑 PowerShell 执行：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh stop && /mnt/jffs2/pet01-reply/pluto_ble_reply --input /mnt/jffs2/pet01-reply/pet01-ch37-sps4.bleiq --run --seconds 30 --gain -20'
```

这一步先停止受管理的旧/新程序，再打开新程序收发。30 秒后结束，或者 Ctrl+C 提前结束。`stop` 不改变保存的默认模式；如果这时重启 Pluto，仍按已保存模式启动。

应该观察的日志顺序（数值为示意）：

```text
PET01 reply build=2026-11-10-reply-v1
Bundle OK: rate=4000000 sps=4 packet_bytes=23 samples=752; inspect_only=0
RX_LO requested=2402000000 actual=2401999998 Hz
TX_LO requested=2402000000 actual=2401999998 Hz
RX_FORMAT ...
LISTEN mode=REPLY channel=37 ...
QUERY_RX app_ms=... addr=... name=FEEDQ crc=OK pdu=...
REPLY_START app_ms=... name=PET01 ...
REPLY_DONE app_ms=... scheduled_packets=...; ESP reception not verified here
```

ESP 侧应看到 `RX ... name=PET01 ... mode=QUERY`。三轮强信号后出现 `QUERY_STOP reason=NEAR`，此后 Pluto 没有新 QUERY_RX/REPLY_START 正常。需要再次测试时在 ESP 串口输入 q。

`app_ms` 是 Pluto 程序进入收发阶段后的单调时钟毫秒数，不是日期或精确空中包时间；`scheduled_packets` 只是提交到 DMA 的包数，不代表 ESP 收到数量。

### 5. 测试通过后保存默认 reply 模式

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh set reply'
```

它会停止当前受管理程序、保存模式并立即启动后台应答。之后只接电源也会选 reply。查看状态和实时日志：

```powershell
ssh root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh status'
ssh -t root@192.168.20.1 'tail -f /tmp/pet01-reply.log'
```

Ctrl+C 结束 tail 只停止查看日志，不停止后台应答程序。日志在 `/tmp`，重启后会丢失。

## 切回旧版、停用和回退

切回原周期广播，并保存为以后上电的默认模式：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh set broadcast'
```

当前停止，并保存为以后上电也不运行：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh set off'
```

仅临时停止，保留默认模式：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh stop'
```

恢复旧的原始 autorun hook，同时停止当前受管理程序；所有新旧程序文件保留：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/install_modes.sh uninstall'
```

## 调试参数

### 2026-11-10：实机查询仍为零时的独立接收诊断

用户实测已确认 v1 能打开 RX/TX、配置 2402 MHz/4 MS/s，并识别 RX 的 12/16-bit、shift=0 格式，但多次 30 秒测试仍为 queries=0、replies=0。最后一组日志在 28052 ms 完成 2088 个 32768-sample RX 块，约为 2.44 MS/s 的应用处理量，低于配置值。这提示实时处理或数据连续性可能有问题，但并未证明唯一根因。AA 候选与 CRC 失败计数也不能证明收到有效 FEEDQ。

独立工具 `dist/pluto_rx_diagnostic` 不替换 `pluto_ble_reply`，不修改保存的开机模式，也不改 ESP 固件。它先将 2.4 秒标称采样长度的原始 IQ 抓入内存，关闭 RX 后再用当前 C 解码器分析，因此可以区分实时负载影响和离线解码问题。采集期间 TX 保持关闭，不发送 PET01；此时 ESP 显示 NO_REPLY 是预期行为。

v1 工程完整备份位于 `output/hardware/backups/pluto-reply-v1-before-rx-diagnostic-20261110/`。原周期广播工程和两个 ESP 工程未改动。

1. 保持 ESP 默认每 2 秒查询；上传这个独立工具到临时目录：

```powershell
scp -O hardware/pluto-ble-reply/dist/pluto_rx_diagnostic root@192.168.20.1:/tmp/
```

2. 暂停受管理的无线程序，只接收抓取并在抓取结束后解码：

```powershell
ssh -t root@192.168.20.1 'sh /mnt/jffs2/pet01-reply/pluto_mode.sh stop && chmod 755 /tmp/pluto_rx_diagnostic && /tmp/pluto_rx_diagnostic --capture --capture-ms 2400'
```

3. 保留完整输出，重点看 CAPTURE_DONE、ADC_STATS 和 DECODE_SUMMARY。CAPTURE_DONE 报告样本数和实际抓取耗时；DECODED query=1 才是通过 CRC 和 FEEDQ 名称验证的包。有效查询数为零时，应继续分析原始文件，不能仅凭 AA 候选数调大发射功率。

原始数据为 `/tmp/pet01-rx-diagnostic.sc16`，38400000 字节，规范化为有符号 I16/Q16 小端交织，4 MS/s、频道 37。文件只占临时 RAM 文件系统，不写入 JFFS2；重启会丢失。需要在本机继续分析时执行：

```powershell
scp -O root@192.168.20.1:/tmp/pet01-rx-diagnostic.sc16 hardware/pluto-ble-reply/pet01-rx-diagnostic.sc16
```

工具默认无参数或 --help 不打开无线设备；--replay FILE 只离线解码，不访问 IIO。ARM 构建、离线回放测试和原版本保护哈希检查见 `dist/RX_DIAGNOSTIC_BUILD.json`；尚未实机运行此工具。

只接收解码，不回复（先用模式脚本 stop，避免其他程序占设备）：

```powershell
ssh -t root@192.168.20.1 '/mnt/jffs2/pet01-reply/pluto_ble_reply --input /mnt/jffs2/pet01-reply/pet01-ch37-sps4.bleiq --rx-only --seconds 30'
```

若仅允许自己的 ESP 触发，加 `--query-address AA:BB:CC:DD:EE:FF`，替换为 ESP 启动日志的公共地址。默认只按合法 FEEDQ 广播筛选，适用于单对设备台架测试。

改变回复发射增益可先在前台命令中改 `--gain -20`。后台模式从 `/mnt/jffs2/pet01-reply/gain_db` 读取单行数字；文件缺省时用 −20。该设置只作用新版，原版广播仍用原启动脚本的值。

### 没有回复时

1. 没有 LISTEN：先处理 IIO 设备、采样率/LO、格式或库错误。不要仅凭进程还在就认定已进入接收。
2. 有 STATUS、queries=0：检查 RX 天线、ESP 是否真的在 QUERY 模式而非 NEAR_HOLD、两端距离和天线位置。
3. 有 QUERY_RX 但 ESP 没有 PET01：检查 TX 天线、gain 和响应窗口；测试 q 重新开始。允许调 `--delay-ms`、`--reply-ms`，但须在 ESP 的接收窗口内。
4. 提示 Radio program still running：先到原运行终端 Ctrl+C 或使用该程序的停止命令。模式脚本不会强杀不属于它的进程。
5. 安装器拒绝陌生 autorun、校验失败或空间不足：保留输出，先解决原因，不手动覆盖 hook。

## 已验证和未验证

- C 解码器离线通过 24 种时钟相位/IQ 极性/±80 kHz 频偏与固定噪声组合；正确拒绝错误 CRC、错误白化频道、其他名字和重复名字。另测多物理包、跨文件块和纯噪声。
- 安装器与模式脚本在假目录、假挂载、不会访问 IIO 的假程序下通过校验、备份、重装、off、卸载回退及拒绝陌生 hook/损坏包测试。
- 已交叉编译 Cortex-A9 ARM ELF，检查硬浮点 ABI 和 `/lib/ld-linux-armhf.so.3` 动态加载器。
- 用户实测日志已确认 AD9363 接收格式、约 3.992 MS/s 的独立抓取和有效 BLE 解码；用户随后确认 v2 实际应答、持久更新与独立供电冷启动可工作。
- 尚未完成定量验证：持续实时解码吞吐与成功率、精确响应时间、ESP 三轮 NEAR 的距离判定准确率、长时间稳定性及整机耗电。

离线结果不能代替实机成功。帧编码沿用旧程序验证过的 Bluetooth 官方 CRC/白化向量；新程序使用 [ADI libiio buffer API](https://analogdevicesinc.github.io/libiio/v0.25/libiio/group__Buffer.html) 和 [Pluto 本机 ARM/Linux 应用方式](https://wiki.analog.com/university/tools/pluto/devs/embedded_code)。旧工程保护哈希在 ORIGINAL_FILES_SHA256.json，发布包及 ARM 构建记录在 dist/。

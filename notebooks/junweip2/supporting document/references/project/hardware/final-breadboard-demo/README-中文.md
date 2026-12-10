# Final Breadboard Demo and XIAO Bench Procedure

This setup uses the main ESP32-S3 on a breadboard and a XIAO ESP32-S3 Sense on the small PCB. The rear USB-B port of the Keysight 34461A and the main controller's native USB port both connect to a computer during the demo. The computer relays SCPI traffic. The main controller schedules measurements, converts voltage to mass, controls dispensing, and creates reports. Pluto runs the existing FEEDQ/PET01 reply firmware. The [breadboard recovery plan](../../Feeder_Breadboard_Recovery_Plan.md) documents the earlier proposal for a direct instrument connection.

Firmware paths and commands below refer to the team workspace. The notebook includes the source files cited as experimental evidence.

## 1. Manual programming

Both sketches use Arduino-ESP32 **3.3.12**. In Arduino IDE, open the `.ino` file in its own sketch folder and keep the neighboring headers and `Model.S` in place. Leave the 12 V motor supply off during programming and the initial communication checks. Close the relay, preview application, and serial monitor if they have the target COM port open.

| Order | Arduino sketch | Board and settings | Computer connection |
|---|---|---|---|
| 1 | `VisionXiaoFinal/VisionXiaoFinal.ino` | `XIAO_ESP32S3`, 8 MB, OPI PSRAM, Hardware CDC and JTAG, and USB CDC On Boot enabled. The default 8 MB partition scheme is suitable. The sketch compiled against an app partition of 3,342,336 B. | Use the XIAO's own USB-C port on the small PCB. Identify the COM port by unplugging and reconnecting it. |
| 2 | `FeederBreadboardFinal/FeederBreadboardFinal.ino` | `ESP32S3 Dev Module`, 8 MB, `8M with spiffs (3MB APP/1.5MB SPIFFS)` partition scheme, PSRAM disabled, Hardware CDC and JTAG, USB CDC On Boot enabled, and MSC/DFU disabled. | Use the main board's native port marked `USB`. Windows assigned COM5 on the recorded bench setup. |

After programming, the XIAO waits for a camera mode command over UART. If a TX-to-RX jumper was installed for the loopback test, remove it before connecting both directions and ground. Connect main-controller GPIO17 TX to XIAO D7 RX, XIAO D6 TX to main-controller GPIO18 RX, and ground to ground. Both ends use 115200 bit/s, 8N1, and the existing `A5 5A` framing, sequence number, and CRC-16. The motor connections remain STEP on GPIO4, DIR on GPIO5, and active-low EN on GPIO8.

The XIAO sketch contains the 499,296-byte INT8 model from the original vision project. The model package SHA-256 is `264967a1a28e214852fe4545de14649f789a2a537a3284419099f18292296d98`. The detector uses 224 × 224 RGB888 input, a score threshold of 0.25, a non-maximum suppression threshold of 0.70, and three output scales. The Arduino board package supplies ESP-DL. The application was adapted to that runtime and required an on-device inference recheck. The camera captures 640 × 480 JPEG at quality 12 with a 128 KiB PSRAM buffer. The existing USB preview application accepts the `F` request in low-rate or active mode. The detection zone defaults to the entire frame. Adjust `ZONE_*` to match the bowl position if needed. In idle mode, the XIAO pauses capture and inference, and the controller keeps BLE inactive during normal operation. Commands `cam`, `q`, and `p` are available for explicit bench testing.

## 2. Communication checks and live demonstration

1. Start the prepared script in `hardware/34461a-pc-relay`. Use the main board's left port marked **UART** for serial diagnostics. Select the corresponding COM port at 115200 bit/s and set the line ending to New Line. Reserve the right-hand **USB** port's COM connection for the relay. Close any other program using the meter, such as Keysight Interactive IO.

   ```powershell
   .\.venv\Scripts\python.exe scpi_relay.py --port COM5 --dmm-serial MY53213306 --trace
   ```

   If deploying the relay from an archive, enter the `pc-relay` directory and run `python -m venv .venv` followed by `.\.venv\Scripts\python.exe -m pip install -r requirements-lock.txt`. Adjust the COM number for the actual setup.

2. Check that the main controller's UART console shows `DMM stage=3 fresh=1` and a measured voltage. Stages 0 through 4 mean waiting for relay, identification, configuration, continuous readings, and recovery respectively. Select the **Front** terminals on the 34461A. The firmware reads back the fixed 100 mV DCV range, 10 NPLC, Auto Zero ON, Null OFF, and the other trigger settings.
3. Mount the empty cup or bowl in its final loaded position with the motor off. Wait for a stable reading, enter `tare` in the UART console, and check for `TARE SAVED`. The defaults are −0.135 mV and −1.0 µV/g, which assumes the voltage decreases with load. Gently add a known load and confirm that the displayed mass increases. If the actual polarity is opposite, enter `cal 1e-6 <empty-bowl voltage in V>` to save a positive slope. After two-point calibration, use the same command with the measured slope and offset. `tare` updates the zero and preserves the stored slope.
4. Enter `cam 2` to check the XIAO mode acknowledgment and result, then enter `cam 0` to return to sleep mode. After installing the hopper and tray, enable the motor supply and run `f 1` to check that forward motion dispenses food. Enter `s` to release the motor.
5. Enter `demo` to start a meal with a 20 g target. The controller first obtains five stable samples. It uses coarse bursts while the deficit exceeds 5 g and shorter bursts near the target. At the end of each burst, it stops the motor and waits at least 500 ms before accepting subsequent weight data. It skips dispensing if the bowl is already at the target. The observation window lasts 60 s and can end early with `consumed` once there is adequate evidence. Presenting a real vision target and removing about 5 g or more from the bowl demonstrates sensor fusion. Low-rate vision processes one frame every 5 s. A full set of five frames becomes available after approximately 20 s. Three matching Pluto rounds switch vision to active mode. The logs display system state, mass, result, and the local report queue.

Scheduling and Telegram use the existing Wi-Fi/TLS implementation. Set `WIFI_SSID`, `WIFI_PASSWORD`, `BOT_TOKEN`, and `CHAT_ID` in the main controller's `FeederConfig.h`, then recompile and upload. After `NTP=1` appears, use `at HH:MM` to set a local daily trigger time for the current boot. Use `off` to disable it. Scheduled operation can also be enabled in the configuration file. It uses a separate 30 min observation window, limits each local date to one scheduled meal, and writes the meal state to NVS before starting the motor. Failed reports stay in the outbox. A synchronized software clock can continue to schedule locally for up to six hours. A cold start requires NTP. The `demo` command and local event logging remain available without Wi-Fi or Telegram configuration.

## 3. High-level requirements

| Requirement | Implementation or demo coverage | Verification limits |
|---|---|---|
| HLR 1 | 20 g target, top-up by the remaining mass, one transaction, and duplicate prevention after reboot. | Test the nominal calibration and actual dispensing with weights. The target of 18–22 g in 9 of 10 trials remains unverified in this procedure. |
| HLR 2 | BLE changes the vision rate. The controller combines vision and stable weight readings. Outcomes include Consumed, No Approach, Approach Without Consumption, insufficient information, and hardware faults. | The 30-trial test, 27/30 criterion, and 2 s decision limit require measurement. Outcomes other than consumption use the full observation window for the final decision. |
| HLR 3 | Wi-Fi/TLS sends Telegram records. Failures are retained in NVS. Network requests run in a dedicated task. | Configure the network and recipient. The original 10 s, 18/20 connected-trial test and the outage exercise still required testing when this procedure was recorded. |
| HLR 4 | BLE and classification remain inactive between meals. A scheduled meal uses at most a 30 min observation period, then returns to idle. | Timing uses NTP and a running software clock. The original hardware RTC alarm and power-loss holdover remain outside this implementation. |

## 4. Requirements and verification matrix

The 27 IDs follow Tables 2–7 of the [revised A4988/HX711 Design Document](../../../ECE_445_Design_Document_revised.pdf). The table records implementation coverage and the bench checks pending when this procedure was written. The main notebook includes later evidence where available.

| ID | Implementation and verification boundary |
|---|---|
| O1 | Local time synchronized via NTP triggers Pre-Weigh. The original DS3231M alarm-edge test does not apply to this setup. |
| O2 | The controller obtains NTP again after power-up. The original RTC requirement for 60 s of power-off time retention was not implemented. |
| O3 | A scheduled meal writes Started before enabling the motor. On reboot, a meal interrupted that day is recorded as Fault and inhibits a second dispense for that date. A physical reset trial remained pending. |
| O4 | During normal idle, BLE does not scan and the XIAO sleeps. Controller scan counts and XIAO inference counts are available. The 10 min integrated check remained pending. |
| B1 | A Near decision requires three successful query windows. At a 2 s query period, about 4 s elapses between the first and third round starts, so the original ≤2 s target cannot be met with this rule. |
| B2 | The implementation retains the fixed PET01 identity, separated RSSI thresholds, and FAR decision. The original test requires 3 m, a 10 s observation, and 18/20 trials in the intended room. |
| B3 | The implementation uses a 7 dB threshold separation and consecutive replies. Near can occur after three rounds. The original requirement used a five-sample median. |
| B4 | BLE changes the vision mode. The feeder starts dispensing only through local scheduling or a local demo command. |
| V1 | VGA 640 × 480 supports preview and framing checks. Verify the installed bowl, four markers, and coverage over 100 frames. |
| V2 | Active mode performs continuous inference and UART reporting. Measure 5 frames/s and the 500 ms bound after the fifth frame on the XIAO. The earlier VGA USB preview ran at about 2.47 frames/s, a separate measurement from inference. |
| V3 | The deployed model detects cats. Verification requires the specified 200 frames, light levels, occlusions, positive and negative samples, and at least 90% detection performance. |
| V4 | At least three votes in five successfully processed consecutive frames confirm a result. Before five frames, the result is unknown. An offline check compared all 32 input sequences. |
| V5 | The link uses 115200 bit/s, 8N1, a sequence number, CRC, and ACK. It supports mode readback and discards invalid frames. The retained protocol is binary UART. The earlier design described line-delimited text. |
| M1 | The controller supports two-point slope/offset calibration and tare. At this stage the default slope was nominal. A 0–100 g reference-weight test was needed to verify the ≤0.5 g maximum error. |
| M2 | For five consecutive qualifying samples with a range ≤0.8 g, use the median. Offline checks cover boundary cases, out-of-order samples, and rejected samples. |
| M3 | The controller implements top-up to a 20 g target. Repeated physical trials at starting masses of 0, 5, and 10 g and an independent weighing check remained pending. |
| M4 | Two consecutive dispensing bursts with a combined gain below 0.5 g produce a fault. STEP pulses are 5 µs and total motor-enable time is limited. Sample-to-stop timing and physical fault injection remained pending. |
| M5 | A stable before/after mass difference detects removal of at least 5 g. Verify 18/20 with known loads measured independently. |
| C1 | Local and network records include an ID, timestamp or uptime, initial/target/final mass, mass removed, BLE state, vision state, classification, fault, and sequence number. The remote event is text. |
| C2 | Telegram uses authenticated HTTPS/TLS transport and an application-layer acknowledgment. The phone-side 10 s, 18/20 trial requirement remained pending. |
| C3 | The 64-slot NVS queue retries in order and removes acknowledged events. Verification still needed a power-loss recovery test and a 50-record backlog. An offline cold start waits for the next NTP synchronization. If Telegram accepts a message and its acknowledgment is lost, the same sequence may be sent again. |
| C4 | The controller parses the Telegram send response to acknowledge queued reports. The local dispensing state machine does not read remote commands. |
| P1 | The breadboard uses separate logic power and the 34461A. The original PCB's 12 V variation and concurrent HX711 test does not apply. The actual logic supply waveform can still be measured. |
| P2 | This requirement concerns the motor power input. Retain the VMOT wiring, return, and capacitor. The original PCB input protections and reverse-polarity checks were not verified on the breadboard. |
| P3 | Set A4988 phase current on the physical driver and measure it. The firmware preserves a motor runtime limit. The ≤1.2 A phase current and thermal checks remained pending. |
| P4 | Motor drive stays disabled at power-up and is disabled on invalid weight, faults, or timeouts. After 2 s without valid vision traffic, vision is marked unavailable. Dispensing proceeds under local control independent of vision. The 100 ms shutdown and reboot behavior require physical timing measurements. |
| P5 | The UART link uses 3.3 V levels, crossed TX/RX, and a common ground. Use an oscilloscope or multimeter to verify signal levels and connections. |

## 5. Hardware and build evidence

- The physical instrument appeared as VISA resource `USB0::0x2A8D::0x1401::MY53213306::0::INSTR`. An `*IDN?` query confirmed the 34461A. Five consecutive `READ?` calls with the meter's existing settings returned about −0.134 mV. Each took approximately 0.34–0.37 s, excluding the ESP32 serial relay.
- The relay's frame encoder and forwarding layer were used with the actual meter to run Clear, `*IDN?`, and `READ?`. Nine relay unit tests passed. Offline C++ checks passed 10 weighing-boundary cases, 32 sequences of vision votes, and the third-round BLE trigger. The C++ checks used simulated inputs.
- Both final sketches compiled with Arduino-ESP32 3.3.12. The main firmware used 747,993 B and the XIAO firmware used 2,909,591 B of program space. The XIAO assembly and generated binary were checked against the original model bytes.
- The nominal conversion uses the TAL220B 5 kg rating, 5 V excitation, and specified 1.0 mV/V sensitivity. The nominal slope is 1 µV/g with about ±10% tolerance. Use measured coefficients after two-point calibration.
- At the time of this procedure, both boards required manual programming followed by live verification of the controller-to-meter relay, physical UART, dispensing, and phone notifications.

To rerun the offline checks in the full firmware directory with a C++17 compiler:

```powershell
g++ -std=c++17 -Wall -Wextra -Werror -I FeederBreadboardFinal -I VisionXiaoFinal verification/host_checks.cpp -o host_checks.exe
.\host_checks.exe
```

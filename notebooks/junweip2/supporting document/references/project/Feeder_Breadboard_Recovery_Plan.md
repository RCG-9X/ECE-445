# Feeder Breadboard Recovery Plan

Updated November 30, 2026 (Champaign). The target was to have a demonstrable prototype by Tuesday afternoon, December 1, 2026. **This plan calls for standalone operation.** A computer is used during calibration to record and fit measurements, and during development to program the controller and read debug logs. The planned operating system has the main controller read weight data directly from the instrument. The [final bench procedure](hardware/final-breadboard-demo/README-%E4%B8%AD%E6%96%87.md) records the PC-relay configuration actually used for the demonstration.

## 1. Recovery scope and status

Stop reworking the original PCB and retain the board and fault records. Use the ESP32-S3 development board, A4988 StepStick, motor, Pluto, and XIAO vision module that the team had already brought up. Reuse the existing harnesses, firmware, and bench supplies, data cables, and instruments.

| Function | Evidence and status |
|---|---|
| Breadboard StepStick and Pluto BLE | The team reported working modules. The source confirms GPIO4 for STEP, GPIO5 for DIR, and active-low EN on GPIO8. Pluto query/reply and standalone startup were documented. |
| UART between the ESP32s, Wi-Fi, and vision | The team reported successful bring-up. At this stage the working UART firmware for both ends, Wi-Fi application, and vision application had not been located in the workspace. Recheck the actual wiring, protocol, model, and reporting endpoint with the computer disconnected. |
| TAL220B and 34461A calibration | Pending. Measure slope and offset, accuracy, repeatability, zero drift, response time, and the usable sampling interval. |
| Direct ESP32-S3 readout of the 34461A | The chip's USB Host capability and the instrument's USBTMC/SCPI capability are documented. The model of the dual-port board, its USB-C CC and VBUS behavior, and interoperability with the actual instrument remained to be tested. |
| Scheduled feeding, duplicate-meal prevention, and closed-loop dispensing | Implementation and integration pending. NTP, the internal timebase, and NVS are planned to replace the DS3231. Instrument readings are planned to replace the HX711. |
| Timekeeping across power loss and original PCB protections | The breadboard and software clock do not fully reproduce these features. Obtain reliable time after a cold start and power the motor from a separate, current-limited supply. |

## 2. Original PCB fault investigation

Power-off resistance measurements made with a Keysight 34461A:

| Test points | Nets | Measured resistance | Initial assessment |
|---|---|---:|---|
| TP1–TP2 | GND / +12V_PROT | Approx. 0.24 Ω, with continuous continuity tone | Strong evidence of a low-resistance short |
| TP1–TP3 | GND / +5V | Approx. 480 Ω | No obvious hard short |
| TP1–TP4 | GND / +3V3 | Approx. 450 Ω | No obvious hard short |

The team observed a possible solder bridge between pins 27 and 28 of U2 (A4988) and solder joining two adjacent contacts at the right edge of J9 (USB-C). TP1–TP2 already showed low resistance before J9 was installed, which rules out J9 as the initial cause of that reading.

The original project netlist, `review/Feeder_Backup.xml`, identifies U2 pin 27 as SENSE2, connected to R12 (0.10 Ω), and pin 28 as VBB2, connected to +12V_PROT. A solder bridge between them could make this low-resistance path:

```text
+12V_PROT (TP2) → U2 pin 28 (VBB2)
                → suspected solder bridge
                → U2 pin 27 (SENSE2)
                → R12 (0.10 Ω) → GND (TP1)
```

The path is consistent with 0.24 Ω. Lead and contact resistance was not independently measured, and no retest after removing the possible bridge isolated other parallel faults. The bridge therefore remained the leading explanation. The specific J9 contacts involved were also unconfirmed.

The A4988 has an exposed underside thermal pad. With the available rework equipment and the approaching deadline, the team deferred removal of U2 and stopped higher-risk rework. Keep the original board disconnected from 12 V and USB while in this fault state.

## 3. Planned architecture and standalone power

```mermaid
flowchart LR
    A[TAL220B] -->|Differential voltage| B[34461A]
    B <-->|"USB-B to native USB, USBTMC / SCPI"| C[Main ESP32-S3]
    C -->|STEP / DIR / EN| D[A4988 StepStick]
    D --> E[Stepper motor and auger]
    C <-->|3.3 V UART| V[XIAO Sense and local vision]
    C <-->|FEEDQ / PET01 over BLE| P[Pluto reply v2]
    C <-->|Wi-Fi for NTP and reporting| W[Network time and reporting endpoint]
```

| Supply or interface | Connection | Constraints |
|---|---|---|
| Regulated standalone 5 V USB supply | Main controller port marked UART, after confirming the actual board | This port serves as the UART0 programming and logging bridge during development. Use the separate 5 V supply and disconnect the computer during standalone operation. |
| Main controller native USB Host | Rear USB-B device port on the 34461A | USB 2.0 Type-C male to Standard-B male. Confirm host role and 5 V VBUS at the controller first. The meter also requires its own mains supply. |
| Separate 5.00 V load-cell excitation | TAL220B E+/E−, red/black | Keep the excitation the same as during calibration. Connect S+/S−, green/white, to the meter's front INPUT HI/LO. Do not add a connection between signal LO and excitation negative. |
| Controller 3.3 V, signal ground, and current-limited 12 V | StepStick VDD, GND, and VMOT | Route motor return current directly to the supply negative. Provide a shared signal reference with the controller. Retain the local bypass capacitor and EN pull-up. |
| Separate 5 V USB supplies | XIAO and Pluto | The main controller and XIAO share UART ground. Keep their positive supplies separate. Pluto communicates over BLE and retains the previously documented reply-v2 startup configuration. |

The ESP32-S3 native OTG controller supports USB Full Speed. GPIO19 is D− and GPIO20 is D+. The available report established ESP32-S3 v0.1, 8 MB flash, 2 MB PSRAM, and native USB **device mode**. The IDE selection `ESP32S3 Dev Module` does not identify the development board manufacturer or revision. The official dual-Micro-USB DevKitC-1 has an input-only VBUS path according to Espressif. Confirm the actual dual-USB-C board's markings, schematic, CC/Rp and role control, and 5 V supply path separately. Use a suitable USB test adapter to confirm VBUS when the instrument is attached. A compliant C-to-B cable relies on the Type-C host for VBUS even when the instrument is self-powered. If the existing board cannot provide the needed role or supply, test with available host-capable hardware that prevents backfeed, or borrow a board with a documented host power path. A standard C-to-A adapter or powered hub does not provide a missing host role or upstream VBUS path. See the [development-board wiring guide](output/hardware/esp32-a4988-demo-2026-10-13/README-%E4%B8%AD%E6%96%87.md) for the detailed checks.

## 4. Stage 1 — Independent weighing calibration

1. Connect only the 5 V excitation, TAL220B, and 34461A. Leave the ESP32 and motor disconnected. Install the empty bowl, load cell, and cable routing in their final mechanical arrangement. Select the front terminals on the meter. Start with the 100 mV DCV range, 10 NPLC, and Auto Zero ON. Keep input impedance fixed, turn Relative/Null OFF, and record the measured excitation and instrument serial number.
2. Record the empty bowl and several known net masses. Repeat loading and unloading and fit `V_diff = k × Weight + b`, with units V, V/g, g, and V for differential voltage, slope, mass, and intercept respectively. Reserve independent verification points. Test 5–20 g changes, return-to-zero drift, repeatability, and settling time following load changes. A computer may collect and fit the calibration data.
3. Use the measured data to determine whether the setup reaches the required accuracy and response time. Record the agreed slope and intercept, valid range, instrument settings, errors, and response time. The nominal sensitivity of a 5 kg, 1 mV/V load cell at 5 V is approximately 1 µV/g. The integration time alone at 10 NPLC and 60 Hz is approximately 167 ms. Both values are calculated. Keep the excitation, mounting, and measurement settings the same in operation and recheck calibration after any change.

## 5. Stage 2 — Direct 34461A readout from the ESP32-S3

- The EspUsbHost v2.11.1 USBTMC example compiled locally with Arduino-ESP32 3.3.12 for a generic ESP32-S3. Upload and live communication with the 34461A were still pending. The upstream verification used a KIKUSUI PMX18-5A. Reuse the library's USBTMC layer and implement the 34461A SCPI measurement commands separately. Its ESP-IDF host stack shares the ESP32-S3 internal PHY with native USB Serial/JTAG. Disable USB CDC/MSC/DFU On Boot and use the UART0 bridge for logging. Retain the camera UART and motor GPIO4/5/8 assignments. Reserve GPIO19/20 for USB. See the [upstream USBTMC example](https://github.com/tanakamasayuki/EspUsbHost/tree/main/examples/Vendor/EspUsbHostUsbtmcScpi) and [ESP-IDF USB Host documentation](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/api-reference/peripherals/usb_host.html).
- Turn off VMOT for the independent test. A computer may be connected to the UART bridge for logs. Check CC/VBUS and enumeration, then record the actual USB speed, VID/PID, `FE/03` interface, and Bulk IN/OUT endpoints. Keysight's example USBTMC/488 address uses `0957:1A07`. Use the actual instrument descriptors. Enable USB SCPI on the meter, send `*IDN?` first, confirm the 34461A response, configure DCV, and send `READ?`. Compare the readout with the front panel and known weights, and measure the read cycle. Test reconnection and timeout recovery, then disconnect the computer and cold-start from the independent supply.
- Run SCPI in a dedicated USB task. Convert the instrument's differential voltage locally using `Weight = (V_diff − b) / k`. Store the slope, intercept, calibration revision, instrument identifier, settings, and valid range in NVS. Keep the motor disabled if calibration is missing, the slope is invalid, the sample is abnormal, or instrument settings cannot be confirmed by readback. The development-board wiring guide lists the firmware integration points in Section 7.

## 6. NTP, closed-loop safeguards, and standalone acceptance

- Use the existing Wi-Fi connection and `configTzTime()` to obtain time. No DS3231 wiring is required. Use a local monotonic clock for elapsed intervals. After synchronization, scheduling may continue through short outages within the approved holdover interval. After a cold start, wait for valid time and skip missed meals. Buffer reports during network outages. Weighing uses USB in this plan.
- Identify each meal by the local date and a fixed schedule ID. After pre-weighing, persist and confirm `STARTED` before the first motor movement. Accept fresh data for the current cycle after the motor has stopped. Record success, a skipped dispense, or a fault separately. After restart, skip any meal already recorded as started or finished.
- Use a pre-weigh check, a limited step burst, motor disable with `EN=HIGH`, a settling delay, a fresh reading, and a re-weigh decision. Cap cumulative enable time, step count, burst count, and wait time per meal. On USB disconnection, communication timeout, invalid or stale data, or an abnormal sample, disable the motor before the next step pulse, record `FAULT`, and lock the meal. After re-enumeration, require a fresh valid sample and a new eligible meal. Keep motor shutdown independent of blocking USB queries.
- The XIAO should capture and infer locally, then send the result over UART. At this stage the application source was unavailable, so earlier demos could not establish whether the model was built in or stored on the device. Cold-start with the computer, its hotspot, and its local processes disconnected. Keep the required infrastructure Wi-Fi available and check the model, UART, Pluto, reporting, and instrument in turn. If the reporting endpoint runs on a computer, use an independent endpoint or store the events on the controller. A prior record documents standalone reply-v2 startup on Pluto. Repeat the check after integration.

## 7. Order of work before Tuesday

| Order | Work and acceptance check |
|---|---|
| 1, in parallel | One group performs independent calibration. The other identifies the development board, checks CC and 5 V VBUS, uploads an isolated host test, and obtains an `*IDN?` response. Preserve the working UART, Wi-Fi, and vision programs and wiring. |
| 2 | Verify `READ?` with the actual measurement settings, compare voltage, measure response time, and test recovery from disconnection. Load the measured slope and intercept and confirm a valid mass on the ESP32. |
| 3 | With VMOT off, test NTP, duplicate prevention, stale samples, and USB removal. Then use short motor bursts to check dispensing, settling, re-weighing, and shutdown after a communication fault. |
| 4 | Disconnect all computer data cables. Cold-start on independent power and verify one scheduled meal, closed-loop dispensing, BLE, UART, vision, local logging, and Wi-Fi reporting. |

If the host or calibration test remained incomplete by Tuesday noon, a compatible borrowed load-cell ADC could be tested independently. A limited-step open-loop demonstration calibrated with a separate scale must be reported as an estimate. Report isolated instrument tests and closed-loop performance separately. If a compatible HX711 is available, confirm free GPIOs first. The StepStick already uses **GPIO4 and GPIO5**. Report the original 20 g target (±2 g in 9 of 10 trials), 0.5 g weighing performance, and behavior after power loss only at the level verified. Whether the course would accept the bench meter in the final demo was still to be confirmed when this plan was written.

References include [Keysight 34461A support and documentation](https://www.keysight.com/zz/en/support/34461A/digital-multimeter-6-5-digit-truevolt-dmm.html), the [TAL220B datasheet](https://cdn.sparkfun.com/assets/e/5/f/5/6/TAL220B.pdf), [Espressif's DevKitC VBUS explanation](https://github.com/espressif/esp-dev-kits/issues/71), and the [Pluto reply-v2 cold-start record](hardware/pluto-ble-reply/README-%E4%B8%AD%E6%96%87.md).

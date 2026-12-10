# ECE 445 Lab Notebook

**Junwei Pan (junweip2) · Team 18 · Vision-Assisted Pet Feeder · Fall 2026**

I organized this electronic copy on **December 9, 2026** from my handwritten notes, project files, and bench records. Entry headings retain the work dates shown in the notes or source records. Technical details recovered later from firmware, measurements, or the team presentation are identified in the entries.

My main work covered the system workflow, BLE proximity, the main-controller side of the camera UART link, and Wi-Fi/Telegram reporting. I also helped bring up the motor and assemble and debug the final hardware.

Jiaao Zhang trained and deployed the vision model on the XIAO ESP32-S3 Sense. Its detection results reached the main controller through the UART interface I worked on. Ziteng Qian worked on the auger, weighing setup, and main PCB. The controller used the weighing input to decide how much food to dispense and drove the auger through the A4988. See the [team presentation](supporting%20document/references/ECE445_Team18_Final_Presentation_Final.pptx).

Contents: [August and September](#2026-08-25--project-concept) · [Design and motor bring-up](#2026-09-30-to-10-02--design-document-and-control-workflow) · [BLE work](#2026-11-03--periodic-ble-beacon-and-progress-demo) · [UART and final integration](#2026-11-18--pcb-assembly) · [Verification summary](#verification-summary) · [Sources](#sources)

## 2026-08-25 — Project concept

**Objective.** Find a project that combined my interest in signal processing and communications with a teammate's interest in computer vision.

**Work and decision.** We brainstormed a smart package guardian, a laundry monitor, and a networked food cabinet or vending machine. The pet-feeder concept gave each sensing path a specific job: measure how much food reached the bowl, look for the animal at the bowl, and send the owner a report. I focused on how those observations could reach one controller so that a radio detection would be useful without directly controlling the motor.

**Next.** Choose a practical proximity sensor and draw the interfaces before setting performance requirements.

## 2026-08-31 — Replace the proposed RFID cue with BLE

**Objective.** Choose a radio tag for detecting an approach to the food bowl.

**Work and decision.** The initial concept used RFID. Based on faculty feedback that the RFID arrangement we were considering had too short a read range for the desired approach cue, we switched the proposal to a BLE tag. Signal strength could then be evaluated over several measurements in the feeding area. At this point the range was a design question to test. The decision applied to our proposed RFID arrangement.

**Next.** Define separate checks for near and far, and make the feeder controller responsible for interpreting proximity.

## 2026-09-17 to 09-18 — Proposal and system interfaces

**Objective.** Turn the feeder idea into a project workflow and define what each subsystem controls.

**Work and decision.** I drew the overall workflow and contributed to the system block diagram and the BLE and remote-reporting requirements. I assigned the main ESP32 the motor, radio reception, and reporting roles. A nearby tag should prompt camera observation. The camera reports presence and the bowl measurement provides evidence of consumption. The controller combines those observations before sending a meal report. This division let the camera work proceed separately from my radio and controller work.

**Result.** The proposal established the top-level design and the interface ownership. The next step was to put quantitative acceptance criteria around the radio and Wi-Fi paths. See the [team proposal](supporting%20document/references/ECE_445_Project_Proposal.pdf).

## 2026-09-30 to 10-02 — Design Document and control workflow

**Objective.** Convert the proposal into a controller sequence, interface contracts, and a test plan.

**Work.** I worked on the operational diagram and the orchestration, BLE, camera UART, and remote communication sections. In the October 2 design, the DS3231M alarm initiates a meal. The controller waits for a stable pre-weigh reading, fills toward the target if needed, observes, classifies, then sends or queues the event. It records meal state in nonvolatile memory to limit repeated feeding. The controller uses BLE to change camera activity during observation. The planned camera output was evidence for classification, separate from motor enable.

```text
                          bowl already at target
                         +------------------------+
                         |                        v
Idle -- RTC alarm --> Pre-Weigh --> Dispense --> Observe --> Classify --> Report
                                                    ^                       |
                                           BLE and vision              return idle
```

**Figure 1.** October 2 controller sequence, redrawn from Design Document Sections 2.3–2.4 and Figure 4. The final bench demo used a local start command and a different weighing path.

**Design calculation and test plan.** For a target bowl mass $m_0$ and stable pre-weigh mass $m_1$, the planned mass to add was

**Equation (1)**

```math
m_{\mathrm{add}} = \max(0, m_0 - m_1).
```

The design used the median of five samples with a range of at most 0.8 g to establish a stable reading. The first design used coarse motion while the deficit exceeded 5 g and fine bursts as the target approached. For BLE, I specified a near/far threshold gap of at least 6 dB, a 0.5 m near test with a 2 s target, and a 3 m far test. The network plan used an ESP32-S3 on 2.4 GHz Wi-Fi to send meal records through the Telegram Bot API. The initial component list included a Raspberry Pi, HX711, A4988, ESP32-S3 with PSRAM, and TAL220B load cell.

**Next.** Bring up the motor independently and validate the radio and camera interfaces before integrating. See the [October 2 Design Document](supporting%20document/references/ECE_445_Design_Document_revised.pdf).

## 2026-10-06 — Design Review changes

**Objective.** Revise the design after reviewing component cost and implementation feasibility.

**Decision.** The team moved from a separate Raspberry Pi camera computer toward an ESP32-S3 with PSRAM, with a camera module and an ESP32-S3 N8R8 configuration considered. The final vision node used the XIAO ESP32-S3 Sense. My interface responsibility remained the same: send a camera mode from the main controller and receive the camera's observation. I also used Design Review feedback as a reason to develop the radio beyond basic periodic advertising later in the semester.

**Next.** Keep the controller/camera interface explicit while the team moves inference onto the embedded vision board. See the [revised A4988/HX711 Design Document](supporting%20document/references/ECE_445_Design_Document_revised.pdf).

## 2026-10-12 to 10-13 — A4988 breadboard bring-up

**Objective.** Show that the ESP32 can command an A4988 StepStick and stepper without the assembled main PCB.

**Setup and work.** I helped build the motor bench and test the step commands. The retained setup routes ESP32 GPIO4 to STEP, GPIO5 to DIR, and GPIO8 to active-low ENABLE, using a common ground and a separate 12 V motor supply. The Arduino sketch provides 50, 100, and 200 commanded steps/s, 200-step moves, timed moves, and an explicit stop command. Figure 2 shows the essential signal paths.

```text
ESP32 GPIO4 STEP -----+
ESP32 GPIO5 DIR ------+----> A4988 StepStick ----> stepper winding pairs
ESP32 GPIO8 ENABLE ---+
ESP32 GND -----------------> common ground
12 V motor supply ---------> VMOT
```

**Figure 2.** Breadboard motor-control connections. The signal and motor supplies share a reference ground.

**Observations and limits.** My handwritten note records **0.003 A** under the no-load setup. The exact meter placement and driver state are missing, so I retained it as an indicative reading and kept it separate from the design phase-current limit of **1.2 A**. For an A4988, the programmed phase-current trip point depends on the reference voltage and sense resistor:

**Equation (2)**

```math
I_{\mathrm{trip,max}} = \frac{V_{\mathrm{REF}}}{8R_s}.
```

The saved host test exercises timing, pulse counts, idle disable, and stopping. It establishes software behavior in simulation. The handwritten session provides the physical bring-up observation. Neither record supplies a measured loaded torque or an independently measured winding-current limit.

**Next.** Confirm feed direction and recheck current and mechanical behavior with the hopper and load attached. The following work gap in my paper notes coincides with waiting for parts. See the [motor sketch](supporting%20document/references/project/output/hardware/esp32-a4988-demo-2026-10-13/A4988BasicDemo/A4988BasicDemo.ino), the [host test summary](supporting%20document/evidence/motor-firmware-host-test.txt), and the [A4988 datasheet](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf).

## 2026-11-03 — Periodic BLE beacon and progress demo

**Objective.** Substitute a radio already available in the lab for the unapproved commercial BLE tag, send an identifiable frame, and read RSSI on the ESP32.

**Setup and procedure.** I used the ADALM-Pluto as the tag emulator and the ESP32 as the passive scanner. I generated a legacy nonconnectable BLE advertisement, set the SDR to primary channel 37 at **2402 MHz**, and used an **8 MS/s** baseband sample rate on the first transmitter. I scanned for the tag's name and address on the ESP32 and logged the timestamps and RSSI on the serial monitor. The transmit program scheduled advertisements at intervals of roughly 100–110 ms. One saved 30 s transmitter run logged a −40 dB gain setting and 287 scheduled events. Those numbers describe a radio setting and a software schedule. They do not establish conducted power, radiated power, or packet delivery rate.

| Logical field | Size | Implemented value or purpose |
|---|---:|---|
| Preamble | 1 byte | Alternating bits used for initial synchronization |
| Advertising access address | 4 bytes | `0x8E89BED6` |
| PDU header | 2 bytes | `42 0D`, a nonconnectable advertisement with a random advertiser address and 13-byte payload |
| Advertiser address | 6 bytes | `CA:17:9E:8D:57:F0`, static random tag address |
| Advertising data | 7 bytes | `06 09 50 45 54 30 31`, length, Complete Local Name type, and `PET01` |
| CRC | 3 bytes | CRC-24 over the PDU, initialized with `0x555555` |

**Table 1.** Logical PET01 frame before channel whitening. The transmitter applies the channel-index-derived whitening sequence to the PDU and CRC. The receiver reverses it before checking the CRC. The frame contains 184 transmitted bits, or 184 µs of nominal packet airtime at 1 Mbit/s.

I used Gaussian frequency-shift keying (GFSK) with $BT_b=0.5$ and modulation index $h=0.5$. At a one-microsecond bit duration, the nominal deviation is $\Delta f=h/(2T_b)=250$ kHz. The encoder maps each bit to −1 or +1, repeats its value for the samples in that bit, and applies a normalized Gaussian filter to obtain $m[n]$. Using $F_s$ as the sample rate and $\phi[n]$ as baseband phase, it generates the complex waveform from

**Equation (3)**

```math
\begin{aligned}
\phi[n] - \phi[n-1] &= \frac{2\pi\Delta f}{F_s}m[n],\\
I[n] + jQ[n] &= A e^{j\phi[n]}.
\end{aligned}
```

**Result and interpretation.** The saved serial log contains **334** matching reports across five successful segments, with RSSI from **−97 to −37 dBm**. The handwritten page notes observations near 0.5 m, which informed the initial near threshold. Distance and orientation are missing for individual log lines. I used five consecutive samples above −68 dBm for `NEAR` and five below −75 dBm for `FAR` in this first mode. The 7 dB gap and the consecutive-sample rule reduced sensitivity to isolated readings. Figure 3 shows one measured segment and an offline replay of the five-sample rule.

![RSSI time series and offline replay of the proximity rule](supporting%20document/figures/rssi-replay.png)

**Figure 3.** Run D from the November 3 serial log and offline five-sample replay. Time is relative to the first report in the segment. The replay marks algorithm transitions. Actual pet distances and live camera state were not recorded for this trace.

**Next.** Measure distance and orientation with a controlled trial before treating RSSI as a range estimate. Then investigate a return path so the tag transmits when queried. See the [original serial log](supporting%20document/evidence/pet01-serial-log.txt), [segment statistics](supporting%20document/evidence/pet01-log-summary.json), [transmitter run](supporting%20document/evidence/pluto-v1-transmit-run.txt), and [waveform generator](supporting%20document/references/project/hardware/pluto-ble-pet01/pluto_ble.py).

## 2026-11-04 — Individual Progress Report

**Objective.** Record my work and explain what the progress-demo evidence supported.

**Work and result.** I drafted the Individual Progress Report around the system workflow, the periodic PET01 transmitter, and the RSSI processing. I used the November 3 log and an offline replay to describe the five-sample rule. I left the proposed query-and-reply exchange, camera interface integration, and delivery timing for later sessions.

**Next.** Compare the prototype transmitter and the ESP32's emitted packets when implementing bidirectional operation. See the [Individual Progress Report](supporting%20document/references/ECE_445_Individual_Progress_Report.pdf).

## 2026-11-05 to 11-10 — Query-and-reply BLE link

**Objective.** Have the feeder initiate an exchange, receive a tag response, and decide proximity with one observation per round.

**Work.** The ESP32 sends the Complete Local Name `FEEDQ` as `06 09 46 45 45 44 51`. Pluto listens on channel 37 and returns `PET01` when it accepts a valid request. The reply retains Table 1's payload. The responder processes I/Q at **4 MS/s**, giving four samples per bit. It estimates phase increments from adjacent samples, sums four values per bit candidate, tries four sample alignments, and uses the advertising access address, length, de-whitening, CRC, and name to select valid queries.

| Event | Firmware timing | Reason |
|---|---:|---|
| ESP32 advertises `FEEDQ` | About 300 ms | Give Pluto several chances to decode the query |
| ESP32 scans for the response | 1.2 s after the query burst | Receive `PET01` and retain only the first matching RSSI |
| Pluto waits before replying | About 450 ms after query decode | Let the ESP32 finish advertising and switch to scan |
| Pluto repeats `PET01` | About 800 ms, with ~100–110 ms between copies | Give the ESP32 additional reception opportunities |
| Pluto resumes listening | About 1.5 s after the accepted query | Allow its response and cooldown to finish |
| ESP32 starts another round | About every 2 s while polling is active | Keep each query and reply distinct |

**Table 2.** Configured query-and-reply timing. The intervals explain the protocol schedule. They are not a synchronized RF timing trace.

**Debugging.** The first decoder could find the access address and decode some channel traffic while still reporting zero matching ESP32 queries. I used the capture and compared the live ESP32's header `22 0D` with the receiver's expected header. The v2 decoder accepted the observed header while retaining the other validity checks. The saved Pluto decode records **four valid FEEDQ matches**, at samples 377221, 804719, 7954720, and 8799720. Deployment notes also record that the installed reply mode worked again after a power cycle with external 5 V and the Pluto data USB disconnected.

**Decision rule.** The ESP32 counts the first matching reply in each receive window. Three qualifying round replies above −68 dBm assert `NEAR` and request active vision. Five qualifying replies below −75 dBm assert `FAR`. A missing reply clears the qualifying streak. After `NEAR`, the feeder stops scanning and pauses further queries for that observation cycle. The responder stays in receive when it has no traffic to send. This reduces unsolicited transmission activity. Total energy and packet delivery rate were not measured. I noted that separate tag identifiers could later select meal times and portions for different pets.

**Next.** Carry the new decision into the camera interface and verify the original time and range requirements separately. See the [capture excerpt](supporting%20document/evidence/pluto-v2-feedq-capture-excerpt.txt), [cold-boot note](supporting%20document/evidence/pluto-v2-cold-boot.json), and [query cycle source](supporting%20document/references/project/hardware/final-breadboard-demo/FeederBreadboardFinal/QueryLogic.h).

## 2026-11-18 — PCB assembly

**Objective.** Start populating the controller PCB once the required parts arrived.

**Work and problem.** I helped with the first soldering session. We completed approximately one-third of the populated components according to my notes. The fine-pitch A4988 package and USB-C connector were difficult to place and solder. These connections needed inspection before power-up. The handwritten notes describe the assembly progress and difficulty. An independently verified elapsed time and complete joint-by-joint inspection record are unavailable.

![Assembled Team 18 controller PCB](supporting%20document/figures/main-pcb.jpg)

**Figure 4.** Team controller PCB. The photo records the assembly used during troubleshooting. Individual joint integrity was assessed separately.

**Next.** Finish the assembly, check continuity and power rails, then attempt programming.

## 2026-11-30 — UART reliability, PCB diagnosis, and Wi-Fi preparation

**Objective.** Establish the controller-to-camera protocol, diagnose the assembled board, and prepare Telegram reporting.

**UART implementation.** I defined how the ESP32 sends a vision mode to the XIAO and how the peer acknowledges commands and reports observations. The breadboard link uses **3.3 V, 115200 bit/s, 8 data bits, no parity, and one stop bit**. The main ESP32 GPIO17 TX goes to XIAO D7 RX, XIAO D6 TX goes to main GPIO18 RX, and the boards share a ground reference.

```text
A5 5A | v=01 | type | sequence (low, high) | length | payload | CRC (low, high)
```

**Figure 5.** UART application frame. CRC-16 starts at `0xFFFF` and uses polynomial `0x1021` over version, type, sequence, length, and payload.

| Type | Direction | Payload and behavior |
|---|---|---|
| `0x02` SET_MODE | Main → XIAO | One byte selects sleep, low duty, or active vision |
| `0x80` ACK | XIAO → main | One status byte. The header echoes the command sequence |
| `0x81` RESULT | XIAO → main | Presence state and confidence |
| `0x82` HEARTBEAT | XIAO → main | One byte reports the current camera mode |

**Table 3.** UART messages used at the communication boundary. A mode command waits up to 500 ms per attempt and permits two retries with the same sequence number. The main controller treats the link as offline after 2 s of silence. An example generated from the CRC routine is `A5 5A 01 02 01 00 01 02 F4 6A` for an active-mode command with sequence 1. This is a reproducible frame example, separate from a captured wire trace.

**PCB troubleshooting.** Our first power-off check with the Keysight 34461A gave approximately **0.24 Ω** between TP1 (GND) and TP2 (protected 12 V), with a continuous beep. The 5 V and 3.3 V paths to ground measured approximately **480 Ω** and **450 Ω**, respectively. The first low resistance was observed before USB-C installation. A possible solder bridge between neighboring A4988 VBB2 and SENSE2 pads could explain the result through the 0.10 Ω sense resistor. We also saw suspect J9 USB-C joints. The recorded inspection identifies plausible fault paths. It does not isolate a particular joint conclusively.

**Wi-Fi preparation.** I created the Telegram bot/chat destination and prepared the ESP32 API test and integration. The local test build compiled. Its build record did not include a live upload or a phone-delivery time series. Credentials and chat identifiers stayed in local configuration.

**Next.** Recheck rails after rework and fall back to breadboard modules if the ESP32 still cannot be accessed. Use `cam 2` to check the active-mode ACK and observation path on the integrated setup. See [UART source](supporting%20document/references/project/hardware/final-breadboard-demo/FeederBreadboardFinal/VisionLink.h), [PCB recovery record](supporting%20document/references/project/Feeder_Breadboard_Recovery_Plan.md), and [Telegram test build record](supporting%20document/references/project/output/hardware/esp32-telegram-test-2026-11-30/BUILD_RESULT.json).

## 2026-12-01 — Breadboard recovery and integration

**Objective.** Restore an end-to-end feeder demo after the PCB startup problem.

**Work and result.** After rework, the **12 V, 5 V, and 3.3 V rails checked out**, but USB-C still did not give us access to the ESP32. Because there was still a startup or connection problem, we stopped depending on the assembled board and used separate development boards, the A4988 StepStick, and a breadboard. The remaining USB-C symptom is recorded separately from the earlier low-resistance observation. Fine-pitch open or poor joints were suspected, and the exact joint was not isolated.

The team had no breadboard-ready HX711, so we used the lab **Keysight 34461A** to measure differential voltage from the **TAL220B 5 kg load cell**. A PC relayed instrument readings to the ESP32 in the demo. At nominal sensitivity 1 mV/V and 5 V excitation, full-scale output is 5 mV. Thus the nominal magnitude of the voltage-to-mass slope is

**Equation (4)**

```math
\begin{aligned}
\lvert k_{\mathrm{nom}}\rvert
  &= \frac{(1\,\mathrm{mV/V})(5\,\mathrm{V})}{5000\,\mathrm{g}}
   = 1\,\mu\mathrm{V/g},\\
m_{\mathrm{est}} &= \frac{V - V_{\mathrm{tare}}}{k}.
\end{aligned}
```

The signal wiring sets the slope sign, and the tare establishes the zero for the installed bowl. This calculation uses the datasheet sensitivity; it does not establish the calibration error of the assembled feeder.

**Integration observations.** I helped assemble the final connections, load the demo software, adjust motor bursts and waiting near the target, and configure the reporting endpoint. Large pellets sometimes wedged in the gap between the auger and its housing. Pellets landing in the bowl could also cause brief upward spikes. I noted that the 20 g decision should use sustained readings. In the retained demo code path, post-burst measurements are taken after at least 500 ms of settling and checked in a five-sample stability window. The notebook has no synchronized mass trace for the specific jam and impact observations.

The final ESP32 uplink uses TLS and Telegram's `sendMessage` endpoint. The meal text includes a sequence number, meal ID, timing information, bowl masses, BLE and vision states, classification, and a fault field. The 64-slot nonvolatile queue attempts the oldest pending record first. It removes a record on a successful server response. Motor control remains local.

![Final demo block diagram for Team 18](supporting%20document/figures/final-demo-block-diagram.png)

**Figure 6.** Final bench setup. BLE connects Pluto to the main controller. UART connects the camera node. The PC relays the Keysight readings, and the controller sends the meal record over Wi-Fi.

**Next.** Rehearse the whole sequence, confirm that a stuck pellet and a transient mass reading do not get interpreted as a successful fill, and retain the future per-trial mass and delivery logs. See [final bench procedure](supporting%20document/references/project/hardware/final-breadboard-demo/README-%E4%B8%AD%E6%96%87.md), [meal reporting code](supporting%20document/references/project/hardware/final-breadboard-demo/FeederBreadboardFinal/MealOutbox.h), and [TAL220B datasheet](https://cdn.sparkfun.com/assets/e/5/f/5/6/TAL220B.pdf).

## 2026-12-01 — Full demo rehearsal

**Objective.** Rehearse a complete meal with the bench configuration before the final demo.

**Work and outcome.** The last handwritten page records a complete trial run through the demo workflow. In the retained bench procedure, the operator tares the bowl, checks camera communication and motor direction, then starts `demo`. The controller weighs and dispenses toward the 20 g target, observes the feeding area, classifies the event, and queues or sends the meal report. The note documents that a rehearsal took place. It does not include trial counts, final per-run bowl weights, or Telegram delivery timestamps.

**Outcome to carry forward.** The team presentation reported the verification outcomes summarized below. I retain those claims at their recorded level of evidence. See the [final team presentation](supporting%20document/references/ECE445_Team18_Final_Presentation_Final.pptx).

## Verification summary

| Requirement | Acceptance check | Result in the retained record |
|---|---|---|
| B1 — fast near detection | At 0.5 m, reach `NEAR` within 2 s in at least 18 of 20 trials | **Missed by design.** The three qualifying query starts span 4 s from first to third. The 6 s figure budgets three complete 2 s rounds; it is not a measured latency. |
| B2 — remain far | At 3 m, remain `FAR` for 10 s in at least 18 of 20 trials | The team reported a pass. In the retained files, the serial measurements do not identify a 20-trial distance series. |
| B3 — decision samples and hysteresis | Use at least five valid advertisements and threshold separation ≥6 dB | **Partially met in the final mode.** The gap is 7 dB and `FAR` requires five rounds. `NEAR` can occur after three. |
| B4 — no BLE motor actuation | Monitor motor enable during 100 out-of-window near events | Team-reported pass. The firmware routes BLE to the vision decision. The 100-event hardware trace is unavailable. |
| C1 — valid meal record | Compare fields, sequence numbers, and absence of image data | Team-reported pass. Figure 7 shows three text-only meal records with consecutive sequence numbers, timestamps, bowl masses, BLE and vision states, classification, and fault status. |
| C2 — delivery within 10 s | Compare phone and classifier timestamps. Require at least 18 of 20 within 10 s. | Team-reported pass. The complete paired timestamp set is unavailable. |
| C3 — offline retention and replay | Queue ≥50 records during an outage, exercise one scheduled feed and a reboot, then check ordered delivery | **Partially verified.** After Wi-Fi reconnected, three queued records were delivered together. Figure 7 shows sequences 29–31 in order. The 64 slots are a code capacity. The full 50-record test, including reboot recovery, remains open. |
| C4 — remote isolation from the motor | Send malformed, duplicate, and unsolicited inputs while observing driver enable | Team-reported pass. The Telegram worker processes responses for reporting, and the local state machine owns motor commands. |

**Table 4.** BLE and Wi-Fi acceptance criteria from the October 2 Design Document and the final evidence available for my subsystems. The raw [BLE serial log](supporting%20document/evidence/pet01-serial-log.txt), [Pluto query capture](supporting%20document/evidence/pluto-v2-feedq-capture-excerpt.txt), and [team presentation](supporting%20document/references/ECE445_Team18_Final_Presentation_Final.pptx) support different parts of the record. Team-reported mechanical results belong with the team's supporting measurement records.

![Telegram screenshot showing three consecutive feeder records, sequences 29–31, all displayed at 11:14](supporting%20document/figures/telegram-offline-replay.png)

**Figure 7.** Phone-side evidence of the three-record replay. Telegram shows `demo-29`, `demo-30`, and `demo-31` in ascending order, all at 11:14. The test observation establishes that delivery followed Wi-Fi reconnection. The screenshot shows receipt order and minute-level timestamps. A synchronized controller and phone trace would be needed to evaluate the 10 s delivery requirement.

## Sources

1. University of Illinois Urbana-Champaign, ECE 445, “Lab Notebook” and “Lab Notebook Evaluation Sheet.” [Course guideline](https://courses.grainger.illinois.edu/ece445/guidelines/lab-notebook.asp) · [Evaluation sheet](https://courses.grainger.illinois.edu/ece445/documents/grading_rubrics/LN_evalsheet.pdf)
2. J. Pan, J. Zhang, and Z. Qian, “Vision-Assisted Pet Feeder,” proposal, October 2 Design Document, and final presentation, Fall 2026. [Proposal](supporting%20document/references/ECE_445_Project_Proposal.pdf) · [Design Document](supporting%20document/references/ECE_445_Design_Document_revised.pdf) · [Final Presentation](supporting%20document/references/ECE445_Team18_Final_Presentation_Final.pptx)
3. Bluetooth SIG, `Bluetooth Core Specification`, v6.1, Vol. 6, Parts A and B. [Physical layer and GFSK](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-61/out/en/low-energy-controller/physical-layer-specification.html) · [Link Layer framing and whitening](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-61/out/en/low-energy-controller/link-layer-specification.html)
4. Allegro MicroSystems, “A4988 DMOS Microstepping Driver with Translator”; SparkFun, “TAL220B load cell datasheet.” [A4988](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf) · [TAL220B](https://cdn.sparkfun.com/assets/e/5/f/5/6/TAL220B.pdf)
5. Analog Devices, “ADALM-PLUTO Software-Defined Radio Active Learning Module”; Telegram, “Telegram Bot API, sendMessage.” [Pluto](https://www.analog.com/en/resources/evaluation-hardware-and-software/evaluation-boards-kits/adalm-pluto.html) · [Telegram API](https://core.telegram.org/bots/api#sendmessage)
6. Team 18 firmware and trace sources used for supplementary reconstruction. [Pluto responder documentation](supporting%20document/references/project/hardware/pluto-ble-reply/README-%E4%B8%AD%E6%96%87.md) · [Final controller firmware](supporting%20document/references/project/hardware/final-breadboard-demo/FeederBreadboardFinal/FeederBreadboardFinal.ino) · [Retained raw serial log](supporting%20document/evidence/pet01-serial-log.txt) · [PCB recovery note](supporting%20document/references/project/Feeder_Breadboard_Recovery_Plan.md)

## Access notes for archived references

The attached reports preserve their original citations. The following links provide access to the corresponding material when an older citation URL is unavailable.

- Analog Devices [AD9361 Linux driver documentation](https://developer.analog.com/docs/linux/drivers/iio-transceiver/ad9361/).
- American Animal Hospital Association [2021 Nutrition and Weight Management Guidelines for Dogs and Cats (PDF)](https://www.aaha.org/wp-content/uploads/2021/06/new-2021-aaha-nutrition-and-weight-management-guidelines-with-ref.pdf).
- [2018 ACM Code of Ethics and Professional Conduct (archived full text)](https://www.codes-isss.org/www_subdomain/about-acm/acm-code-of-ethics-and-professional-conduct/) and an [IEEE-hosted Code of Ethics copy](https://ewh.ieee.org/cmte/substations/posted_documents/ieee_codeofethics.pdf).
- [MotionKing 17HS4401 specification](https://www.bastlik.cz/user/documents/upload/datasheet5/datasheet_17HS4401_EN.pdf) for the model identifier used in the revised design. The design's bill of materials left the supplier to be confirmed.

Some ECE 445 pages, including the Lab Notebook guideline, require Illinois course-site sign-in.


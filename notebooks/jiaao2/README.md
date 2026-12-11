# ECE 445 Individual Lab Notebook

**Jiaao Zhang · Team 18 · Fall 2026**  
Vision-Assisted Pet Feeder · August–December 2026

I worked on the feeder with Junwei Pan and Ziteng Qian. I trained and tested the cat detector, brought it up on the XIAO ESP32-S3 Sense, and checked its camera output during integration and the demo.

[Shared design and motor bench](#2026-08-25--project-concept) · [Vision development](#2026-10-12-to-2026-10-13--run-the-stock-cat-detector) · [Breadboard demo](#2026-12-02--demo-on-the-breadboard-controller) · [Verification summary](#vision-verification-summary) · [References](#references)

## 2026-08-25 — Project concept

**Objective.** Decide what a feeder should check after a scheduled meal starts.

We considered a package monitor and a laundry monitor before settling on a feeder for one pet and one bowl. The feeder gave us something concrete to measure. We could weigh food before and after dispensing to see whether it reached the bowl, then compare the camera observation with any weight change after the pet approached.

The distinction I wanted to keep for the camera was *cat at the bowl* versus *cat ate*. A camera could give us the first observation. We would use a drop in the weight reading to check the second. An empty scene, a cat standing at the bowl, and a cat leaving after a meal would make good first test cases.

## 2026-09-17 to 2026-09-18 — Proposal and subsystem interfaces

**Objective.** Specify what each subsystem supplies to the main controller.

We worked out the proposal around a scheduled meal, an auger, a weighed bowl, and camera observation. The vision hardware in the proposal was a Camera Module 3 and Raspberry Pi 5. We decided that the camera would report cat presence in the feeding zone. The main ESP32-S3 would run the meal sequence and combine that observation with weight information (Figure 1). That gave me a clear output to test while we were still building the rest of the feeder.

![Proposal block diagram showing meal scheduling, proximity, vision and weight inputs to the ESP32-S3.](01_proposal_blocks.png)

**Figure 1.** Proposal architecture, redrawn from the Team 18 Proposal and Design Document.

For the camera test, I wanted to fix the mount relative to the bowl and check an empty view before bringing in positive samples. A cat crossing the edge of the image would be useful alongside a cat with its head over the bowl. The frame has to show the feeding area clearly enough for the presence result to mean something.

## 2026-09-30 to 2026-10-02 — Design Document and meal control

**Objective.** Put the order of operations and the verification cases in writing.

The design sequence was to wait for the RTC alarm, weigh the bowl, fill if needed, observe the bowl, and classify the outcome. We planned one dispense transaction per meal. The stable reading was the median of five samples spanning at most 0.8 g. Equation (1) gives the amount to add. With a 20 g target and 5 g already in the bowl, the auger should add 15 g. Within 5 g of target, the design switches from coarse motion to shorter bursts.

$$
m_{\mathrm{add}}=\max(0,m_{\mathrm{target}}-m_{\mathrm{current}})
\tag{1}
$$

Once the feeder is observing the bowl, the camera gives a presence result and the scale gives a mass change. We wrote separate cases for **no approach**, **approach without eating**, and **consumption**. The design's controlled consumption case used at least 5 g removed. We planned to vary how much food was already in the bowl for the dispensing trials and change the camera scene independently for the presence checks.

## 2026-10-06 — Design Review and next prototype checks

**Objective.** Revise the camera hardware after the cost and implementation review.

The October 2 design in Figure 1 showed a Pi-based camera subsystem. After the review we moved toward an ESP32-S3 with PSRAM and eventually chose the XIAO ESP32-S3 Sense for the camera node. The expected output stayed the same: presence at the bowl. I needed to check whether a small detector could fit and run on the chip, then time the whole camera loop. We planned to bring up the camera and motor on separate bench setups first.

## 2026-10-12 to 2026-10-13 — A4988 breadboard bring-up

**Objective.** Set up the motor subsystem separately and check what it needs from the controller.

We set up the A4988 StepStick and bipolar stepper with the ESP32 development board. The retained bench wiring in Figure 2 uses GPIO4 for STEP, GPIO5 for DIR, and GPIO8 for active-low ENABLE. The motor supply was 12 V with a common ground. Pulses on STEP advance the motor at the driver's configured microstep size. [5]

![A4988 bench setup with an ESP32 development board, separate motor supply and bipolar stepper.](02_a4988_bench.png)

**Figure 2.** Control, ground, and winding connections for the shared A4988 bench. [5]

The team sketch supported 200-step moves, timed moves, and a stop command. The archived [host test](records/motor_firmware_host_test.txt) passed the 50, 100, and 200 steps/s cases in both directions and confirmed that idle outputs were disabled. Those were simulated checks. Portion accuracy still needed a loaded auger and a scale.

## 2026-10-12 to 2026-10-13 — Run the stock cat detector

**Objective.** Get a baseline from the stock detector and see how it handles non-cat images.

The first check was whether the stock model could handle the view around the bowl. My part was to run the detector on the XIAO ESP32-S3 Sense and send detections to the feeder controller. I started with ESPDet-Pico because it was small enough to try on the XIAO and gave us a bounding box. The input was 224 × 224. [1]

On the workstation preview, the model marked my face and a raccoon image as cats. I tried a confidence cutoff of 0.8. The raccoon still got a high score. I fine-tuned v1 on Open Images V7 with labeled cat boxes plus cat-free images of faces, other animals, and backgrounds. At the same 0.8 cutoff, v1 fired on fewer cat-free images and also missed more cats. I needed to pick a fresh threshold for v1 before comparing it with the stock model. [2]

## 2026-10-26 to 2026-11-01 — Recheck v1 and collect hard negatives

**Objective.** Compare detectors at similar recall and find examples that were still causing false alarms.

On November 1, I swept the confidence threshold on the validation set and kept the box-matching rule fixed. I picked a threshold for each model that gave at least 90% validation recall, then used that threshold on the test set. I kept two counts for the false alarms. I counted every unmatched box as an FP and counted each cat-free image with at least one surviving detection once. I used Equation (2) for the object-level scores.

$$
\mathrm{Recall}=\frac{TP}{TP+FN},
\qquad
\mathrm{Precision}=\frac{TP}{TP+FP}.
\tag{2}
$$

Here TP is a prediction matched to a labeled cat, and FN is a labeled cat that the model missed. The v1 model triggered on about 30% fewer cat-free test images than the stock detector and stayed above 90% test recall. I then ran v1 at a low threshold of 0.05 on a pool of candidate images, checked the detections by hand, and kept 288 cat-free images for D2. I left validation and test alone so I could compare the next model with v1. I still needed fresh clips from the feeder camera to check how well either model worked around the bowl.

## 2026-11-02 — v2, score fusion, and early INT8 tests

**Objective.** Cut false alarms without making every frame much slower on the XIAO.

V2 used the extra negatives from D2 and helped at some floating-point thresholds. I also tried a squeeze-and-excitation variant and a small classifier on the detector's cropped boxes. The crop classifier alone gave a lot of false detections. Multiplying its score by the detector score helped a little, and it would require another inference for every crop we checked. I kept v1 as the baseline.

I exported the model with ESP-PPQ. The 256 calibration images came from the training set and included 128 cat images, 96 hard negatives, and 32 ordinary negatives. At about 92% validation recall, v1 went from 100 false boxes in floating point to 172 with post-training quantization (PTQ). Trained quantization thresholds (TQT) and quantization-aware training (QAT) recovered some of the loss. The QAT checkpoint still missed the false-positive target. I took v1 INT8 PTQ forward for the first camera tests and planned to check the cutoff on the device. [3]

## 2026-11-16 to 2026-11-18 — Get frames and detections on the XIAO

**Objective.** Verify model loading, live image capture, and the preview on the board by itself.

I re-exported v1 INT8 and built the firmware on November 18. Build setup was ESP-PPQ 1.0.3, ESP-DL 3.1.3, and ESP-IDF 5.4. The firmware embedded the 499,296-byte model in flash and had a fixed JPEG for a boot-time inference check. I flashed over USB and got onboard camera frames and detections around November 18. [1, 3]

The bench path in Figure 3 was camera JPEG → RGB → 224 × 224 input → on-device detection. The workstation preview drew the boxes on the JPEG that produced them. I could check framing and box positions before integrating with the feeder. Figure 4 shows the adapter used to carry the XIAO's presence result to the main controller.

![XIAO processing path for live and replay JPEGs and the USB preview.](03_xiao_preview.png)

**Figure 3.** XIAO camera and replay test setup.

![Vision UART adapter board layout with J1 and J2 connectors labeled.](04_vision_uart_adapter.png)

**Figure 4.** Vision adapter PCB layout used for the XIAO-to-controller interface. Team 18 final presentation, slide 14.

## 2026-11-30 — Camera timing, replay and thresholds

**Objective.** Check how capture resolution affects the preview, and see how many face false alarms a higher cutoff removes.

I compared live QVGA and VGA on the same XIAO and kept the model input at 224 × 224. I timed frames actually drawn by the browser. The first VGA build had 16 framebuffer overflow messages in the sampled USB log. I tried a 128 KiB JPEG buffer in PSRAM and repeated the VGA run. The second sample had zero overflow messages. Its JPEGs were smaller than the largest frames in the first run. I kept QVGA as the timing baseline. Both capture modes fell short of the 5 FPS target. The main change in Table 1 was decode time.

**Table 1.** Vision preview timing from the [QVGA sample](records/qvga_preview_summary.json) and [VGA sample](records/vga_preview_summary.json).

| Measurement | QVGA, 320 × 240 | VGA, 640 × 480 |
| --- | ---: | ---: |
| Frames drawn | 72 | 110 |
| Browser rate | 3.65 FPS | 2.47 FPS |
| Median inference | 148.55 ms | 149.89 ms |
| Median JPEG decode | 15.55 ms | 56.77 ms |
| PSRAM available at send | 7.09 MiB | 6.30 MiB |

I then ran the same saved JPEGs through the board so I could compare thresholds without changing the scene. The base firmware used a 0.25 cutoff and NMS IoU 0.70. I used 39 cat frames and 36 face images for the study, then checked another 23 cat and 32 no-cat photos. Table 2 shows the cost of moving the cutoff. On the study set, 0.35 removed six face false alarms and also lost two true cat frames. Figure 5 shows how low one displayed score could be. A partial face in the study still scored 0.731.

**Table 2.** Static board-replay results at selected thresholds. Full counts are in the [study CSV](records/study_threshold_counts.csv) and [holdout CSV](records/holdout_threshold_counts.csv). Counts are per image.

| Cutoff | Study false alarms / 36 | Study cats detected / 39 | Holdout false alarms / 32 | Holdout cats detected / 23 |
| --- | ---: | ---: | ---: | ---: |
| 0.25 | 9 | 35 | 4 | 17 |
| 0.35 | 3 | 33 | 2 | 16 |
| 0.45 | 2 | 30 | 2 | 15 |

![Workstation preview with a green bounding box and the displayed score cat 26.9 percent.](05_preview_low_score.png)

**Figure 5.** Low-confidence detection in the board preview. Team 18 final presentation, slide 13.

Several confidence settings gave the same result. Near the cutoff, the observed logits were spaced by about 0.5, so the sigmoid in Equation (3) turned them into a few score levels. For example, a logit of −1 gave 0.269 and −0.5 gave 0.378. There was no new score level between cutoffs of 0.30 and 0.35 in this test. Two trials with finer score outputs let me tune between more levels. At 0.25, each reduced false alarms from 13 to 10 across the combined study and holdout while still detecting 52 of 62 cat images. I restored v1 INT8 PTQ after the trials.

$$
p(z)=\frac{1}{1+e^{-z}}
\tag{3}
$$

### Attention blocks

I wanted to see if changing the features could help with the false detections I was seeing. I tested five blocks offline on November 30. SE, ECA, CA and SimAM went on the P3, P4 and P5 outputs before the detection head. I only put PSA on P5 to keep the number of positions small. [4]

**Table 3.** Mean test precision after QAT, three seeds per model. For each run I picked the cutoff at 90% recall or higher on validation and used it unchanged on test.

| Block | Calculation | Test precision |
| --- | --- | ---: |
| Baseline | ESPDet-Pico with the same training and evaluation setup. | 55.9% |
| SE (Squeeze-and-Excitation) | Average each feature channel over height and width. Two layers turn the averages into one weight per channel. | 55.6% |
| ECA (Efficient Channel Attention) | Start with the same channel averages. A short 1D convolution mixes neighboring channels to get the weights. | 54.4% |
| CA (Coordinate Attention) | Pool along height and width separately. Multiply each feature by its row and column weights. | 61.1% |
| SimAM (Simple Attention Module) | Divide the squared deviation from the channel mean by a term based on channel variance. A sigmoid gives a weight for each activation. The block is parameter-free. | 60.7% (mixed precision) |
| PSA (P5 self-attention) | At each of the 49 P5 positions, use query–key scores and softmax to mix value vectors. Add the result back to P5. | 54.6% |

CA ranked first with QAT, 5.2 points above baseline. It scored 33.0% with PTQ. SimAM also improved in all three seeds with its attention ops at INT16. All three pure INT8 PTQ SimAM runs missed the validation recall target. The gains for CA and SimAM were smaller than the 6.2-point cutoff we had set for a clear improvement. I put CA first on the list for a future board test.

## 2026-12-01 — Switch to the breadboard setup

**Objective.** Get the camera and weighing paths working with the replacement controller for the demo.

After rework on the custom main board (Figure 6), the team checked the 12 V, 5 V and 3.3 V rails. The ESP32 remained inaccessible over USB-C. We had assembled the board in two stages, and the soldered components prevented the stencil from sitting flat for the second pass. We suspected fine-pitch joints and switched to a breadboard build. With no breadboard-ready HX711, we read the TAL220B load cell's differential output on a Keysight 34461A and relayed the readings through a PC. Figure 7 shows how the XIAO and scale paths fit into the new setup.

![Photograph of the partially assembled custom feeder controller PCB.](06_main_pcb.jpeg)

**Figure 6.** Team 18 main PCB during assembly and bring-up. Team 18 final presentation, slide 20.

![Demo block diagram with XIAO detections and DMM-based scale readings entering the breadboard ESP32-S3.](07_demo_blocks.png)

**Figure 7.** Relevant demo signal paths, redrawn from the final system diagram and weight-control slide.

## 2026-12-02 — Demo on the breadboard controller

**Objective.** Check that a live cat detection and a measured drop in bowl mass can produce a feeding report.

The bench demo filled toward 20 g and then observed the bowl. The XIAO still ran v1 INT8 PTQ and used a three-of-five-frame vote for cat presence. We saw the whole sequence run once: the XIAO sent a live cat detection, the bowl mass dropped, and the feeder issued a feeding report. The retained controller code checks for a fresh, stable mass drop of at least 5 g alongside cat presence to classify consumption.

## 2026-12-07 — Presentation and remaining checks

**Objective.** Put the vision verification results in one place and make a short list of tests to run next.

I presented the cat detector, the hard-negative fine-tuning, the INT8 board build, and the attention results. I wanted to go back to the missed cats and see how much of the problem came from the bowl view and how much came from quantization.

## Vision verification summary

The holdout accuracy in Table 4 comes directly from Table 2 at 0.25: 17 correct cat images and 28 correct no-cat images, or 45/55.

**Table 4.** Final vision verification status and follow-up.

| Check | Observation | Follow-up |
| --- | --- | --- |
| Preview at least 5 FPS | 3.65 FPS in QVGA, 2.47 FPS in VGA. Target missed. | Time capture, decode, inference and output separately. Test a crop around the bowl. |
| At least 90% cat presence accuracy | 45/55 (81.8%) on held-out board replay. Target missed. | Collect labeled footage from the installed bowl view, including occlusion and changes in lighting. |
| Recover float-level precision | QAT + CA reached 61.1% offline. The float baseline was 61.0%. | Export the CA candidate and repeat the board tests, including speed and memory. |
| Live detection to feeding report | One complete demo event. | Test a cat leaving without eating and a person crossing the camera view. Log detection times and bowl-mass changes. |

## References

1. Espressif Systems, [ESP-Detection](https://github.com/espressif/esp-detection).
2. Google Research, [Open Images Dataset V7](https://storage.googleapis.com/openimages/web/index.html).
3. Espressif Systems, [ESP-DL User Guide](https://docs.espressif.com/projects/esp-dl/en/latest/introduction/readme.html), including ESP-PPQ export and deployment documentation.
4. Q. Hou et al., [Coordinate Attention](https://openaccess.thecvf.com/content/CVPR2021/papers/Hou_Coordinate_Attention_for_Efficient_Mobile_Network_Design_CVPR_2021_paper.pdf).
5. Allegro MicroSystems, [A4988 DMOS Microstepping Driver with Translator and Overcurrent Protection](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf), datasheet.

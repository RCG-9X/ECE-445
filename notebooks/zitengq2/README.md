# Ziteng Qian’s ECE 445 Lab Notebook

**UIUC ECE 445 Senior Design Laboratory · Fall 2026 · Team 18**  
**Project** Vision-Assisted Pet Feeder  
**Teammates** Jiaao Zhang and Junwei Pan · **TA** Pusong Li

I designed and fitted the printed dispensing mechanism, worked on the weighing system from the load-cell mount through data acquisition and feedback, and designed, populated and debugged the main-control PCB. I also handled component sourcing and followed delayed orders through receiving.

I reconstructed these entries from retained project records. Dates are Urbana local time and identify the work, correspondence, or source date given in each entry. Photographs without a verified capture date are marked as undated. I personally reviewed and approved this revision on 2026-12-10 (Central Time). The typed signatures correspond to this approval date. The entry headings retain the dates of the engineering work and supporting records.

## Contents

[September · Definition and parts planning](#september) · [October · Design and bench work](#october) · [November · Fabrication and integration](#november) · [December · Bring-up, demo and verification](#december) · [Datasheet parameters](#datasheet-parameters-used-in-the-design) · [References](#references)

### Individual contribution index

| Responsibility | Work | Entries |
| --- | --- | --- |
| Physical design | Hopper, saddle, barrel, auger, coupling and motor mount | [Food path](#2026-10-02--food-path-and-control-requirements), [saddle](#2026-11-03--curved-saddle-and-print-preparation), [coupling](#2026-11-03--motor-mounts-and-coupling-variants), [Demo24](#week-of-2026-11-30--demo24-direct-drive) |
| Mechanical assembly | Slicing, printing, fit-up and alignment checks | [Build plate](#2026-11-03--curved-saddle-and-print-preparation), [fit-up](#2026-11-04--first-mechanical-fit-up) |
| Weighing system | TAL220B installation, tare and span, stable mass and DMM acquisition | [HX711 bench workflow](#2026-10--hx711-bench-calibration-workflow), [load path](#2026-11--bowl-support-and-scale-installation), [DMM and relay](#late-2026-11-to-2026-12-02--instrument-based-weighing) |
| PCB design | Power entry, regulators, controller, motor driver and bridge ADC | [Schematic](#2026-10-08--mainboard-schematic-and-interfaces), [layout](#2026-10-08--two-layer-board-compaction), [BOM update](#2026-10-13--assembly-values-and-bom) |
| PCB assembly and integration | Component population, paste application, startup diagnosis and module fallback | [Assembly](#2026-11-30--staged-board-population), [bring-up](#late-2026-11-to-2026-12-02--pcb-startup-investigation), [live demo](#2026-12-02--final-demo) |
| Procurement | Inventory, orders, substitutions and receiving | [Parts planning](#2026-09-22--breakouts-and-initial-purchasing), [cart consolidation](#2026-10-20-to-2026-10-23--consolidating-orders), [shipping follow-up](#2026-11-10-to-2026-11-13--digikey-recovery) |
| Verification | Acceptance methods, reported outcomes and outstanding tests | [Design sequence](#2026-10-02--food-path-and-control-requirements), [demo](#2026-12-02--final-demo), [requirement review](#2026-12-09--verification-closeout) |

The [source notes](evidence/source-notes.md) define the evidence terms used in the verification tables. Dates in filenames and source creation times are identified as such.

## September

### 2026-09-01 — RFA concept

**Author:** Ziteng Qian

**Objective.** Establish how the feeder would tell whether a requested amount of food reached the bowl.

**Work.** The initial team proposal used pet presence to trigger feeding. A motor drove an auger, and the bowl scale closed the loop on delivered food. This gave us a way to detect poor delivery even when the motor received the expected steps. The camera and remote event record depended on the measured mass change and pet presence.

**Evidence.** [PACE project description and September discussion](evidence/source-notes.md#september-rfa-proposal-and-purchasing).

**Signature:** Ziteng Qian

### 2026-09-02 to 2026-09-03 — Single-bowl operating sequence

**Author:** Ziteng Qian

**Objective.** Respond to feedback about multiple pets and leftover food.

**Work.** We reduced the scope to one pet and one bowl. The revised sequence weighed food already in the bowl, then fed only the deficit at the scheduled meal time. The professor recommended retaining proximity detection. BLE subsequently served as a coarse cue for camera activity, and the scale provided the quantity fed and an estimate of food removed. This set the design priority for my work: a repeatable food path and an independent bowl support.

**Evidence.** [September 2–3 messages preserved in the September 8 PACE copy](evidence/source-notes.md#september-rfa-proposal-and-purchasing).

**Signature:** Ziteng Qian

### 2026-09-19 — Proposal baseline

**Author:** Ziteng Qian

**Objective.** Define the initial hardware blocks and interfaces before ordering parts.

**Work.** We planned an ESP32-S3 controller, a 5 kg TAL220B and HX711 for the bowl, and a NEMA-17 driven by an A4988 for the auger. The dispensing controller would issue motor commands, wait for the bowl to settle, and decide whether another burst was needed. I concentrated on the mechanism, weighing interface and controller hardware. The Pi/camera, collar beacon and RTC were part of the proposal baseline. Their roles evolved as the integration plan changed.

**Evidence.** [Project handoff and proposal date](evidence/source-notes.md#september-rfa-proposal-and-purchasing). September 19 is the date stated in the handoff.

**Signature:** Ziteng Qian

### 2026-09-22 — Breakouts and initial purchasing

**Author:** Ziteng Qian

**Objective.** Get a bench path to motor and sensor testing while the custom parts were still being designed.

**Work.** I sent Pusong a list covering the ESP32-S3 dev board, TAL220B, HX711 breakout, 17HS4401 NEMA-17, A4988 carrier and RTC breakout. I held off on ordering the bracket, coupling, auger, hopper and final PCB parts before their geometry or schematic was stable. Pusong confirmed that breadboards and wire were expected from the lab and advised against counting on a new Raspberry Pi under the $150 team parts budget. A bench supply let us defer selection of the standalone 12 V adapter.

**Evidence.** [Purchasing correspondence](evidence/procurement.md#planning-and-inventory). The TA reply is dated September 22 Central and September 23 UTC.

**Signature:** Ziteng Qian

## October

### 2026-10-02 — Food path and control requirements

**Author:** Ziteng Qian

**Objective.** Define the mechanical stack and the quantities the control loop had to achieve.

**Work.** I laid out a gravity-fed hopper, inlet adapter, barrel and auger, with a short chute above the bowl. The motor mount and barrel need a common support to keep their axes aligned. The bowl needs a separate load path so hopper weight or frame contact cannot change the reading. The chute also needs clearance above the bowl for vibration, bowl removal and cleaning. A dose is planned from the settled starting mass and recalculated after each burst.

**Calculation 1 · Food deficit.** The target is 20.0 g total. A settled 8.0 g residual calls for 12.0 g of additional food. Motion stops once the remaining deficit is zero or negative.

$$
m_{\mathrm{required}}=\max(0,\ m_{\mathrm{target}}-m_{\mathrm{initial}})=\max(0,20.0-8.0)=12.0\ \mathrm{g}
\tag{1}
$$

**Calculation 2 · Error allocation.** Table 5 called for 18.0–22.0 g in at least nine of ten trials and at most one dispensing transaction per meal. Our §2.11 conservative overfill budget allowed 0.5 g weighing error, 0.8 g in one fine burst, and 0.6 g from pellets still falling. The resulting 0.1 g margin made settling and chute geometry important. These are design allocations.

$$
e_{\mathrm{budget}}=0.5+0.8+0.6=1.9\ \mathrm{g},\qquad 2.0-1.9=0.1\ \mathrm{g}
\tag{2}
$$

I contributed the coarse/fine and low-gain fault logic. In the design, a deficit above 5 g calls for coarse motion. Fine bursts near the target are followed by at least 300 ms before another stable reading. Two consecutive bursts totaling under 0.5 g trigger a low-delivery fault. Motor-on time is capped at 15 s per meal. A low gain can indicate an empty hopper, a blocked chute or a slipping drive. Weight alone cannot identify which one occurred. Figure 1 shows the proposed control sequence.

![Coarse and fine dispensing sequence after settled bowl measurements](images/weighing/dispense-control.png)

*Figure 1. Calculated control-flow illustration from the Design Document §2.7 and final report Figure 10.*

**Evidence.** [Design Document §§2.2, 2.7 and 2.11, Table 5](evidence/design-document-2026-10-02.pdf).

**Signature:** Ziteng Qian

### 2026-10-05 to 2026-10-06 — Lab inventory and alternates

**Author:** Ziteng Qian

**Objective.** Identify what the lab could provide and what needed compatible vendor stock.

**Work.** I asked about the proposed electronics, lab camera and load-cell alternatives, passives and standard hardware. Pusong cautioned that the online inventory might be stale and offered to check the cabinet. He suggested checking the available ESP32-S3-WROOM-1-N16 as a possible substitute. The compact board configuration still specifies the N8R8. I kept the proposed replacements conditional on footprint, rating and stock, and counted on a bench supply for initial 12 V work.

**Evidence.** [October 5–6 inventory notes](evidence/procurement.md#planning-and-inventory).

**Signature:** Ziteng Qian

### 2026-10-08 — Mainboard schematic and interfaces

**Author:** Ziteng Qian

**Objective.** Route power and signals so the motor, scale, schedule and vision link could be brought up independently.

**Work.** The team's October 8 repository commit contains an early set of hierarchical schematics. I use the separately saved R4 KiCad project for the board-level circuit details below. J1 supplies the system. The 12 V path passes through F1 and a series reverse-protection diode D2, with D5 for transient clamping. C15 is a 220 µF, 35 V bulk capacitor on the motor path. The protected input feeds U2 and two fixed-output buck stages. U5/AP63205 provides 5 V to the analog weighing supply. U6/AP63203 provides 3.3 V to the controller and digital circuitry. The prototype design budgets are subject to load and thermal tests.

| Path | R4 design detail |
| --- | --- |
| U1 ESP32-S3-WROOM-1-N8R8 | EN is used for reset and GPIO0 selects the boot strap. USB D−/D+ use GPIO19/20. J9 carries native USB data and programming. Its VBUS serves the protection circuit. J1 supplies board power. |
| U2 A4988SETTR-T | GPIO6/7 are STEP/DIR. GPIO15 commands RUN. GPIO16 reads the active-low enable net as an input. J2 exposes two coil pairs. |
| U3 HX711 | J3 pins 1–4 are excitation, return, A+ and A−. GPIO4 reads DOUT, GPIO5 drives PD_SCK. Channel A gain 128 and RATE low give the specified 10 samples/s interface. |
| U4 DS3231MZ+ | GPIO9/10 provide I²C, GPIO11 receives the RTC interrupt, and J8 provides backup battery power. The clock retains time for the scheduled-meal design. |
| Vision and bench interfaces | GPIO17/18 are the 3.3 V UART path through J4. The vision node is powered separately. J5 is a service UART with a local reference. The standard R58 fit leaves J6’s optional lid circuit inactive. |

**Calculation 3 · Buck output capacitance.** Each regulator has three nominal 22 µF output MLCCs in parallel. The 5 V branch uses a 4.7 µH L1 and the 3.3 V branch a 6.8 µH L2. The capacitance sum is a BOM value before DC bias and tolerance. Ripple, heating and transient response need a bench check.

$$
C_{\mathrm{out,nom}}=3(22\ \mu\mathrm{F})=66\ \mu\mathrm{F}
\tag{3}
$$

**Calculation 4 · Motor current.** With R11/R12 each 0.10 Ω, setting RV1 to 0.64 V at TP5 gives a nominal 0.80 A trip reference. The demonstration StepStick uses its own shunt values and current setting. Phase current, thermal behavior and delivered torque still require measurement.

$$
I_{\mathrm{trip}}=\frac{V_{\mathrm{REF}}}{8R_S}
=\frac{0.64\ \mathrm{V}}{8(0.10\ \Omega)}=0.80\ \mathrm{A}
\tag{4}
$$

Figures 2–8 show the integrated design and its original KiCad sheets. I use the full schematic and connector map when following named nets across sheets.

![R4 system architecture including input protection, regulators, controller and loads](images/pcb/r4-system-blocks.png)

*Figure 2. R4 architecture diagram drawn from the KiCad sheets and net labels.*

![R4 power schematic with input protection and AP63205 and AP63203 buck stages](images/pcb/r4-power-schematic.png)

*Figure 3. R4 KiCad sheet 3, 12 V protection and the regulated branches.*

![R4 ESP32-S3 controller schematic](images/pcb/r4-esp32-schematic.png)

*Figure 4. R4 KiCad sheet 2, controller, EN/BOOT and native USB.*

![R4 A4988 schematic showing motor driver and enable circuit](images/pcb/r4-a4988-schematic.png)

*Figure 5. R4 KiCad sheet 4, A4988 coil drive, current sense and default-disable circuit.*

![R4 HX711 weighing schematic](images/pcb/r4-hx711-schematic.png)

*Figure 6. R4 KiCad sheet 5, HX711 regulator, bridge input and data path.*

![R4 DS3231M clock schematic](images/pcb/r4-rtc-schematic.png)

*Figure 7. R4 KiCad sheet 6, DS3231M RTC with battery backup.*

![R4 external interfaces and test points](images/pcb/r4-external-interfaces.png)

*Figure 8. R4 KiCad sheet 7, external interfaces and bring-up points.*

**Evidence.** [Early Git commit](https://github.com/RCG-9X/ECE-445/commit/0008b76e2efeff137b11864825e9df7e28b786d8) · [R4 native files and fabrication outputs](evidence/pcb/README.md) · [Full schematic PDF](evidence/pcb/r4-mainboard-schematic.pdf).

**Signature:** Ziteng Qian

### 2026-10-08 — Two-layer board compaction

**Author:** Ziteng Qian

**Objective.** Bring the mainboard inside the 100 mm outline while retaining the interface architecture.

**Work.** I compacted the board from 120 × 100 mm to 99.9 × 99.9 mm. The layout collects input protection and the buck stages along the lower edge, places the HX711 beside the bridge-side circuitry, and places the ESP32-S3 module at the upper edge. With a small bridge signal and a switched motor load, this makes short sensor wiring and deliberate return paths easier to inspect. Both copper layers contain ground pours. The release comparison records unchanged footprint/pad/net signatures and no reported ERC/DRC violations for that R4 release. Actual regulator noise and coupling into the scale still required a bench test.

**Calculation 5 · Board area reduction.**

$$
r_A=100\left(1-\frac{(99.9\ \mathrm{mm})^2}{120\ \mathrm{mm}\times100\ \mathrm{mm}}\right)=16.83325\%
\tag{5}
$$

Figures 9–12 show the routing, placement and three-dimensional board view from the R4 file.

![R4 board top copper routing](images/pcb/r4-top-copper.png)

*Figure 9. R4 top copper with board edge, exported from KiCad.*

![R4 board bottom copper routing](images/pcb/r4-bottom-copper.png)

*Figure 10. R4 bottom copper in board coordinates, exported from KiCad.*

![R4 PCB front fabrication and placement layer](images/pcb/r4-placement.png)

*Figure 11. R4 component placement in the front fabrication layer. See the PCB archive for the placement file and identifiers.*

![Three-dimensional KiCad render of the R4 board](images/pcb/r4-board-3d.png)

*Figure 12. R4 KiCad 3D board rendering. Only models available to the renderer are shown.*

**Evidence.** [R4 layout, release checks and fabrication artifacts](evidence/pcb/README.md).

**Signature:** Ziteng Qian

### 2026-10-08 — Stepper bench preparation

**Author:** Ziteng Qian

**Objective.** Verify commands and coil direction on a carrier before relying on the custom PCB.

**Work.** We prepared an ESP32-S3 dev board, A4988 carrier and NEMA-17 on the bench. The October sketch uses GPIO4 STEP, GPIO5 DIR, GPIO6 for tied RESET/SLEEP, and GPIO8 for active-low carrier ENABLE. The run sheet calls for shared ground, carrier 3.3 V logic and separate current-limited 12 V VMOT. It specifies coil continuity checks with power off, local bulk capacitance at VMOT, and setting the carrier current limit from its marked shunt. The cabling and motor are visible in Figure 13. Figure 14 gives the run-sheet wiring and bench commands. This bench map differs from the R4 map.

**Test.** Open the serial monitor at 115200 baud, run `m 100` and `r 100` with the shaft unloaded, and check opposite rotation and `MOTOR_DONE`. Check that the outputs disable after motion and that the `!` input aborts the command. The sketch uses 1,200 µs per half-period outside software overhead. Canvas recorded a grading timestamp of October 15. The archived sketch, proposed run sheet and photo do not provide trial-level outputs.

![ESP32 development board and wired breadboard connected to a benchtop stepper](images/testing/01-breadboard-stepper.jpg)

*Figure 13. Breadboard and separate stepper motor. Original project photograph, capture date unconfirmed.*

![A4988 breadboard wiring showing individual controller, power and motor terminals](images/testing/stepper-breadboard-wiring.png)

*Figure 14. October stepper wiring from the bench run sheet and archived sketch. The bulk capacitor and pull-resistor recommendations are documented design choices. The photo does not establish that the parts were installed.*

**Evidence.** [Original sketch and procedure](evidence/firmware/README.md#october-breadboard-sketch) · [bench date record](evidence/source-notes.md#october-design-bench-and-assembly).

**Signature:** Ziteng Qian

### 2026-10 — HX711 bench calibration workflow

**Author:** Ziteng Qian

**Objective.** Check the scale interface and calibration workflow independently of auger motion.

**Work.** We included an optional HX711 breakout in the October bench sketch. A 3.3 V-compatible module uses GPIO13 DOUT and GPIO12 SCK. I use the bridge and excitation labels to verify the load-cell wiring. Figure 15 shows the feedback chain. Figure 16 shows the October breakout wiring and calibration controls. In the sketch, `z` stores an offset from ten unloaded readings. `c <mass_g>` uses ten loaded readings and accepts a known reference in (0, 2,000] g if the absolute raw change is at least 100 counts. `w` averages three converted readings. The bench feed routine is disabled in the archived sketch unless the mechanics flag is changed.

**Calculation 6 · Tare and span.** Preserve the sign of the load step when calculating counts per gram. The motor is off while checking zero, applying the reference mass, and checking a separate mass. The same two-point method can be expressed in volts for the DMM path. October raw calibration outputs and an actual factor were not recovered.

$$
k_c=\frac{c_{\mathrm{ref}}-c_0}{m_{\mathrm{ref}}},\qquad
k_v=\frac{V_{\mathrm{ref}}-V_0}{m_{\mathrm{ref}}},\qquad
\hat m=\frac{c-c_0}{k_c}\ \text{or}\ \frac{V_d-V_0}{k_v}
\tag{6}
$$

![Original load cell, HX711, controller, motor driver and bowl loop](images/weighing/original-hx711-loop.png)

*Figure 15. Original HX711 feedback architecture, redrawn from the Design Document and bench interface notes.*

![HX711 calibration wiring from bridge through breakout to ESP32-S3](images/testing/hx711-calibration-wiring.png)

*Figure 16. October optional HX711 breakout wiring and calibration sequence. The GPIO assignments and commands are from the bench sketch. No physical calibration result is inferred from this diagram.*

**Evidence.** [Archived bench code and calibration traceability](evidence/firmware/README.md#october-breadboard-sketch).

**Signature:** Ziteng Qian

### 2026-10-13 — Assembly values and BOM

**Author:** Ziteng Qian

**Objective.** Use stock-compatible passives without changing R4 copper or weakening the measurement interface.

**Work.** I updated the assembly BOM against the E-Shop list. In the HX711 regulator, R31 connects excitation to VFB and R30 connects VFB to ground. The new values form a matched pair. I retained the two 100 Ω input series resistors and the 10 nF C0G differential filter across the input pair. The 100 nF 0805 replacements were specified as 50 V X7R. I kept the bare SOP-16 HX711 separate from the bench breakout. The assembly update leaves routing and footprints in place.

**Calculation 7 · Bridge excitation.** The HX711 feedback circuit regulates VFB near the nominal 1.25 V reference. The verified netlist placement gives 4.299 V for R31/R30 = 20/8.2 kΩ and 4.356 V for 82/33 kΩ. This is the R4 on-board regulator. The bench DMM used a separate 5 V source. A board test would measure the actual excitation at the bridge with its load attached.

$$
V_{\mathrm{EXC}}=V_{\mathrm{BG}}\left(1+\frac{R31}{R30}\right),\qquad
1.25\left(1+\frac{20}{8.2}\right)=4.299\ \mathrm{V},\qquad
1.25\left(1+\frac{82}{33}\right)=4.356\ \mathrm{V}
\tag{7}
$$

**Evidence.** [October 13 assembly update](evidence/pcb/r4-assembly-update-2026-10-13.md) · [BOM](evidence/pcb/r4-assembly-bom.csv) · [HX711 reference](evidence/references/references.md#manufacturer-documentation).

**Signature:** Ziteng Qian

### 2026-10-20 to 2026-10-23 — Consolidating orders

**Author:** Ziteng Qian

**Objective.** Match the BOM to stock, keep the university orders traceable and avoid delaying assembly on individual parts.

**Work.** I sent the first requests October 20. The TA asked for shared carts, consolidation of DigiKey lines, another check for backorders and sourcing outside LCSC for the university purchase. I resubmitted October 23. The early cart quotes differed from the approved amounts, and the later vendor acknowledgment carried separate shipping and tariffs. I tracked those as separate figures.

**Evidence.** [Cart and inventory chronology](evidence/procurement.md).

**Signature:** Ziteng Qian

### 2026-10-23 to 2026-10-27 — Mouser regulators and passives

**Author:** Ziteng Qian

**Objective.** Get the power-stage parts and connector into the lab.

**Work.** Mouser #265096 was ordered October 23 at a portal total of $21.85 and marked picked up October 27. The vendor acknowledgment lists both AP6320x regulators, the 6.8 µH L2 inductor, the terminal block and several capacitors. The 4.7 µH L1 was a separate sourcing issue. I kept L1 open on the BOM until a compatible part could be traced.

**Evidence.** [Mouser vendor line items and receipt](evidence/procurement.md#mouser-265096).

**Signature:** Ziteng Qian

### 2026-10-26 to 2026-10-28 — DigiKey cart return

**Author:** Ziteng Qian

**Objective.** Fix the shared-cart access issue and identify whether the order duplicated another purchaser’s request.

**Work.** Purchasing reported a broken DigiKey link October 26. The next day it returned the $146.49 request over possible duplication. I supplied a corrected link and resubmitted on October 28. Pusong identified it as our only DigiKey request, and the portal marked it Purchased. The November follow-up established when Purchasing actually submitted it to the vendor.

**Evidence.** [DigiKey #265733 notices and follow-up](evidence/procurement.md#digikey-265733).

**Signature:** Ziteng Qian

### 2026-10-26 to 2026-11-02 — Bare HX711 replacement

**Author:** Ziteng Qian

**Objective.** Replace the unavailable PCB ADC without changing the footprint or bench plan.

**Work.** The Tindie/UniTek #265267 request covered one bare HX711. The vendor refunded $15.99 including $9.00 shipping, with the October 27 notice forwarded October 28. I requested an Amazon five-pack of bare SOP-16 ICs. Purchasing ordered #265846 October 29 for $7.99 and marked it picked up November 2. That supplied candidate parts for the PCB, while the breakout remained separately identified for bench testing.

**Evidence.** [Tindie refund and Amazon pickup](evidence/procurement.md#hx711-and-ble-requests).

**Signature:** Ziteng Qian

### 2026-10-30 — Beacon order returned

**Author:** Ziteng Qian

**Objective.** Confirm whether the proposed collar beacon had a purchase path.

**Work.** Purchasing returned my $19.45 Blue Charm BC021 request pending approval. I kept the beacon as a sourcing option. In the December demonstration we used the team’s ADALM-Pluto path for the proximity cue. The available purchasing notices establish the return only.

**Evidence.** [BC021 request and return](evidence/procurement.md#hx711-and-ble-requests) · [final demo](#2026-12-02--final-demo).

**Signature:** Ziteng Qian

## November

### 2026-11-03 — Curved saddle and print preparation

**Author:** Ziteng Qian

**Objective.** Join the tapered hopper to the curved barrel without recutting the inlet and make the assembly removable.

**Work.** The horizontal V0 food path had a Ø52 mm outside barrel, Ø44 mm bore and a nominal Ø32 mm inlet. The hopper outlet was Ø36 mm outside, with an approximately Ø29 mm food opening. I placed a tapered female seat over the barrel with a Ø29.4 mm through-passage. V1 supplied a concave mating surface and temporary external retention. V2 adds two lower curved cradles, two over-rim hooks and six printed snap pins. Four pins are intended for the cradle ears and two retain the hooks. The joint supports the hopper without metal screws in this prototype arrangement. Correct inlet alignment and feed-path cleanup remain essential before pellets are introduced.

**Calculation 8 · Hopper seat.** The Ø36.90 mm socket base around the nominal Ø36.00 mm outlet gives 0.45 mm radial allowance. The socket is 13 mm tall. The taper and print variation affect the final insertion depth.

$$
c_{\mathrm{socket}}=(36.90-36.00)/2=0.45\ \mathrm{mm}
\tag{8}
$$

**Calculation 9 · Saddle curvature.** The concave saddle radius is 26.35 mm on the nominal Ø52 mm tube. The radial allowance is 0.35 mm. These are nominal CAD fits, with curvature and taper coupons provided to check the actual prints.

$$
c_{\mathrm{saddle}}=26.35-52.00/2=0.35\ \mathrm{mm}
\tag{9}
$$

**Print preparation.** The dated November 3 Bambu Studio screenshot records the V2 parts arranged on one build plate. I oriented the saddle rim down and the cradle/hook pieces flat. The saved connector exports specify X1 Carbon, PLA profile, 0.4 mm nozzle, 0.20 mm layers, four walls, 40% infill and no supports. The fit coupons help detect first-layer expansion or curvature interference before a new full plate. I planned to clear loose material and check that overhangs and pin bores remained accessible. The archive specifies settings for the saved jobs. Material and machine settings for the physical prints were not logged. Figures 17–20 show the horizontal concept, revision geometry, and saved build plate.

![V0 CAD renders of hopper transition, barrel and auger flight](images/mechanical/horizontal-v0-food-path.png)

*Figure 17. Original horizontal V0 STEP geometry rendered as three separate views.*

![Saddle V1 and V2 CAD models with retention parts](images/mechanical/saddle-v1-v2-cad.png)

*Figure 18. V1 saddle beside the V2 cradle and hook arrangement. CAD renders from the original STEP files.*

![Dimensioned schematic section through hopper and barrel](images/mechanical/saddle-interface-dimensions.png)

*Figure 19. Nominal interface section derived from CAD notes. Labels give the model dimensions. The line drawing is schematic.*

![Bambu Studio plate with saddle, cradle, hook and pin parts](images/mechanical/bambu-v2-layout-2026-11-03.png)

*Figure 20. Original Bambu Studio plate view, as reproduced in the November 4 progress report. The report identifies the screenshot time as November 3 at 8:17:42 p.m.*

**Evidence.** [Mechanical CAD, slicer profiles and revision matrix](evidence/mechanical/README.md) · [Progress report sources](evidence/source-notes.md#november-mechanical-fit-up-and-weighing).

**Signature:** Ziteng Qian

### 2026-11-03 — Motor mounts and coupling variants

**Author:** Ziteng Qian

**Objective.** Establish concentric drive from the NEMA-17 to the auger and make fit variants easy to compare.

**Work.** I explored a vertical shaft-up mount and a horizontal faceplate. Their constraints differ from the coupling bore. The horizontal V0 plate calls for a nominal Ø26 mm aperture, and the project history mentions a requested Ø15 mm clearance opening. I could not match the Ø15 mm request to the photographed plate or recover the Motor Mount V2/V3 files. The 5 mm dimension applies to the motor shaft. The normal and tight fit labels on the files recovered for this revision belong to the **coupler**.

I considered V1 split-clamping around the existing pulley, with a nominal 15.3 mm pulley pocket and 16.3 mm auger pocket. V2 grips the bare shaft and removes the pulley interface. Its opposed halves have Ø5.25 and Ø16.35 mm pockets and use fasteners to set clamp load. V3 puts the two blind pockets in one part to simplify print and fit-up. Its normal Ø5.15/16.20 mm and snug Ø5.00/16.00 mm options bracket the nominal stem sizes. A slotted PETG option uses Ø5.10/16.10 mm. The saved normal-and-tight plate places both fit candidates on one plate. The associated sliced coupling exports progressed from three walls and 25% infill to four walls and 40%, with automatic tree support. Increased wall count was intended to help the part tolerate local loading. I still needed the physical fit, split/gap and loaded slip checks.

**Calculation 10 · Coupling fit.** For the nominal Ø5.00 mm shaft, V2 and V3 normal have 0.25 and 0.15 mm diametral allowance before clamping and print error. V3 snug has zero modeled diametral allowance. Hole shrinkage can turn this into interference. The drawings in Figures 21–22 show the differences. I would check real bores and looseness before applying drive torque.

$$
c_{\mathrm{diam}}=D_{\mathrm{bore}}-D_{\mathrm{shaft}}
=\{5.25-5.00,\ 5.15-5.00,\ 5.00-5.00\}
=\{0.25,\ 0.15,\ 0.00\}\ \mathrm{mm}
\tag{10}
$$

![Vertical mount and horizontal faceplate CAD concepts](images/mechanical/motor-mount-concepts.png)

*Figure 21. Shaft-up motor mount and horizontal V0 faceplate, rendered from the archived STEP geometry.*

![Pulley-clamp V1, bare-shaft clamp V2 and one-piece V3 geometry](images/mechanical/coupler-v1-v2-v3.png)

*Figure 22. Coupler CAD chronology. V1/V2 views show one half at a time. The V3 render shows the normal one-piece fit model.*

**Evidence.** [Recovered coupler CAD and original dimensional notes](evidence/mechanical/README.md#coupler-and-motor-mount-records).

**Signature:** Ziteng Qian

### 2026-11-04 — First mechanical fit-up

**Author:** Ziteng Qian

**Objective.** Confirm that the hopper, saddle and barrel seat correctly and that an auger coupling can be assembled.

**Work.** I seated the hopper in the tapered socket, fitted the lower cradles around the barrel, and joined the motor to the auger outside the barrel. The lower pins are visible and the upper retention was still pending in this fit-up. The separate prints also showed why I still needed a common motor/barrel support. With only the coupling locating the shaft, an offset can rub the flights against the housing. I noted visible irregularities on the flights and kept the pellet path open for inspection.

**Calculation 11 · Nominal radial auger clearance.** The V0 model pairs a 44 mm nominal bore with an approximately 40 mm flight diameter, giving about 2 mm when centered. The installed build’s minimum clearance depends on runout, print error and axis alignment. Proposed check: measure both diameters, rotate the disconnected auger through one turn, then mark the shaft and coupling to detect slip during a guarded low-speed test.

$$
c_{\mathrm{auger,nom}}\approx (44-40)/2=2\ \mathrm{mm}
\tag{11}
$$

Figures 23–28 show the fabricated pieces and mating surfaces. The fit-up supports the joint and shaft connection observations. The photos do not provide loaded rotation, pellet flow or torque data.

![Printed auger, barrel and motor plate](images/mechanical/02-printed-auger-barrel-and-motor-plate.jpg)

*Figure 23. Separate orange auger, barrel with side inlet, and motor plate. Undated original photograph.*

![Motor coupled to auger beside saddle and hopper](images/mechanical/03-motor-coupling-and-hopper-fit-up.jpg)

*Figure 24. Motor, auger and hopper/barrel fit-up documented in the November 4 report. Capture time unconfirmed.*

![Hopper seated on saddle around open barrel](images/mechanical/04-hopper-saddle-and-open-barrel.jpg)

*Figure 25. Oblique view of the seated hopper, saddle and open barrel. Undated original photograph.*

![Hopper throat from above](images/mechanical/05-hopper-throat.jpg)

*Figure 26. Hopper throat and inner transition. Undated original photograph.*

![Close-up of cradles and pins at the hopper joint](images/mechanical/06-cradles-and-pins.jpg)

*Figure 27. Lower cradle attachment and visible printed pin heads. Undated original photograph.*

![Stepper and coupled auger on the bench outside the enclosure](images/mechanical/08-coupled-drive-on-bench.jpg)

*Figure 28. Recovered IMG_0028 photo of the bare-shaft-to-auger fit-up on the bench. Capture date and coupler bore option unconfirmed.*

**Evidence.** [November 4 progress report and photo provenance](evidence/source-notes.md#november-mechanical-fit-up-and-weighing) · [Mechanical troubleshooting and revision status](evidence/mechanical/README.md).

**Signature:** Ziteng Qian

### 2026-11-10 to 2026-11-13 — DigiKey recovery

**Author:** Ziteng Qian

**Objective.** Resolve why the main parts order showed no tracking and put the remaining hardware into the assembly schedule.

**Work.** After finding #265733 still pending receipt on November 10, I asked Purchasing to check the vendor order. The purchasing officer confirmed the earlier portal status had not resulted in placement and placed the actual order that day. Receiving marked it picked up November 13. On November 11 the TA advised us to integrate as much of the PCB as possible given the delay. I continued assembly preparation and kept the development-board route open. The portal gives a shared-cart receipt rather than individual quantities installed.

**Evidence.** [DigiKey follow-up](evidence/procurement.md#digikey-265733).

**Signature:** Ziteng Qian

### 2026-11 — Bowl support and scale installation

**Author:** Ziteng Qian

**Objective.** Make the bowl load pass through the TAL220B even while the motor and hopper are mounted close by.

**Work.** I mounted the fixed end to the base and supported the bowl platform on the loaded end. The spacers give the bending beam room to deflect. The sensor was difficult to secure while leaving the platform free to move. I kept the chute clear of the bowl and the motor and hopper on a separate support. A tight cable or platform touching the frame would add an unintended load path. The design calls for motor-off readings to reduce vibration. Figure 29 shows the desired force path. Building it into a rigid feeder requires checking clearances with the bowl empty and loaded, checking that the cable follows the fixed side with slack, and observing settling after motor stop.

![Conceptual section showing independent bowl platform, loaded end, fixed end and cable slack](images/weighing/load-path.png)

*Figure 29. Annotated load path based on Demo24 CAD and the weighing discussion in final report §2.4.1. Positions are illustrative.*

**Evidence.** [Mechanical and weighing records](evidence/source-notes.md#november-mechanical-fit-up-and-weighing) · [Demo24 CAD](evidence/mechanical/README.md#demo24-direct-drive).

**Signature:** Ziteng Qian

### Week of 2026-11-30 — Demo24 direct drive

**Author:** Ziteng Qian

**Objective.** Remove alignment interfaces and improve access to the auger for adjustment and cleaning.

**Work.** I moved the motor forward in CAD and integrated a split clamp into the auger. The two-piece barrel gives access to the rotor. A replaceable printed sleeve supports the front end. The motor input is modeled around a Ø5 mm shaft, 24 mm shaft length and 31 × 31 mm mounting pattern. The adapter notes report that a 5.35 mm coupon was loose and specify 5.00 and 5.10 mm nominal alternatives. I set aside a clamp coupon for checking fit with power off. The clamp uses an M3 fastener in the model. The build archive and final demo establish a NEMA-17 and an auger. The exact mount, coupler, barrel and saddle revisions installed for the demo are unresolved.

Figures 30–31 show the complete Demo24 arrangement and how removing the upper barrel exposes the drivetrain. The shorter load path still needs loaded clamp-slip and sleeve-wear tests.

![Demo24 assembly with hopper, stepper, split barrel, chute and separate bowl base](images/mechanical/demo24-assembly-overview.png)

*Figure 30. Annotated rendering of the original Demo24 assembly STEP. Motor and bowl are reference volumes.*

![Demo24 drivetrain CAD with upper barrel removed](images/mechanical/demo24-drive-cutaway.png)

*Figure 31. Demo24 CAD shown with the top shell hidden to identify the integral clamp, auger and sleeve.*

**Evidence.** [Demo24 files, motor parameters and fit variants](evidence/mechanical/README.md#demo24-direct-drive).

**Signature:** Ziteng Qian

### 2026-11-30 — Staged board population

**Author:** Ziteng Qian

**Objective.** Populate the main-control board in stages and leave access for connector and fine-pitch soldering.

**Work.** We populated the board in stages. When we tried to reuse the stencil, already soldered parts kept it from seating. I worked with the team on manual paste application at the remaining fine-pitch pads. This made inspecting opens, bridges and paste coverage especially important around J9 and the A4988 footprint. Figure 32 records the populated R5 USB board as photographed. I kept the installation and the independent module wiring available while we investigated startup. There was no completed R5 system bring-up.

![Populated board marked FEEDER BACKUP R5 USB](images/pcb/07-populated-r5-control-board.jpg)

*Figure 32. Original photo of the populated R5 USB control board, with background identifiers removed. Capture date unconfirmed. The December 1 deck associates its board photo with the November 30 bench build.*

| Feature | R4 design files | R5 board evidence | Revision change |
| --- | --- | --- | --- |
| Board identity | KiCad and fabrication archive marked R4 USB | Physical silkscreen reads R5 USB | Separate R5 schematic/layout or release notes could not be identified. |
| Power and USB | J1-powered rails, J9 native USB data | Photo shows population, and the team reported a startup check | Copper and as-built net mapping unverified. R4 is the design reference for the proposed checks. |
| Weighing and motor | HX711, A4988, shunts and nominal electrical setpoints on R4 | R5 silkscreen names HX711/A4988/ESP32-S3 | Component population, ratings and current setting are unresolved at the individual designator level. |
| Capacitor availability | R4 C30 and C57 are 100 nF; C15 is 220 µF/35 V | December build discussion mentioned 100 nF and C30/C57/C15 and considered a through-hole option | C15’s designation on the R5 as-built BOM and any through-hole substitution remain unverified. |

**Evidence.** [R4 originals and R5 reconciliation](evidence/pcb/README.md#r4-and-r5) · [December mock and presentation sources](evidence/source-notes.md#november-december-pcb-and-demos).

**Signature:** Ziteng Qian

## December

### 2026-12-01 — Fastener print alternatives

**Author:** Ziteng Qian

**Objective.** Give the mechanical build shorter and easier-to-fit fastener options before final assembly.

**Work.** I prepared shorter printed screw models and a slimmer dowel-pin plate. The models document the intended rapid print options. I needed to check pin retention in the printed ears before relying on them under vibration, and clear the heads against the mechanism. The corresponding jobs and installed parts could not be traced.

**Evidence.** [Fastener designs and CAD status](evidence/mechanical/README.md#demo24-direct-drive).

**Signature:** Ziteng Qian

### 2026-12-01 — Mock presentation

**Author:** Ziteng Qian

**Objective.** Explain the mechanical and PCB design and distinguish completed work from bench verification.

**Work.** I prepared the PCB segment covering power entry, regulators, controller, feedback ADC and motor drive. We showed the populated-board photo and planned validation for powered startup, rotary load, scale calibration and the 20 g dose. The CAD evidence at the mock presentation supported layout review and assembly progress. The open tasks drove the bench fallback for the final demo.

**Evidence.** [Mock and dedicated PCB presentation records](evidence/source-notes.md#november-december-pcb-and-demos).

**Signature:** Ziteng Qian

### Late 2026-11 to 2026-12-02 — PCB startup investigation

**Author:** Ziteng Qian

**Objective.** Separate J1 power, MCU startup, native USB and peripheral-load faults so the board could be brought up one stage at a time.

**Work.** The team reported seeing the nominal 12 V, 5 V and 3.3 V rails and no ESP32-S3 startup during a USB connection check. I treated the power state at the time of that USB attempt as unresolved, since the design needs J1 in addition to a data cable. I considered solder opens or bridges at USB-C, and an assembly fault near A4988 that could load a rail. The capacitor-shortage discussion did not establish an electrical root cause or R5 substitution. We moved the live demo to a dev board and carrier so we could continue testing the dispenser while the board issue remained open.

| Check | Expected behavior | Recorded observation | Possible explanation | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| J1 and protected rail | Protected input should follow J1 with diode drop under load | Team reported a nominal 12 V rail | J1 power state during the USB attempt unknown | Final report §2.6.2 | Reported |
| TP3, TP4 and U1 power pins | Steady 5 V and 3.3 V, including at U1 | Nominal rails reported, with no synchronized readings at U1 | Open supply joint, transient dip or a peripheral load | Final report §2.6.2 and R4 schematic | Reported; U1 unverified |
| EN, BOOT and reset | EN rises, reset toggles, BOOT can select ROM download | ESP32-S3 showed no startup | Strap or EN fault, or incomplete rail at U1 | R4 bring-up sequence | Not Verified |
| J9 data and enumeration | Known data cable and powered MCU enumerate native USB | USB connection check did not show startup | Cable, USB-C/ESD data-path joint, D± short or module issue | Final report and mock PCB discussion | Reported; cause open |
| A4988 and other loads | With motor disconnected and RUN disabled, controller can start | Possible assembly problem near motor driver | Short or poorly seated QFN joint | Final report §2.6.2 | Hypothesis; Proposed isolation |

**Next test.** With motor and peripherals off, check polarity, continuity and shorts. Power J1 from a current-limited lab supply and track input current, TP2/3/4 and U1 supply on the same attempt. Confirm EN and BOOT and attempt USB enumeration with a known cable. Check the connector/data path and add loads individually only after repeatable startup. Figure 33 documents the proposed order. Figure 34 maps the R4 bench wiring and probe locations.

![Proposed PCB troubleshooting flow covering rails, EN and BOOT, USB and peripheral isolation](images/pcb/proposed-bring-up.png)

*Figure 33. Proposed troubleshooting flow derived from the R4 bring-up notes and the observed R5 startup difficulty.*

![R4 startup wiring with supply, USB, test points and EN/BOOT controls](images/testing/r4-startup-bench-wiring.png)

*Figure 34. Proposed R4 bring-up wiring and probe locations, based on KiCad sheets 2, 3 and 7 and the archived bring-up plan. R5 test-point mapping has not been confirmed.*

**Evidence.** [Detailed R4 bring-up instructions](evidence/pcb/README.md#bring-up) · [Final report technical excerpt](evidence/final-report-technical-excerpt.pdf).

**Signature:** Ziteng Qian

### Late 2026-11 to 2026-12-02 — Instrument-based weighing

**Author:** Ziteng Qian

**Objective.** Keep closed-loop weight feedback available while the custom ADC/ESP32 board was being debugged.

**Work.** I set up the TAL220B with an external 5 V excitation and read its differential output with a Keysight 34461A. I used SCPI acquisition on the PC and relayed readings to the USB-powered ESP32-S3 development board. A separate 12 V bench rail fed the A4988 StepStick motor stage. Figure 35 gives the demo signal and power paths. Figure 36 maps the electrical measurement and motor connections. The exact instrument aperture, range, host polling interval, relay framing, StepStick logic-supply connection and end-to-end timing would have to be recovered from an as-run setup or captured in a repeat test.

**Calculation 12 · Load-cell sensitivity.** At nominal rated output of 1.0 mV/V, external 5 V excitation and 5 kg full scale, the nominal slope is 1.0 µV/g. A 20 g load increase changes the differential signal by about 20 µV. I subtract tare before converting a reading to grams. Rated sensitivity tolerance is ±10% before gain calibration. The meter aperture, cable motion, mechanical contacts, vibration, temperature and drift can all affect readings at this scale. We performed known-mass calibration during development. The presentation illustrates nominal sensitivity and the as-run reference masses, voltages and coefficient are missing from the project record.

$$
k_{\mathrm{nom}}=\frac{S_nV_{\mathrm{exc}}}{m_{\mathrm{FS}}}
=\frac{(1.0\ \mathrm{mV/V})(5.0\ \mathrm{V})}{5000\ \mathrm{g}}
=1.0\ \mu\mathrm{V/g},\quad \Delta V(20\ \mathrm{g})\approx20\ \mu\mathrm{V}
\tag{12}
$$

![DMM architecture from 5 V bridge through PC relay and development board to the stepper and bowl](images/weighing/dmm-demo-architecture.png)

*Figure 35. Final demo weighing path redrawn from the report and final deck. Separate 5 V bridge, USB controller and 12 V motor supplies are shown.*

![Final DMM wiring showing separate bridge excitation, A plus to HI and A minus to LO, PC relay and StepStick](images/testing/final-dmm-wiring.png)

*Figure 36. Final demo configuration reconstructed from final report Figure 9 and the final presentation. The DMM bridge terminals are labeled. Dashed links flag relay and driver logic details that remain unverified.*

| Feature | Planned on-board chain | Demo chain |
| --- | --- | --- |
| Weighing converter | HX711, on-board excitation and digital conversion | TAL220B with external 5 V and a 34461A DMM reading A+/A− |
| Controller and data | On-board ESP32-S3, DOUT/PD_SCK | PC SCPI query and relay to USB-powered ESP32-S3 dev board |
| Power and drive | J1-fed rails, onboard A4988 | 12 V bench-fed StepStick, separate sensor and controller power |
| Advantage | Compact, intended autonomous operation | Isolated instrument readout and motor path while debugging the board |
| Limitation | Requires board bring-up, noise and load checks | PC and instrument required; measurement aperture, relay and firmware latency need characterization |
| Verification | R4 CAD evidence and partial R5 hardware observations | Live feedback/dispensing observed, with summary results and incomplete raw traces |

**Evidence.** [Final instrument and relay records](evidence/firmware/README.md#final-demo-acquisition) · [Final report §2.4 and Figure 9](evidence/source-notes.md#november-mechanical-fit-up-and-weighing).

**Signature:** Ziteng Qian

### By 2026-12-02 — Stable mass and feedback integration

**Author:** Ziteng Qian

**Objective.** Reject disturbed readings before updating the remaining dose or classifying food removal.

**Work.** I worked on the stable-mass rule and feedback around motor-off readings. After settling, take five consecutive samples at the specified 10 Hz cadence. If the range is at most 0.8 g, use the median as the stable estimate. Otherwise wait for a new valid window. The median is less sensitive to small order-dependent changes than any one sample. The range check rejects windows that still contain motion. Reacquire after each burst, enforce low-gain and cumulative run-time limits, and only compare food removal after a new stable reading. Here 10 Hz is the design cadence. DMM, PC and controller timestamps have not established it in the final setup.

**Calculation 13 · Window test and span.** There are four intervals between five samples. In the constructed M2 vectors, G04 has a 0.80 g range and returns a 40.10 g expected median. G08 has a 0.81 g range and rejects. The controller readback for these examples is unverified. Figure 37 shows the rule, and Figure 39 plots the constructed checks used at closeout.

$$
\Delta m=\max(m_1,\dots,m_5)-\min(m_1,\dots,m_5),\quad
m_{\mathrm{stable}}=\operatorname{median}(m_1,\dots,m_5)\ \text{if }\Delta m\le 0.8\ \mathrm{g},\quad
\Delta t=(5-1)/10=0.4\ \mathrm{s}
\tag{13}
$$

![Stable-mass decision flowchart for five consecutive motor-off samples](images/weighing/stable-mass-rule.png)

*Figure 37. Design rule for accepting and rejecting settled weighing windows. Source: Design Document §2.7 and final report Appendix D.*

**Evidence.** [Original bench firmware and final-demo algorithm traceability](evidence/firmware/README.md) · [M2 constructed inputs](evidence/constructed/README.md).

**Signature:** Ziteng Qian

### 2026-12-02 — Final demo

**Author:** Ziteng Qian

**Objective.** Show the dispensing path and system response with the working development-board chain.

**Work.** We started a meal locally. The dev board used the relayed bowl mass to dispense toward the target. In the documented live scenario, the proximity cue enabled camera processing, the controller received a live cat detection over UART, and a Telegram report followed a decrease in food mass. I supported the motor/food path and instrument feedback. Our final configuration used the ADALM-Pluto proximity path and XIAO ESP32-S3 Sense for vision.

**Result.** We observed the end-to-end scenario. On the final slides the team reported 10/10 portions in 18–22 g, a jam stop within 2 s, and 18/20 correct food-removal decisions. Raw trial rows, reference scale settings, motor/current traces and individual labels weren’t available to tie those totals to a complete requirements test.

**Evidence.** [Final demo record, final report §3.2](evidence/source-notes.md#november-december-pcb-and-demos) · [methods and open tests](evidence/verification.md).

**Signature:** Ziteng Qian

### 2026-12-07 — Final presentation

**Author:** Ziteng Qian

**Objective.** Explain the tested build, the measurement limitations and the work needed to reintegrate the custom PCB.

**Work.** I presented the feeder mechanics, weighing chain, and mainboard. The demo architecture let us show motor action and mass feedback. I explained why a stiff, isolated bowl platform and a measured gain are necessary at the microvolt signal level, and why the custom PCB needs isolated startup and recovery checks before another integrated run.

**Evidence.** [Final slide deck and attribution](evidence/source-notes.md#november-december-pcb-and-demos).

**Signature:** Ziteng Qian

### 2026-12-09 — Verification closeout

**Author:** Ziteng Qian

**Objective.** Tie the observed work and reported outcomes back to the original acceptance criteria and plan how to close the remaining tests.

**Work.** I reviewed M1–M5 and P1–P5 against the Design Document and final report Appendix D. The matrix in this entry records the hardware observations, reported results and remaining work. The spreadsheet exercises remain labeled Constructed. M1’s constructed two-point line uses 0.012500 mV and 0.112650 mV at 0 and 100 g, a slope of 1.00150 µV/g, and 50 example readings. It gives 0.186 g max absolute error and 0.073 g RMS. The other constructed exercises cover stability decisions, example final masses and transactions, jam-case timing and removal thresholds. Figures 38–39 make the calibration and stability cases visible.

![Constructed M1 calibration points and calculated residuals](images/testing/constructed-calibration-m1.png)

*Figure 38. Constructed M1 example line and residuals from the final report CSV. The points are synthetic.*

![Constructed M2 stable-window ranges and inclusive threshold](images/testing/constructed-stability-m2.png)

*Figure 39. Constructed M2 expected decisions. G04 at 0.80 g accepts. G08 at 0.81 g rejects.*

#### Final verification matrix

Acceptance criteria below follow [Design Document Tables 5 and 7](evidence/design-document-2026-10-02.pdf). Results are reconciled with the [final report, Appendix D, Tables 12–13](evidence/final-report-technical-excerpt.pdf) and final presentation slide 9. The [verification procedures](evidence/verification.md) give the equipment and repeat-test steps.

| Requirement | Original Acceptance Criterion | Available Result | Evidence Classification | Verification Status | Remaining Work |
| --- | --- | --- | --- | --- | --- |
| M1 · Scale accuracy | After two-point calibration, max absolute error ≤0.5 g across 0–100 g. With motor disabled, take 10 stable readings at each certified 0, 25, 50, 75 and 100 g reference. Report max absolute and RMS errors. | Known-mass calibration was performed in development. The deck marked M1 pass. The separate constructed dataset gives 0.186 g max and 0.073 g RMS. | Reported calibration and slide result. Calculated from constructed data. | Hardware accuracy unverified. | Recover as-run calibration and error data or repeat with certified masses. |
| M2 · Stable mass | Accept five consecutive samples only if max − min ≤0.8 g and return their median. All 10 synthetic windows, including boundary cases, must match reference decisions and accepted medians. | Deck marked complete. Recalculation gives five accepts and five rejects. G04 accepts at 0.80 g with median 40.10 g. G08 rejects at 0.81 g. | Reported completion. Calculated from constructed input vectors. | Reference decisions checked. Firmware output and live cadence unverified. | Run the exact vectors on the controller and capture decisions, medians and a separate timing trace. |
| M3 · Dispensing | At a 20.0 g target, at least 9 of 10 randomized trials with 0, 5 or 10 g residual must finish at 18.0–22.0 g, with at most one transaction per meal. Use representative pellets/fill, an independent calibrated scale and ENABLE capture. | Team reported 10/10 in the mass band. Separate constructed examples model both mass and transaction count. | Team-reported outcome. Separate constructed examples. | Reported mass count meets target. Full procedure and transactions unverified. | Recover individual masses, residuals, independent scale record, pellet/fill details and ENABLE/transaction logs. |
| M4 · Jam or empty hopper | In all 10 blocked or empty-hopper tests, two consecutive bursts totaling <0.5 g trigger driver disable within 2 s of the second burst and log a fault. Cumulative motor-on time ≤15 s per meal. Monitor ENABLE and phase current. | Team reported a jam stop within 2 s. The separate constructed cases give example delays of 0.38–0.72 s. | Team-reported stop. Constructed timing data. | Partial evidence of jam response. All-trial timing, logging and motor-on cap unverified. | Acquire synchronized mass, ENABLE, phase-current and fault logs in both test conditions. |
| M5 · Removal | Distinguish ≥5 g removal from no removal in at least 18 of 20 controlled trials, with 10 controls and 10 removals of certified ≥5 g pellet packets. Compare settled readings and classifications against the reference conditions. | Team reported 18/20 correct. The constructed confusion matrix also yields 18/20 on its own inputs. | Team-reported aggregate. Separate constructed examples. | Reported count meets target. Individual hardware trials unverified. | Recover reference packet masses, trial split, settled readings and predicted labels. |
| P1 · Logic rail | At 11.4, 12.0 and 12.6 V input, keep 3.3 V within 3.135–3.465 V for 60 s per setting, including transients, under concurrent BLE, Wi-Fi, HX711 and worst-case motor load. Use a calibrated DMM and oscilloscope. | Deck marked pass. Team reported nominal rails during bring-up. | Team-reported result. | Regulation under the specified concurrent loads unverified. | Record DMM and scope data at each input and load. |
| P2 · Input protection | Provide reverse-polarity protection, a replaceable or resettable fuse and ≥100 µF local A4988 bulk capacitance. With motor disconnected and a 0.10 A limit, apply reverse input for 5 s. Current stays below the limit with normal recovery and no damage or abnormal heating. | Deck marked pass. R4 KiCad and BOM show the design provisions. | Design documentation. Team-reported result. | R4 provisions checked. Installed protection and physical reverse-input test unverified. | Inspect the assembled board and log reverse current and recovery. |
| P3 · Motor current and temperature | Initial phase-current limit ≤1.2 A. Complete a loaded worst-case 15 s run with no thermal shutdown and terminate at 15 s. Measure phase current and ENABLE, and monitor driver temperature with a thermal camera. | R4 calculation gives a nominal 0.80 A trip point. Deck marked complete. Demo StepStick current and shunt values were unrecorded. | Calculated design result. Team-reported completion. | Loaded phase current and thermal performance unverified. | Record actual shunt, VREF, phase current, ENABLE and temperature. |
| P4 · Fault disable and vision loss | Disable ENABLE within 100 ms after jam, timeout or reset. Inject each condition 10 times. Flag vision unavailable within 2 s of valid Pi packet loss while preserving scheduled local pre-weigh. Capture fault/reset, Pi UART and ENABLE with a logic analyzer. | Deck marked complete. M4’s reported 2 s jam stop has a different trigger and criterion. | Team-reported completion. | 100 ms response, vision-loss indication and scheduled local behavior unverified. | Capture fault/reset, UART, ENABLE, vision flag and independent pre-weigh. |
| P5 · Vision UART and ground | Nominal 0–3.3 V UART, with measured excursions within −0.1 to 3.4 V. The Pi and board share only the intended signal reference, with no motor-rail connection. Scope both signals with supplies on and check continuity with power off. | Live UART was observed with a separately powered XIAO Sense. Deck marked P5 pass. | Observed demo behavior. Team-reported result. | UART functional with demo node. Original Pi configuration and level limits unverified. | Verify continuity and scope both signals in the specified configuration. |

**Next tests.** Record an actual zero/span calibration and compare with certified masses, store timestamps and motor ENABLE together, and retain final bowl masses from an independent scale. Run blocked-outlet and empty-hopper cases under guarded conditions. Complete controller startup and USB enumeration before attaching loads and checking interference, thermal behavior and the enable fault path.

**Evidence.** [M/P requirements and reproducible bench procedures](evidence/verification.md) · [Constructed datasets](evidence/constructed/README.md) · [Final report excerpt](evidence/final-report-technical-excerpt.pdf).

**Signature:** Ziteng Qian

## Datasheet parameters used in the design

The source column identifies manufacturer limits or reference circuits. The application column identifies the project’s choices and the settings that remain unknown.

| Component | Part Number | Relevant Datasheet Parameter | Engineering Application | Source and Page/Section |
| --- | --- | --- | --- | --- |
| Load cell | TAL220B, 5 kg | Full-bridge output 1.0 ±0.1 mV/V at rated load, 3–10 V DC excitation. E+/E− are excitation. A+/A− are differential sense. | With 5 V excitation, nominal full-scale output is 5 mV and nominal slope is 1 µV/g (Eq. 12). Apply tare and known-mass span calibration. Confirm terminals on the actual sensor. | [HTC TAL220B, p. 1, Specifications and Electrical Connection](https://xonstorage.blob.core.windows.net/pdf/sparkfun_sen14729_apr22_xonlink.pdf#page=1) |
| Load-cell ADC | HX711 | 24-bit differential ADC. Channel A gain 128 or 64. RATE selects nominal 10 or 80 SPS with internal oscillator. VBG is 1.25 V typical. Regulator relation is VBG × (1 + upper/lower resistor). DOUT low signals data ready, and PD_SCK clocks data and selects the next gain. | R4 uses gain 128, RATE low, and R31 above VFB / R30 below VFB (Eq. 7). The October breakout uses GPIO13 DOUT and GPIO12 PD_SCK. The DMM demo cadence is a separate measurement. | [Avia HX711, pp. 1–5, Fig. 1, Tables 2–3 and Serial Interface](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf) |
| Stepper driver | A4988SETTR-T (R4); A4988 carrier on bench | VBB operating range 8–35 V and VDD 3.0–5.5 V. STEP advances the translator, DIR sets direction and ENABLE low permits drive. Maximum trip current is VREF/(8 × RS). | 12 V is the project motor rail. R4’s 0.10 Ω shunts and 0.64 V setpoint give 0.80 A (Eq. 4). Verify the actual carrier shunt and VREF separately. | [Allegro A4988, p. 4 Electrical Characteristics, pp. 8–10 Functional Description](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf) |
| Controller module | ESP32-S3-WROOM-1-N8R8 (R4) | Recommended supply 3.0–3.6 V. EN low resets/disables the module. GPIO0 is a boot strap. Native USB uses GPIO19 D− and GPIO20 D+. | R4 powers U1 at 3.3 V from J1 and uses J9 for native USB data. The breadboard dev board uses its own documented motor and scale GPIO assignments. | [Espressif module datasheet, §2, §3, §6.2 Table 6-2](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [USB Serial/JTAG pin map](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/usb-serial-jtag-console.html) |
| 5 V buck | AP63205WU-7 | 3.8–32 V IC input range and fixed 5 V output. Reference circuit uses 4.7 µH, 10 µF input, 2 × 22 µF output and 100 nF bootstrap. Inductor peak current, saturation and capacitor effective value affect operation. | R4 U5 uses 4.7 µH and 3 × 22 µF nominal output capacitance (Eq. 3). Load-step performance is a bench requirement. | [Diodes DS41326, pp. 1, 13–14, Table 3 and §§10–13](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf) |
| 3.3 V buck | AP63203WU-7 | 3.8–32 V IC input range and fixed 3.3 V output. Reference circuit uses 3.9 µH, 10 µF input, 2 × 22 µF output and 100 nF bootstrap. Output capacitors affect ripple and transient response. | R4 U6 specifies 6.8 µH and 3 × 22 µF nominal at the output. These are R4 BOM values. Bring-up still needs ripple and transient tests. | [Diodes DS41326, pp. 1, 13–14, Table 2 and §§10–13](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf) |
| Real-time clock | DS3231MZ+ | I²C up to 400 kHz, battery-backed timekeeping and programmable alarms. | R4 connects SDA/SCL/INT to GPIO9/10/11 and backup supply via J8. The clock supports scheduled meals. Final demo starts were local. | [Analog Devices DS3231M, pp. 1, 4 and Detailed Description](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231M.pdf) |
| Bipolar stepper | 17HS4401 (MotionKing old P/N; 17H2A4417) | Catalog lists 1.7 A/phase, 1.8° full step, 40 mm body, Ø5 mm shaft, 31 × 31 mm hole pitch and M3 mounting threads. | Demo24 CAD uses Ø5 mm, 24 mm nominal shaft extension and 31 × 31 mm mount geometry. The catalog gives a reference for the proposed model. Inspect the installed nameplate and measure its fit before setting current. | [MotionKing catalog MK1301 Rev. 05, p. 9, dimension drawing and 17HS4401 row](https://motionking.com/download/HB_Stepper_Motor_E.pdf#page=9) |
| Bench DMM | Keysight 34461A Truevolt | 6½-digit instrument. DC voltage ranges from 100 mV to 1,000 V. Readout resolution and noise depend on range and integration time in power-line cycles (NPLC). On the 100 mV range at 1 NPLC, the guide lists 0.3 µV resolution and a 16.7 ms aperture at 60 Hz. Resolution is a display/measurement increment. Accuracy and noise have separate specifications. | Measure A+ to HI and A− to LO. Microvolt-level bridge changes make aperture, autozero, noise and settling important. Actual range, NPLC, SCPI command sequence and timing were not recorded. | [Keysight Truevolt fact sheet, p. 2](https://www.keysight.com/content/dam/keysight/en/doc/ungate/product-fact-sheets/5991-2110.pdf#page=2) · [Truevolt operating guide, p. 451, Range, Resolution and Integration Time](https://www.batronix.com/files/Keysight/DMM/34460-34470/34460-70-Manual.pdf#page=451) |

## References

- [Official ECE 445 notebook guidance and project source index](evidence/source-notes.md)
- [Team design documents, component documentation and bibliography](evidence/references/references.md)
- [Mechanical CAD and revision matrix](evidence/mechanical/README.md) · [R4 KiCad package and R5 review](evidence/pcb/README.md) · [Firmware and acquisition evidence](evidence/firmware/README.md)
- [Procurement record](evidence/procurement.md) · [Test procedures and verification matrix](evidence/verification.md)
- [Revision summary](evidence/revision-summary.md) · [Submission quality check](evidence/submission-qc.md) · [Fall 2026 submission instructions](evidence/submission-instructions.md)

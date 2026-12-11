# Mechanical designs and print records

The [CAD archive](mechanical-cad.zip) contains retained STEP and STL geometry from the concept, fit-up and Demo24 revisions. STEP files are for CAD inspection. STL names indicate build orientation where provided.

## Early geometry and curved saddle

- `horizontal-v0` is the preliminary horizontal concept, from `ECE445_horizontal_feeder_concept_V0.zip`. It includes the open tube, auger-flight test shape, hopper transition and motor faceplate. The V0 faceplate has a nominal Ø26 mm aperture. A later notebook instruction referred to a requested Ø15 mm opening. The photograph cannot establish which geometry was printed or its actual diameter.
- `vertical-mount-v1` contains the separate shaft-up mount concept (`ECE445_NEMA17_Vertical_Shaft_Up_Mount_V1`). It documents an alternative mounting orientation. The regular/tight Motor Mount V2/V3 discussion remains in the project history without a matched CAD file or installed-part record.
- `saddle-v1` contains the [November 3 single-piece saddle source notes](saddle-v1-source-notes.txt), corresponding model and two fit coupons. Its saddle aligns the outlet without a positive lock.
- `saddle-v2` contains the [no-screw V2 assembly and print notes](saddle-v2-source-notes.txt), model, two lower cradles, rim hooks, snap pins and coupons. The assembly reference STEP shows the intended joint. The November 4 fit-up documents the lower retention and the separate motor-to-auger coupling.

## Bambu Studio settings

The [per-file slicer profile extract](slicer-profile-extract.csv) records values from `Metadata/project_settings.config` inside the saved 3MF exports. Each used the Bambu Lab X1 Carbon, 0.4 mm nozzle, PLA profile and 0.20 mm layer height. The corresponding printer job record is unavailable.

| Original file | Walls | Infill | Support |
| --- | ---: | ---: | --- |
| `漏斗管道连接件.gcode.3mf`, `漏斗管道连接件.gcode(1).3mf`, `漏斗管道连接件.gcode(2).3mf` | 4 | 40% | Off |
| `耦合器.gcode.3mf`, `耦合器.gcode(1).3mf` | 3 | 25% | Automatic tree |
| `耦合器.gcode(2).3mf` | 4 | 40% | Automatic tree |

The print-preparation date is supported by Figure 3 of the November 4 individual progress report. A slicer profile cannot establish the physical print material, machine, dimensional error or part strength.

## Demo24 direct drive

The `demo24` directory in the geometry ZIP is selected from `Pet_Feeder_Demo24_Direct (1).zip`. It includes the split barrel, mount, front sleeve, guard, auger, hopper, chute, assembly STEP and two nominal clamp-bore alternatives. The [original build notes](demo24-source-notes.md) and [motor parameters](demo24-motor-dimensions.json) give the 5 mm shaft, 24 mm shaft length and 31 × 31 mm mount pitch. The build notes record a loose Ø5.35 mm coupon and call for a full fit check at Ø5.00 or Ø5.10 mm before a loaded test. They leave clamp torque, wear and installed configuration open.

The late-stage files `Pet_Feeder_Dowel_Pins_10_each_Slimmer_Bambu.3mf` and `Pet_Feeder_Plastic_Screws_10pcs_HALF_LENGTH.3mf` document preparation of fastener variations. They do not establish which parts were installed.

## Coupler and motor mount records

[Coupler V1, V2 and V3 CAD and original notes](coupler-cad-and-notes.zip) contains the STEP and STL files from the newly recovered source archives, plus the normal/tight and combined-plate STLs. Captions on the notebook’s coupling figure identify the versions. The V1–V3 nominal bores below come from their matching README files. The V3 regular/tight variants apply to the coupler. Separate Motor Mount V2/V3 geometry and dimensions remain unverified.

## Mechanical revision matrix

| Component | Revision | Initial problem | Design modification | Engineering rationale | Evidence | Status |
| --- | --- | --- | --- | --- | --- | --- |
| Hopper, barrel and auger | Horizontal V0 | Establish clearances and feed direction | Horizontal tube with top inlet, helical auger and outlet below | Uses gravity at inlet and outlet, isolates the feed chamber | [V0 CAD geometry](mechanical-cad.zip), `horizontal-v0/` | CAD reference |
| Motor support | Vertical V1 and horizontal V0 | Determine shaft orientation, support and clearance | Shaft-up frame and separate horizontal NEMA faceplate concept | Compare assembly envelopes and shared mounting datum | [CAD](mechanical-cad.zip), `vertical-mount-v1/` and `horizontal-v0/` | Design variants. Installed revision and the requested 15 mm plate opening unverified. |
| Hopper adapter | V1 | Ø36 mm outlet exceeds Ø32 mm inlet and contact surface is curved | Concave saddle, taper seat and 29.4 mm passage | Supports the hopper outside the barrel and centers the opening | [V1 model and notes](saddle-v1-source-notes.txt) | CAD based, temporary fit retention |
| Hopper adapter | V2 | Removable retention without drilling or metal fasteners | Lower cradles, rim hooks and four lower plus two upper pins | Separates barrel clamping from hopper retention | [V2 notes](saddle-v2-source-notes.txt), November 4 fit-up photos | Lower cradles and pins observed. Loaded and upper retention tests incomplete. |
| Drive coupling | V1 split pulley clamp | Retain existing motor pulley for a fit test | 15.3 mm pulley pocket and 16.3 mm auger pocket in split clamp | Avoids removing the pulley or drilling the auger | [Coupler CAD and notes](coupler-cad-and-notes.zip), pulley clamp folder | Fit-test design |
| Drive coupling | V2 split bare-shaft clamp | Extra pulley mating interface and alignment | 5.25 mm motor and 16.35 mm auger pockets, split clamp with M3 fasteners | Clamp force set independently of a printed press fit | [Coupler CAD and notes](coupler-cad-and-notes.zip), V2 folder | Design, with a bare-shaft connection observed in fit-up. Exact fitted variant unconfirmed. |
| Drive coupling | V3 one-piece | Reduce screws and pieces | Normal 5.15/16.20 mm, snug 5.00/16.00 mm and slotted 5.10/16.10 mm bore pairs | Compare tolerance and retention with simple fit prints | [Coupler CAD and notes](coupler-cad-and-notes.zip), V3 and one-plate folders | CAD and output variants, loaded torque/slip unverified |
| Integrated drive | Demo24 | Joint count, access and sleeve replacement | Integral split clamp, replaceable sleeve, split barrel, closer motor mount | Fewer interfaces and access to rotor | [Demo24 geometry](mechanical-cad.zip), `demo24/` | CAD, loose 5.35 mm coupon reported. Actual 5.00/5.10 mm fit and final installation unverified. |
| Printed fasteners | December alternatives | Fit and envelope | [Slim dowel pins](slim-dowel-pins.3mf) and [half-length screws](half-length-screws.3mf) | Aid insertion and reduce protrusion | Saved print geometry | Print and installation not confirmed. |

### Mechanical fault checks

| Issue | What indicated it | Next check |
| --- | --- | --- |
| Hopper rocks or lifts | Early dry fit showed lower cradles while upper hooks were pending | Fit the curvature/taper coupons and complete the upper retention. Check for movement with power disconnected. |
| Shaft fits loosely or binds | Demo24 README reports the 5.35 mm coupon loose; bore variants saved | Measure real shaft and bores. Confirm full insertion, rotate unloaded by hand, then track witness marks in a guarded loaded run. |
| Flights rub or pellet path bridges | Wear, flight surface irregularities and throat clearance were inspection points | Check concentricity and runout through one full revolution. Observe late pellet fall and bridging at representative fill levels. |
| Bowl appears to change mass when the motor runs | Motor and frame can couple vibration or support the platform by contact | Check chute/cable clearance and compare background noise with motor off, running, and settled after stop. |

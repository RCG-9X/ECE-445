# Sources and review notes

This index gives the document or correspondence needed to trace each entry. The index includes selected report pages and technical artifacts. Dates refer to the records described.

## Course notebook requirements

- The [live ECE 445 Lab Notebook guidelines](https://courses.grainger.illinois.edu/ece445/guidelines/lab-notebook.asp) and my saved webpage both give the Markdown-in-Git option and require dated entries with objectives and the work done. The saved `LabNotebookSlides.pdf`, slides 3–6, covers chronology, design changes, test results, individual authorship and the signature at the end of each entry.
- The December 7 course email *ECE 445 Final Week Reminders and Submissions* specified December 10 at 11:59 p.m. Central for pushing the current digital notebook and giving the TA repository access. See the [Fall 2026 submission instructions](submission-instructions.md).

## September RFA proposal and purchasing

- A saved copy of the [PACE Team 18 project page](https://courses.grainger.illinois.edu/ece445/project.asp?id=12444), captured September 8 local time, includes the original September 1 project description and the September 2–3 web-board discussion. The early description proposed presence-triggered dispensing with load-cell feedback. The September 3 team response narrowed scope to one pet and changed the flow to scheduled top-up by weight. The professor then indicated that BLE still had value for proximity.
- `ece445_pet_feeder_project_handoff.md`, sections 1–5, dates the formal proposal September 19 and summarizes the settled single-bowl design, without RFID and with BLE for coarse proximity. This is a retrospective handoff. The original proposal attachment and its submission timestamp were unavailable. In the paper trail, the proposal grading notification is a separate October 1 event.
- *ECE 445 Pet Feeder – Purchasing and Debug Board List*, September 22, and the TA reply, sent at 7:23 p.m. Central that evening and timestamped September 23 UTC. The thread records development boards, lab-supplied wiring, the $150 budget and deferral of mechanical parts and the final PCB BOM. See the [procurement notes](procurement.md).

## October design bench and assembly

- [Revised Design Document](design-document-2026-10-02.pdf), cover dated October 2, §§2.2, 2.3, 2.7, 2.9 and 2.11, Tables 5 and 7. The retained original and revised PDFs have the same cover date. The eight numbered reuploads of the revised PDF match the unnumbered revised file byte-for-byte, so the package includes one revised copy. Its targets and tests describe intent.
- *Full Parts Availability and Budget Check*, October 5 and reply early October 6 UTC. The lab suggested cabinet inspection, loaned bench supplies and checking the N16 module. It cautioned that the online inventory could be stale.
- [Team repository commit 0008b76](https://github.com/RCG-9X/ECE-445/commit/0008b76e2efeff137b11864825e9df7e28b786d8), October 8 Central, contains the early hierarchical KiCad sheets. The original commit is team evidence. It predates the assembled board shown in the notebook.
- `ECE445_Breadboard_Demo_Package.zip` contains the bench README and the [Arduino sketch](breadboard/SmartPetFeeder_Demo.ino), identified as October 8 by final report reference [26]. The README lists October 12–14 as the course demo window and gives a proposed run sheet. The Canvas notice records a grading timestamp of October 15, without a trial log or team slot timestamp. Sketch comments about a future SPI converter describe the earlier plan. The R4 mainboard archived separately shows a fitted HX711 design and assigns J6 to the optional lid loop.
- `pcb_100mm(3).zip` includes the R4 KiCad schematic, layout, fabrication outputs and bring-up procedure. The [seven-sheet schematic PDF](pcb/r4-mainboard-schematic.pdf) was exported from the archive. The [October 13 assembly update](pcb/r4-assembly-update-2026-10-13.md) and [updated BOM](pcb/r4-assembly-bom.csv) come from `pcb_100mm_Assembly_Updated.zip`. `Feeder_Components_Updated.xlsx` is the parts, lab inventory and purchasing worksheet used alongside those records. See [procurement](procurement.md) for order evidence.

## November mechanical fit-up and weighing

- `ECE445_Individual_Progress_Report_Revised.pdf`, dated November 4, §§2–4 and Figures 1–5. It documents November 3 Bambu Studio preparation, model geometry and the early fit-up state, including cradles and a separate coupling. Sections 4.2–4.3 are planned tests. Final report §2.4.1 and Figure 5 record the same prototype stage.
- See [mechanical CAD and slicer records](mechanical/README.md) for the original filenames, model variants and configuration fields. Figure 24 of the notebook corresponds to the November 4 report fit-up. The second November 4 progress-report copy gives the Bambu screenshot time as November 3 at 8:17:42 p.m. and identifies `IMG_0028(1).jpg` as another photo supporting the fit-up. The V1 pulley-clamp, V2 bare-shaft clamp and V3 one-piece archives were recovered for this revision. Their normal/tight bore options belong to the coupler.
- Team final report §§2.4.1–2.4.3, conclusion and Figure 9, and final presentation slides 4, 6–9 and 23 support the installed bowl load cell, nominal conversion, DMM/SCPI path and the use of a known-mass calibration during development. The report separately identifies the constructed M1 dataset and the lack of a hardware accuracy record. See the [final report technical excerpt](final-report-technical-excerpt.pdf) and the [component references](../README.md#references).

## November December PCB and demos

- `Team18_ECE445_Mock_Presentation.pdf` and `ECE445_Team18_PCB_Design.pdf` supply the December 1 mock and PCB presentation content. The mock deck connects a populated-board photo with the November 30 bench build. The separately uploaded R5 photo has no confirmed capture time.
- `ECE445_Team18_Final_Presentation_QZT_Integrated_Final_v19(1).pptx`, especially slides 4, 6–9 and 22–23, gives the demonstrated power and signal paths, reported M/P outcomes, PCB assembly difficulties and weighing lessons. `ECE445_Team18_Final_Report.pdf` §3.2 dates the live demo December 2. §4.4 dates the final presentation December 7.
- The [technical excerpt](final-report-technical-excerpt.pdf) reproduces the final report's printed pages 9, 10, 12, 15, 17, 27 and 28. It covers weighing, assembly and bring-up, the reported outcomes and evidence limitations. `ECE445_Team18_Final_Report_Source.zip` contains the figure sources and the underlying constructed datasets. [Constructed verification files](constructed/README.md) are the corresponding CSVs from that archive.
- Figure 32 of the notebook shows the R5 USB silkscreen. The archived KiCad project and October 13 update are R4. The sheets establish the design lineage and the purpose of the interfaces. An R5 as-built schematic/BOM and an assembly rework record are unavailable.

## Review gaps

| Area | Missing or unverified evidence |
| --- | --- |
| September | Original September 19 proposal upload. The saved September 8 PACE copy confirms the September 1–3 posts, with no separate September 8 session established. |
| October bench | Actual demo slot, forward/reverse serial log, repeat count, and any HX711 calibration factor and measured results. |
| Procurement | Final Mouser invoice, DigiKey line-item fulfillment proof, standalone 12 V adapter purchase, replacement for L1, and any later BC021 purchase or pickup. |
| Mechanics | Grainger print/job records, exact print dates and as-printed dimensions, Motor Mount V2/V3 CAD, powered validation of Demo24 fit options, and the exact mount, saddle and coupling installed for the December 2 demo. |
| Weighing and dispensing | Original known-mass calibration trace, as-run meter range, aperture/NPLC, autozero and SCPI commands, timestamps at the DMM/PC/controller, M2 firmware outputs and individual M3–M5 hardware runs. Slide totals and constructed data cannot supply those records. |
| PCB | R5 design and rework files, actual voltages and loads during rail checks, J1 state during no-start, fuse/reverse-input tests, StepStick current and thermal records, final SCPI/PC relay and motor/weighing firmware, and whether a 100 nF through-hole substitute was ordered or installed. |

## Evidence terms

| Term | Basis |
| --- | --- |
| Measured | A genuine experimental reading with a recoverable measurement record. |
| Observed | A physical event or configuration documented by a firsthand record, photograph or video, without implying a quantitative measurement. |
| Reported | A team or contributor outcome summary with underlying readings missing or incomplete. |
| Calculated | A result derived from documented design parameters or supplied illustrative inputs. |
| Constructed | Synthetic data for exercising a calculation or rule. |
| Proposed | A design, repair or test procedure with no confirmed execution. |
| Not Verified | Evidence insufficient to establish the claim at the stated revision or criterion. |

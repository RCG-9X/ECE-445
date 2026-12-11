# PCB design evidence

## R4 design and fabrication

- [R4 native KiCad project and fabrication files](r4-kicad-and-fabrication.zip). Open `r4/Feeder_Backup.kicad_pro` after extracting. The ZIP contains the hierarchical schematic, board, local footprint/symbol files, original design BOM, GPIO map, Gerber, drill files and component placement exports from `pcb_100mm(3).zip`. Files are selected from the mainboard; the vision-adapter project and local KiCad session/cache files are outside this package.
- [R4 plotted schematic](r4-mainboard-schematic.pdf). Sheet 2 controller and USB-C, 3 power input and converters, 4 A4988, 5 HX711, 6 RTC, and 7 connectors/test points. The overview sheet retains an earlier USB title string in the source, while the title block and board identify R4.
- [October 13 assembly update](r4-assembly-update-2026-10-13.md) and [updated assembly BOM](r4-assembly-bom.csv). These come from `pcb_100mm_Assembly_Updated.zip`. The original BOM inside the native package has the earlier values. The layout and fabrication copper are R4.
- [Release comparison](release_verification.json), [ERC](erc_main.rpt) and [DRC](drc_main_final.rpt). These are existing October 8 project reports. The mock deck independently repeats the design-review result. The check is for design files. Hardware electrical performance requires its own verification.
- [Top copper](../../images/pcb/r4-top-copper.png) · [Bottom copper](../../images/pcb/r4-bottom-copper.png) · [Front placement](../../images/pcb/r4-placement.png) · [3D board render](../../images/pcb/r4-board-3d.png). The fabrication render shows models found by the installed KiCad library.

## R4 and R5

The October layout, schematic, BOM update and manufacture set are marked R4. The [populated physical board](../../images/pcb/07-populated-r5-control-board.jpg) is marked R5 USB. The December PCB deck also labels its pictured board R5 and explains it with R4 design materials. The original R5 design, release files and assembly/rework BOM could not be identified in the repository, PCB archives or saved artifacts. The Demo24 assembly has an R5 board envelope. It supplies placement context without an electrical definition.

In the R4 design BOM, C30 and C57 are 100 nF, and C15 is a 220 µF 35 V electrolytic. C30 bypasses the HX711 VBG reference and C57 decouples U7, the UART buffer. The October 13 update specifies 100 nF 50 V X7R for the matching 0805 population. The December note about a shortage included C15 and a possible through-hole part. R5’s C15 value and any actual substitution remain unresolved. Confirm the relevant pads, capacitance, dielectric/voltage, lead length and mounting before substituting. Leads can reduce the effectiveness of a small local decoupling capacitor at high frequency.

## Bring-up

The [original R4 bring-up plan](bringup-and-test.md) and [USB hardware notes](usb-direct-connection.md) provide connector references and sequencing. The USB note retains its original R3 heading and documents details inherited by R4, subject to the October 13 values. J1 supplies board power. J9 VBUS serves protection, with separate CC pulldowns and an ESD path. GPIO19 and GPIO20 carry USB D− and D+. An optional 3.3 V UART0 service header provides another diagnostic interface. For the regulator test use TP1 as ground, TP2 as protected input, TP3 as 5 V and TP4 as 3.3 V. TP5 is VREF and TP6 is driver enable in the R4 test plan. Confirm designators against the board on the bench before probing.

See [the November/December startup entry](../../README.md#late-2026-11-to-2026-12-02--pcb-startup-investigation) for reported observations, candidate causes and proposed next work.

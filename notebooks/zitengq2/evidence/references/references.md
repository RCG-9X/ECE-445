# Technical references

## Course and project documents

| Reference | Relevance |
| --- | --- |
| [UIUC ECE 445 Lab Notebook Guidelines](https://courses.grainger.illinois.edu/ece445/guidelines/lab-notebook.asp) and notebook lecture slides 3–6 | Dated chronological record, electronic Markdown option, engineering evidence and individual work. The saved course-page copy supplies the electronic section when the site requires sign-in. |
| [Team 18 Design Document, revised copy dated October 2](../design-document-2026-10-02.pdf) | Physical layout §2.2, dispensing §2.7, power §2.9, error budget §2.11, requirements Tables 5 and 7. |
| Ziteng Qian, *Individual Progress Report*, November 4 | Curved saddle revisions, saved Bambu settings, observed assembly state and planned checks. See [source notes](../source-notes.md#november-mechanical-fit-up-and-weighing). |
| Team 18, *Final Report*, §§2.4, 2.6, 3.4, 4.4 and Appendix D | [Selected pages](../final-report-technical-excerpt.pdf) cover weighing, bring-up and verification. The source ZIP includes the original calculation tables and plotted illustrations. |
| Team 18 mock deck, PCB segment and final deck | December 1 design presentation and December 7 system evidence and reported results. See [source notes](../source-notes.md#november-december-pcb-and-demos). |
| [Team Git repository, first schematic commit](https://github.com/RCG-9X/ECE-445/commit/0008b76e2efeff137b11864825e9df7e28b786d8) | October 8 early hierarchical design. The [R4 technical package](../pcb/README.md) is a separate retained archive. |
| [Mechanical CAD and slicer records](../mechanical/README.md) · [Firmware](../firmware/README.md) · [Procurement](../procurement.md) | Model dimensions, interface notes, build decisions and sourcing/fulfillment dates. |

## Manufacturer documentation

| Part or instrument | Design use and source |
| --- | --- |
| TAL220B 5 kg | Rated sensitivity 1.0 ± 0.1 mV/V, nominal excitation range and parallel-beam mounting. [HTC Sensor TAL220B datasheet](https://xonstorage.blob.core.windows.net/pdf/sparkfun_sen14729_apr22_xonlink.pdf) |
| HX711 | Channel A gain settings, RATE pin, PD_SCK/DOUT and analog feedback regulator, Fig. 1. The board netlist determines which resistance is above versus below VFB. [Avia HX711 datasheet](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf) |
| A4988SETTR-T | STEP/DIR/ENABLE logic and shunt-based current regulation. The chip equation is applied to the R4 BOM, while a carrier requires its own shunt value and VREF. [Allegro A4988 datasheet](https://www.allegromicro.com/-/media/files/datasheets/a4988-datasheet.pdf) |
| ESP32-S3-WROOM-1-N8R8 | Module and native USB Serial/JTAG pin multiplexing. [ESP32-S3-WROOM-1 series datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [Espressif USB Serial/JTAG documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/usb-serial-jtag-console.html) |
| AP63205WU-7 and AP63203WU-7 | Fixed 5 V and 3.3 V variants, respectively. Use the actual R4 BOM for inductor and capacitor values. [Diodes AP63200/AP63201/AP63203/AP63205 datasheet](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf) |
| DS3231MZ+ | I²C real-time clock with backup supply. [Analog Devices DS3231M datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231M.pdf) |
| 17HS4401 | Proposed stepper model, phase current and mounting dimensions. [MotionKing catalog, p. 9](https://motionking.com/download/HB_Stepper_Motor_E.pdf#page=9) |
| Keysight 34461A | Differential DC-voltage readout through DMM HI/LO, instrument acquisition settings and SCPI programming reference. [34461A product documentation](https://www.keysight.com/us/en/product/34461A/digital-multimeter-6-5-digit-truevolt-dmm.html) · [Truevolt operating guide](https://www.keysight.com/us/en/assets/9018-03876/service-manuals/9018-03876.pdf) |

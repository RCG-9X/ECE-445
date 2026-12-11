# Bench firmware and instrument acquisition

## October breadboard sketch

Original source: [SmartPetFeeder_Demo.ino](../breadboard/SmartPetFeeder_Demo.ino), from the October 8 team package. The sketch uses the Arduino ESP32 core and the HX711 library by Bogdan Necula when `USE_HX711=1`. It is a bench sketch. The checkout conclusions in the notebook distinguish code behavior from an executed test.

| Function | Archived implementation |
| --- | --- |
| Carrier stepping | `PIN_STEP=4`, `PIN_DIR=5`, `PIN_WAKE=6`, `PIN_EN_N=8`; `m <n>`, `r <n>`, active-low enable, 1,200 µs nominal half-period, 400-step manual limit. |
| Tare | `z` invokes `scale.tare(10)` and requires a new calibration. |
| Span | `calibrateScale` reads ten offset-subtracted samples, rejects absolute changes below 100 counts and divides the raw change by the supplied known mass. |
| Gram reading | `readMass` uses `scale.get_units(3)` and requires a calibrated scale. |
| Bench feeding | `FEEDER_MECHANICS_CONNECTED=false` in the source. The illustrative `f` routine and its constants belong to this bench scaffold. |

Earlier bench documentation mentions a later SPI/DRDY proposal. The [R4 schematic](../pcb/r4-mainboard-schematic.pdf) uses HX711 and assigns J6 to the optional lid switch. Use the configuration-specific pin map.

## Final demo acquisition

The final report records external 5 V excitation of the TAL220B, a Keysight 34461A reading the bridge differential, a PC querying the meter with SCPI and relaying readings to the ESP32-S3, and a separate 12 V StepStick stage. The original DMM acquisition source, PC relay, and final motor/weighing firmware were not recovered. The October sketch above describes the earlier bench setup.

For a repeat capture, record DMM DC range, integration aperture/NPLC, trigger and autozero settings, host and controller timestamps, packet ordering, invalid/missing frames and motor-enable transitions. Preserve the bridge readings in volts and the tare/span used to convert them. The [Keysight references](../references/references.md#manufacturer-documentation) document supported SCPI behavior. Project-specific commands and frames are unresolved.

## Stable-mass reference logic

This pseudocode summarizes the Design Document §2.7 and final report Eq. (6). The release code and exact invalid/stale handling were not recovered.

```text
After motor stop and settling, evaluate five consecutive motor-off samples.
range = maximum(window) - minimum(window)
if range <= 0.8 g:
    return median(window)
otherwise:
    reject the window and continue sampling
```

The supplied [constructed M2 vectors](../constructed/M2-constructed-stability.csv) include equality and a 0.01 g exceedance. A staged test should run the production firmware against those exact inputs and capture the outputs separately.

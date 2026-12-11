# Constructed verification data

These CSVs are the constructed development and verification examples identified in the Team 18 final report §2.4.2 and Appendix D. They are copies from `ECE445_Team18_Final_Report_Source.zip` with filenames that identify their provenance. Column names such as “measured,” “actual,” or “phase current” refer to the assigned values in these examples.

| File | Use |
| --- | --- |
| [M1 constructed calibration](M1-constructed-calibration.csv) | Apply the constructed two-point conversion using 0 and 100 g anchors, then compare with the assigned mass at each of five levels. |
| [M2 constructed stability](M2-constructed-stability.csv) | Compare max minus min with the inclusive 0.8 g threshold and return the median for accepted windows. The 10 Hz input assumption is in the design. |
| [M3 constructed dispensing](M3-constructed-dispensing.csv) | Check residual plus delivered mass against 18–22 g and count the assigned transactions per meal. |
| [M4 constructed faults](M4-constructed-faults.csv) | Apply the low-gain, disable timing, fault log and motor-on time criteria. The phase-current column is constructed. |
| [M4 constructed boundary cases](M4-constructed-boundary-cases.csv) | Examine threshold equality and violations around the specified gain, disable time and motor-on time limits. |
| [M5 constructed removal](M5-constructed-removal.csv) | Compare assigned mass decreases with the 5.0 g threshold and use the reference classes to calculate the confusion counts. |

The [notebook's demo entry](../../README.md#2026-12-02--final-demo) documents the team's observed behavior and reported outcomes. The [final report excerpt](../final-report-technical-excerpt.pdf) records the underlying hardware evidence gaps.

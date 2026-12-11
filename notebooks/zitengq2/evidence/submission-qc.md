# Final submission quality control

## Course compliance

“Guidelines” refers to the [ECE 445 Lab Notebook guidelines](https://courses.grainger.illinois.edu/ece445/guidelines/lab-notebook.asp) and the retained copy of that page. “Slides” refers to the ten-page `LabNotebookSlides.pdf`. The December 7, 2026 course announcement gives the submission instructions for this semester.

| Official Requirement | Source | Relevant Notebook Section | Compliance Status | Remaining Limitation |
| --- | --- | --- | --- | --- |
| Chronological, individual engineering record | Guidelines, electronic notebook option. Slides 3–5 and 9. | [Contents and contribution index](../README.md#contents) | 31 entries attribute individual and joint work. | Reconstructed from retained records. Contemporaneous entry and TA review history is incomplete. |
| Date of each activity | Guidelines, entry format. Slide 6. | [September through December](../README.md#september) | 31 dated headings use supported day, range, week or month precision. | Missing work dates and unconfirmed photo dates retain their uncertainty. |
| Author identification | Slides 4 and 6. | [Chronological entries](../README.md#september) | All 31 entries begin with the author's name. | — |
| Signature at the end of each entry | Slide 6. | [Chronological entries](../README.md#september) | All 31 entries end with Ziteng Qian's typed signature. The introduction records personal approval on 2026-12-10 (Central Time). | Available electronic instructions do not specify a signature format. TA acceptance of typed signatures is unconfirmed. |
| Brief objectives | Guidelines, entry format. | [Chronological entries](../README.md#september) | Every entry states its objective. | — |
| Record of work performed | Guidelines, entry format. Slides 3–5. | [Contribution index](../README.md#individual-contribution-index) | Work, decisions, tests and attributed evidence appear across the semester. | Coverage follows available records. |
| Initial ideas, brainstorming and preliminary investigations | Guidelines, engineering contents. Slides 3 and 5. | [RFA](../README.md#2026-09-01--rfa-concept), [September](../README.md#september), [October](../README.md#october) | Early presence logic, revised one-bowl operation, interfaces and parts research documented. | Original proposal upload and some early discussions were unavailable. |
| Pertinent datasheet information | Slide 3. | [Manufacturer parameter table](../README.md#datasheet-parameters-used-in-the-design) | Manufacturer specifications tied to design values, variants and use. | Installed motor label and actual DMM settings were unavailable. |
| Numbered figures and equations | Guidelines, technical entries. Slide 5. | [Notebook](../README.md) | 39 figures and 13 equations in sequence. | — |
| Hardware schematics and design rationale | Guidelines, hardware design. Slides 3 and 5. | [October](../README.md#october), [R4 and R5](pcb/README.md#r4-and-r5) | Original schematic PDF and KiCad archive, PCB equations and rationale included. | R5 as-built CAD and BOM missing. |
| Experimental setup diagrams and reproducible procedures | Guidelines, verification and tests. Slides 3 and 5. | [October](../README.md#october), [December](../README.md#december), [procedures](verification.md) | Four wiring diagrams, source pin maps and repeat-test methods included. | Exact as-run demo settings and some physical wiring details remain unknown. |
| Recorded observations and measurements | Guidelines, test records. Slides 3 and 5. | [November](../README.md#november), [December](../README.md#december), [evidence terms](source-notes.md#evidence-terms) | Actual observations and team-reported values carry their evidence types. Synthetic cases are labeled. | Original calibration residuals, individual hardware trial data, rail and motor traces missing. |
| Failed designs, debugging, analysis and proposed solutions | Guidelines, design and failures. Slide 5. | [Mechanical iterations](mechanical/README.md), [startup investigation](../README.md#late-2026-11-to-2026-12-02--pcb-startup-investigation) | Fit tradeoffs, solder/stencil difficulties, startup failure, fault hypotheses and proposed tests recorded. | R5 root cause remains open. |
| Design revisions and subsequent tests | Guidelines, design improvements. Slides 3 and 5. | [Coupling iterations](mechanical/README.md), [demo](../README.md#2026-12-02--final-demo) | Design variants, later fit-up, bring-up and alternative demonstration documented. | Exact installed mechanical revision and some as-run test logs are missing. |
| Final performance tests and design verification | Guidelines, final verification. Slides 3 and 5. | [Closeout matrix](../README.md#final-verification-matrix), [test procedures](verification.md) | Each M1–M5 and P1–P5 requirement has its criterion, evidence, status and remaining test. | Raw trials and traces limit verification. |
| Bibliographic references | Guidelines, engineering documentation. Slide 3. | [References](../README.md#references), [source notes](source-notes.md) | Sources and applicable manufacturer sections cited. | Some external sources need login or private repository access. |
| Electronic notebook in Markdown and Git | Guidelines, electronic notebook option. December 7 announcement. | [Notebook root](../README.md), [submission instructions](submission-instructions.md) | Repository-ready folder follows the existing Team 18 NetID pattern. | Author push and TA access remain pending. Historic commits or sign-offs cannot be recreated from the retained material. |
| Review at TA meetings | Slide 4. | [Chronological record](../README.md) | The entries provide documented progress for review. | Attendance and contemporaneous notebook review are unverified. |
| Physical binding, ink, permanent signed inserts and physical corrections | Slides 2, 4, 6–8. | [Electronic evidence and revision summary](revision-summary.md) | Physical-format instructions do not apply to this Markdown package. | The archived files preserve the electronic evidence. |
| Reading Day checkout and digital submission | Guidelines, checkout. December 7 announcement. | [Submission instructions](submission-instructions.md) | Deadline, TA access and checkout instructions documented. | Team checkout attendance, repository push and current TA access require confirmation. |

## Package and rendering checks

| Item | Verified result |
| --- | --- |
| Chronological entries | 31 |
| Numbered figures | 39 |
| Numbered display equations | 13 |
| Supporting files, excluding the main README | 77 |
| Author fields | 31 |
| Typed signatures after personal approval | 31 |
| Pending signature fields | 0 |
| Relative links and heading anchors | 243 checked, including images and appendix links |
| Broken internal links | 0 |
| Markdown and math rendering | GitHub-flavored Markdown parsed locally. All display expressions rendered with equation tags. Checked heading hierarchy, local image files, table structure, code and sign-off placement in the generated HTML. Reviewed responsive layout constraints locally. A browser-rendered desktop and mobile pass remains pending. |
| Archive and technical evidence | Main and nested ZIPs checked. PDFs reopened, images decoded, CSV calculations reproduced and CAD/PCB archive contents inspected. Original binary evidence matches the previous package. |
| External access | Public manufacturer links and citations reviewed. The verified live private repository structure uses NetID directories. The destination notebook will resolve after upload. The project and course pages may prompt for sign-in. The course email and retained guidelines support submission details. |
| Live GitHub rendering | Team repository and existing notebook structure checked in an authorized browser session. The revised notebook has not been pushed. Live rendering requires review after the author commits it. |

## Evidence and technical corrections

- The October sketch and R4 KiCad maps are treated separately. The R4 HX711 divider puts R31 above VFB and R30 below it. The 3.3 V AP63203 reference inductor and R4's archived BOM selection are recorded separately. See the [revision summary](revision-summary.md).
- M2 accepts a span of exactly 0.80 g and rejects 0.81 g. The five-sample window spans four intervals at the design cadence. The actual demo cadence, DMM integration and host-to-controller latency remain unverified.
- All original mechanical, R4 and photographic evidence from the previous package remains included. Final SCPI/PC relay source, raw M1–M5 hardware logs, P1–P5 scope/current traces, native R5 sources and historical approval records are among the remaining gaps. See the [source index](source-notes.md#review-gaps).
- The retained Design Document's OMC stepper URL could not be opened. The notebook cites the available MotionKing matching-model catalog and preserves the documented uncertainty about the installed motor.

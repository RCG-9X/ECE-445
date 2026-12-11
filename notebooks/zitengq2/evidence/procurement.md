# Team 18 procurement record

This is a summary of my dated purchasing correspondence, portal notices and technical BOM. Dates are Central time. Portal totals describe the request status. Vendor amounts and receiving records are identified separately.

## Planning and inventory

| Date | Record | Consequence for the build |
| --- | --- | --- |
| Sep. 22 | I sent Pusong the purchasing/debug-board list. He replied at 7:23 p.m. Central (Sep. 23 UTC). | Use prebuilt breakouts where available. Lab breadboards and hookup wire were expected. The TA quoted $150 for the team and advised against counting on the Pi purchase. I deferred the motor bracket, coupling, hopper, auger and final PCB BOM. |
| Oct. 5–6 | I sent the full availability and budget check. The TA replied with the E-Shop order-form and cabinet options. | The source inventory was provisional. I treated lab 12 V supplies as available for bench tests, checked parts against the actual footprint, and retained options pending stock checks. |
| Oct. 13 | E-Shop assembly update, PCB BOM and `Feeder_Components_Updated.xlsx`. | The update listed matching 0805 X7R decouplers and specified R30/R31 substitutions as a pair. The HX711 board IC stayed separate from the 3.3 V-compatible breakout. The original 4.7 µH and 6.8 µH inductors served different rail positions. |
| Oct. 20–23 | I submitted purchase requests, then revised and resubmitted after the TA's feedback. | I used shared Mouser and DigiKey carts, merged DigiKey requests, checked backorders, and followed the TA's instruction to avoid LCSC through the university purchase process. |
| Nov. 11 | TA advised us to integrate as much of the PCB as practical after procurement delays. | The team continued assembly and maintained a separate carrier and development-board path. The correspondence supplies guidance rather than a verification result. |

## Mouser #265096

- October 23: the portal reports ordered and purchased for **$21.85**. October 27: the portal reports picked up.
- The October 23 Mouser acknowledgment gives **$20.49** merchandise, with **$8.49** shipping and **$0.77** estimated tariffs shown separately. There is no final invoice in the retained record. The early planning cart estimate was **$18.93**.
- Confirmed vendor order lines are listed below. Pickup of the cart does not establish component placement.

| Manufacturer part number | Qty. | Use or description |
| --- | ---: | --- |
| UMJ325KB7106KMHT | 10 | Capacitors |
| AP63205WU-7 | 1 | 5 V fixed buck, U5 |
| AP63203WU-7 | 1 | 3.3 V fixed buck, U6 |
| XAL6060-682MEC | 1 | 6.8 µH power inductor, L2 |
| C0805C224K5RACTU | 3 | 0.22 µF X7R capacitors |
| EEU-FR1V221 | 4 | 220 µF, 35 V low-ESR electrolytics |
| 1715721 | 1 | Two-position, 5.08 mm input terminal block, J1 |

## DigiKey #265733

| Date | Record |
| --- | --- |
| Oct. 23 | The TA's October 28 portal note states that the consolidated request was originally approved October 23. Earlier planning cart estimate was $158.52. |
| Oct. 26 | Purchasing reported that the shared-cart link failed. |
| Oct. 27 | The $146.49 request was returned over possible duplication with another buyer's order. |
| Oct. 28 | I sent a corrected link and resubmitted. The TA said it was this team's only DigiKey request. Portal status changed to Purchased for $146.49. |
| Nov. 10 | I followed up after finding pending receipt and no tracking. The purchasing officer confirmed that the vendor order had not been placed and placed it that day. |
| Nov. 13 | The portal marked the same $146.49 shared cart picked up. The portal gives a cart-level receipt. |

## HX711 and BLE requests

| Item | Date and result |
| --- | --- |
| Tindie/UniTek #265267 | October 23 requested, October 26 portal purchase at $7.00 for a bare HX711. Vendor refund issued October 27 at 8:59 p.m. and forwarded to me October 28. Total refund was $15.99, from $6.99 item cost and $9.00 shipping. Reason was out of stock. |
| Amazon #265846 | October 28 request, October 29 order, November 2 pickup. $7.99 for one pack of five bare SOP-16 HX711 ICs. The TA's note explicitly associates the replacement with #265267. |
| Blue Charm BC021 | October 23 request at $19.45. October 30 return to Initiated pending an approver. Later ordering and pickup remain unconfirmed. |

Project history flagged availability for L1's XAL6060-472MEC (4.7 µH) and the standalone 12 V supply. The verified Mouser inductor is the 6.8 µH L2 part on the [archived BOM](pcb/r4-assembly-bom.csv). The demonstrated bench supply is confirmed by the [final report excerpt](final-report-technical-excerpt.pdf). A vendor order or installed replacement for L1 and a standalone 12 V adapter purchase remain unconfirmed.

## Engineering impact by order

| Date | Supplier | Order ID | Component or purpose | Issue | Resolution | Engineering impact |
| --- | --- | --- | --- | --- | --- | --- |
| Oct. 23–27 | Mouser | #265096 | Regulators, L2 and passives | Distinct portal and vendor totals | Ordered and picked up | Supplied documented power-stage items; L1 still a separate stock concern. |
| Oct. 26–Nov. 13 | DigiKey | #265733 | Shared PCB cart | Link, duplicate question and order placement delay | Corrected link and resubmitted; vendor placement Nov. 10; pickup Nov. 13 | Main cart available mid-November. Development-board path remained useful. |
| Oct. 26–28 | Tindie/UniTek | #265267 | Bare HX711 for PCB | Out of stock | Refunded, including shipping | Needed a footprint-compatible source. |
| Oct. 29–Nov. 2 | Amazon | #265846 | Bare HX711 five-pack | Replaces Tindie order | Ordered and picked up | Supplied bare-chip candidate stock, separately from the breakout. |
| Oct. 23–30 | Blue Charm | BC021 request | Commercial collar beacon | Required approver | Returned pending approval | Commercial beacon fulfillment unconfirmed. Demo used the team’s alternate proximity implementation. |

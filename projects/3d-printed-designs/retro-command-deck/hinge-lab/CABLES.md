# Saddle · Seven-inch cable access

[Inspect eight leads in 3D](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/ports.html) · [Compare the folding decks](README.md) · [Access data](codex/board.json)

**The current SH1 has room for the modeled slim plugs. It fails the all-connected grip study.** Keep this holder as a fit prototype. For a frequently replugged device, open the rear spine around the USB pair and UART2 while preserving its mounting bosses, or put the frequently used connections on accessible extensions. A change to the printed frame needs a separate strength and slicing check.

[![Connected Saddle with both USB-C leads and the six rear harnesses](images/cable-access.png)](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/ports.html)

## Try the fit

1. Choose **USB edge** and **Ghost**. Drag **Unplug** using the adjacent slider to pull just one plug. Blue marks its straight path. The two red boxes show where the grip needs space. Red applies to the pair if either side overlaps.
2. Select **ADC**, then switch **Leads** between **All eight** and **Selected**. Removing the CAN lead frees the simulated grip. Try the larger pads on I²C.
3. Try **None** and choose a card, button or jumper. Blue marks the straight access corridor. Orbit to inspect the rear. Visibility switches do not remove the printed frame from the tests.
4. For the full hinge and electronics paths, use **Fold & assemble**. The service viewer isolates the screen holder and moving saddle cups. Tests also include the stationary assembly at 110°. Unplug external cables for folding. This study makes no claim about cable flex through a fold.

## Results with adjacent leads present

Minimum expansion is a lower bound in mm for equal growth of the plug path box in every direction until the first case contact. It excludes the mating socket. Grip results use both 6 mm and 10 mm pads with example plug sizes, not measured hands. Dimensions are in mm.

| Port | Body X × height × depth | Pull | Case expansion | 6 mm grip | 10 mm grip |
|---|---|---:|---:|---|---|
| Native USB-C | 19 × 12.4 × 6.8 | 54 | 2.54 | UART1 + frame | UART1 + frame |
| UART1 USB-C | 19 × 12.4 × 6.8 | 54 | 2.86 | USB + frame | USB + frame |
| H3 UART2 | 6.5 × 9.6 × 8 | 25 | 0.96 | Frame | Frame |
| J8 ADC | 6.5 × 7.6 × 8 | 25 | 7.40 | CAN | CAN |
| J6 CAN | 6.5 × 5.6 × 8 | 25 | 7.37 | ADC | ADC |
| H1 I²C | 6.5 × 9.6 × 8 | 25 | 7.37 | Clear | RS-485 |
| J7 RS-485 | 6.5 × 5.6 × 8 | 25 | 7.38 | I²C | I²C |
| J3 battery, inward assumption | 6 × 5.8 × 4.3 | 9 | 17.87 | PCB and components | PCB and components |

**J3 needs a physical orientation check.** The section through the supplied CAD has contacts pointing inward. The product image is ambiguous. A separate straight outward 15 mm approach intersects SH1. The dashed alternative on the battery view marks that failed box. Do not force a connector.

## Test boundaries

- The [Waveshare interface key](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7), [touch model](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7/ESP32-S3-Touch-LCD-7.zip) and [hardware record](../../../../hardware/waveshare-7/README.md) inform this independent simplified board. Key features include the offset PCB, backplate, sockets, flex tails, selector pads, indicators, antenna, switches, jumpers and card slot. Small component detail is illustrative. The comparison keeps its original conservative collision proxy and adds this model for visualization.
- [ports.py](ports.py) checks the bare board primitives through 127 mm of vertical insertion. It tests the printed meshes plus the control assembly at the open stop. The optional joystick is absent. Fasteners and internal deck wiring are excluded. Each socket uses an assumed external boot, a straight stroke and an example wire bundle with a 90° turn. Nominal centerline radii are 20 mm for USB, 14 mm for the rear headers and 8 mm for the battery. The lead ends stop after the bend and a 17 mm tail. The display and touch ribbons are illustrative.
- Swept boxes cover each boot and the transport of every segment of its lead. The other seven stay seated. Boxes around each segment add 0.05 mm beyond the bundle radius for chord error. A further 0.30 mm expansion against the case and other leads passes. This is a sensitivity check. A deliberately oversized 18 × 15.6 mm USB cross section fails. Exact latch engagement, tip insertion, stress at the bend, differing overmolds and printer variation remain unmeasured.
- Grip boxes approach from behind and follow up to the first 10 mm of withdrawal. They assume a pinch along the board height for the USB pair and battery, and across the board width for the rear headers. Small pads have 10 mm breadth. Wide pads use 14 mm. Alternative grip angles may work. Straight microSD, reset, boot, UART switch and two termination-jumper probes clear. Access with a fingertip or tool still needs testing.
- With the unit powered down, test each real plug alone, then with its neighbors. Grip the housing and make sure it can be released and removed without pulling the wire or levering against the PCB. Record port, plug dimensions, contact point and ease of removal. Test J3 orientation separately. Do not power multiple inputs for this exercise. [Power and adapter checks](../../../../hardware/waveshare-7/README.md) remain separate from mechanical clearance.

Regenerate with `deck_python ports.py` using the [lab environment](README.md#reproduce). Run `uv run --with playwright python port_smoke.py http://127.0.0.1:8080/hinge-lab/ports.html` from this directory after exporting and serving the viewer.

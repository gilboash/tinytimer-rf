# Gate case for the receiver array

One box for the gate (receiver 1: the XIAO ESP32-C5 with the Wio-SX1262 LoRa module on top), up to three more
C5 receivers and the STEMMA QT 5-port hub.

![preview](out/preview.png)

- **A long, narrow box, about 105 × 40 × 30 mm.** The boards stand in one row with all four USB-C ports out
  through the front wall. Raised dots above each opening give the receiver number (one dot is the gate).
- **The hub hangs under the lid**, held in a frame by two snap lips, right above receivers 2–4. They are low, so
  every hub cable runs a few centimetres straight up; the gate's tall stack stays to the left of the hub.
- **Holding the boards:** each board slides in USB-C first against the front wall and sits on two rails (clear of
  the edge pins and solder joints), between two fins. A receiver's back edge clicks under the hook of a small
  springy post (push the post back to take it out). The gate sits higher, so the LoRa module's header pins under
  its C5 clear the floor, and a rib on the lid presses its stack down.
- **Antenna outputs:** four **SMA bulkhead** holes in the back wall, one behind each C5 for its 5.8 GHz antenna,
  and one at the back of the left wall, behind the gate, for the **LoRa** antenna, so the LoRa antenna points
  away from the 5.8 GHz ones. Each hole is 6.5 mm with a flat (D-type bulkhead connectors can't turn) and a raised
  seat inside for the nut. With `SMA_FLAT = 0` it is round, and a U.FL plug with its lead passes through it too,
  if you'd rather run the existing flat antennas outside.
- The lid closes with four **M2 × 6 mm** self-tapping screws: two at the front corners, two between the back SMA
  connectors.

### Antenna parts

| Qty | Part |
|---:|---|
| 5 | U.FL (IPEX MHF1) to SMA female bulkhead pigtail, D-cut, about 10–15 cm |
| 4 | 5.8 GHz SMA antenna (RP-SMA or SMA: match the pigtail) for the C5s |
| 1 | 868 MHz (EU) or 915 MHz (US) SMA antenna for the LoRa module |

Files: `out/gate_case_base.stl`, `out/gate_case_lid.stl`, and the script that makes them, `gate_case.py`.

## Before you print: measure

The defaults are datasheet sizes, not measurements of your boards. Check these with calipers and change the
parameters at the top of `gate_case.py`, then run it again (`python3 -m pip install manifold3d numpy matplotlib`,
then `python3 case/gate_case.py`):

| Parameter | Default | What to measure |
|---|---|---|
| `BOARD_W`, `BOARD_L` | 17.8, 21.0 mm (measured) | the C5 board outline, without the USB-C socket |
| `GATE_RAIL_H` | 3.0 mm | how far the header pins stick out under the gate's C5, plus a little |
| `GATE_STACK_TOP` | 14.5 mm (measured) | the gate stack: underside of the C5 to the top of the LoRa module |
| `GATE_PINS` | 6.0 mm (measured) | header pins sticking out of the top of the stack; 0 if you trim them (the box gets 6 mm lower) |
| `RX_TOP` | 3.8 mm | a receiver: underside of its PCB to the top of its shield can |
| `HUB_W`, `HUB_D`, `HUB_T` | 25.6, 17.8, 1.6 mm (outline measured) | the hub board outline and thickness |
| `HUB_DROP` | 8.0 mm | from the hub's PCB down to the lowest point of its plugs with cables bent, as it hangs |
| `USB_CENTER_ABOVE_PCB` | 2.6 mm | underside of the PCB to the middle of the USB-C socket |
| `SMA_HOLE_D`, `SMA_FLAT` | 6.5, 5.9 mm | your SMA bulkhead's thread and the width across its flat (0 if it has none) |

## Printing

- PLA or PETG, 0.2 mm layers, 3 walls, 15–20 % infill.
- **Base:** upright, as it comes out of the file. No supports: the USB-C openings bridge 12 mm.
- **Lid:** with its flat top on the bed (the ribs point up), as in the file. No supports.

## Assembly

1. Solder the hub cables to the boards first (GND, 5V, SDA on D7, SCL on D6; see the main README).
2. Fit the SMA bulkheads (nut inside, against the raised seat) and plug each pigtail's U.FL into its board: the
   four back connectors go to the C5s in front of them, the side one to the LoRa module.
3. Put the boards in, USB-C first against the front wall: the gate on the left (one dot), then receivers 2, 3, 4,
   each pressed down at its back edge until it clicks under its hook.
4. Snap the hub into the frame under the lid and plug in the cables.
5. Turn the lid over onto the box (the hub ends up above receivers 2–4) and screw it on.
6. Screw the antennas on outside and point the 5.8 GHz ones the same way. Only the gate's USB-C carries power in
   use (see the warnings in the main README).

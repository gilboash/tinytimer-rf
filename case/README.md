# Gate case for the receiver array

One box for the gate (receiver 1: the XIAO ESP32-C5 with the Wio-SX1262 LoRa module on top), up to three more
C5 receivers and the STEMMA QT 5-port hub.

![preview](out/preview.png)

- **All four USB-C ports face out through the front wall.** Raised dots above each opening give the receiver
  number (one dot is the gate).
- **The hub sits right behind the middle of the row**, so every hub cable is a few centimetres long.
- **The boards slide in from the top** against the front wall and sit on two rails each (clear of the edge pins and
  solder joints). The gate sits higher, so the LoRa module's header pins under its C5 clear the floor. Ribs on the
  lid press every board down, and two more keep the hub in its frame.
- **Antenna outputs:** four **SMA bulkhead** holes in the back wall, one behind each C5 for its 5.8 GHz antenna,
  and one in the left wall beside the gate for the **LoRa** antenna, so the LoRa antenna points away from the
  5.8 GHz ones. Each hole is 6.5 mm with a flat (D-type bulkhead connectors can't turn) and a raised seat inside
  for the nut. With `SMA_FLAT = 0` it is round, and a U.FL plug with its lead passes through it too, if you'd rather
  run the existing flat antennas outside.
- About **105 × 64 × 24 mm** outside. The lid closes with four **M2 × 6 mm** self-tapping screws.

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
| `BOARD_W`, `BOARD_L` | 17.8, 21.0 mm | the C5 board outline |
| `GATE_RAIL_H` | 3.0 mm | how far the header pins stick out under the gate's C5, plus a little |
| `GATE_STACK_TOP` | 13.0 mm | the gate stack: underside of the C5 to the top of the LoRa module |
| `RX_TOP` | 3.8 mm | a receiver: underside of its PCB to the top of its shield can |
| `HUB_W`, `HUB_D` | 25.6, 17.8 mm | the hub board outline |
| `USB_CENTER_ABOVE_PCB` | 2.6 mm | underside of the PCB to the middle of the USB-C socket |
| `SMA_HOLE_D`, `SMA_FLAT` | 6.5, 5.9 mm | your SMA bulkhead's thread and the width across its flat (0 if it has none) |

## Printing

- PLA or PETG, 0.2 mm layers, 3 walls, 15–20 % infill.
- **Base:** upright, as it comes out of the file. No supports: the USB-C openings bridge 12 mm.
- **Lid:** with its flat top on the bed (the ribs point up), as in the file. No supports.

## Assembly

1. Solder the hub cables to the boards first (GND, 5V, SDA on D7, SCL on D6; see the main README).
2. Drop the hub into its frame and plug in the cables.
3. Slide each board in, USB-C first, against the front wall: the gate on the left (one dot), then receivers 2, 3, 4.
4. **Antennas:** fit the SMA bulkheads (nut inside, against the raised seat) and plug each pigtail's U.FL into its
   board: the four back connectors go to the C5s behind which they sit, the side one to the LoRa module. Screw the
   antennas on outside; point the 5.8 GHz ones the same way (straight up, or all angled the same).
5. Screw the lid on. Only the gate's USB-C carries power in use (see the warnings in the main README).

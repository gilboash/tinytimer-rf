# Gate case for the receiver array

One box for the gate (receiver 1, the master: the XIAO ESP32-C5 plugged onto the Wio-SX1262 LoRa module), up to three more
C5 receivers and the STEMMA QT 5-port hub.

![preview](out/preview.png)

- **A long, narrow box, about 105 × 40 × 33 mm.** The boards stand in one row with all four USB-C ports out
  through the front wall. Raised dots above each opening give the receiver number (one dot is the gate).
- **The hub sits on a balcony** right above receivers 2–4: four pillars stand in the gaps beside receiver 3,
  each with a peg into one of the hub's corner mounting holes, and four tubes on the lid press the corners down.
  The plugs face up, so every hub cable runs a few centimetres from the hub down to its board.
- **Holding the boards:** each board slides in USB-C first against the front wall, between two fins. A receiver
  stands on its header pins and two rails between the pin rows, and its back edge clicks under the hook of a
  small springy post (push the post back to take it out). The gate (the C5 plugged into the LoRa module) stands on
  the module's legs the same way, but its stack is taller, so **its USB-C opening sits higher** than the three
  receivers'. The posts and the two fins at the front of each pocket are thick (2.2 and 1.8 mm) so they hold firmly;
  a short rib on the lid presses down on the gate.
- **Antenna outputs:** four **SMA bulkhead** holes in the back wall, one behind each C5 for its 5.8 GHz antenna,
  and one at the back of the left wall, behind the gate, for the **LoRa** antenna, so the LoRa antenna points
  away from the 5.8 GHz ones. Each hole is a round 6.5 mm (your SMA thread measured 6.35) with a raised seat inside for the
  nut; a U.FL plug with its lead passes through it too, if you'd rather run the existing flat antennas outside.
  For D-cut bulkheads set `SMA_FLAT` to the width across the flat, so they can't turn.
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
| `GATE_STACK_H` | 12.5 mm | the master: from the LoRa module's PCB underside to the top of the C5 (the whole gate measures 21 from the leg tips, 23 long with the USB-C socket) |
| `GATE_PINS` | `RX_PINS` − 3 = 5.5 mm | the master's legs under the module's PCB; its rails are 3 mm lower than the receivers' (tuned on a print: the USB-C sat 3 mm too high) |
| `RX_PINS` | 8.5 mm (measured) | header (plastic + pins) under a receiver; 0 if it has none. Cutting them off lowers the box ~6 mm |
| `RX_TOP` | 4.5 mm | a receiver: underside of its PCB to the top of its shield can |
| `HUB_W`, `HUB_D`, `HUB_T` | 25.6, 17.8, 1.6 mm (outline measured) | the hub board outline and thickness |
| `HUB_HOLE_INSET`, `HUB_HOLE_D` | 2.5, 2.5 mm | the hub's corner mounting holes: centre from the edges, diameter |
| `HUB_PLUGS` | 5.0 mm | height of a plug with its cable, above the hub's PCB |
| `USB_CENTER_ABOVE_PCB` | 2.6 mm | underside of the PCB to the middle of the USB-C socket |
| `POST_T`, `POST_W`, `FIN_T`, `FIN_L` | 2.2, 5.0, 1.8, 4.0 mm | thickness and width of the back posts, thickness and length of the front fins |
| `SMA_HOLE_D`, `SMA_FLAT` | 6.5, 0 mm (thread measured 6.35) | your SMA bulkhead's thread and the width across its flat (0 if it has none) |

## Printing

- PLA or PETG, 0.2 mm layers, 3 walls, 15–20 % infill.
- **Base:** upright, as it comes out of the file. No supports: the USB-C openings bridge 12 mm.
- **Lid:** with its flat top on the bed (the ribs point up), as in the file. No supports.

## Assembly

1. Solder the hub cables to the boards first (GND, 5V, SDA on D7, SCL on D6; see the main README).
2. Fit the SMA bulkheads (nut inside, against the raised seat) and plug each pigtail's U.FL into its board: the
   four back connectors go to the C5s in front of them, the side one to the LoRa module.
3. Put the boards in, USB-C first against the front wall: the gate on the left (one dot, its opening is the high one), then receivers 2, 3, 4,
   each pressed down at its back edge until it clicks under its hook.
4. Put the hub on its balcony (its corner holes over the pegs, plugs up) and plug in the cables.
5. Put the lid on (its tubes land on the hub's corners) and screw it on.
6. Screw the antennas on outside and point the 5.8 GHz ones the same way. Only the gate's USB-C carries power in
   use (see the warnings in the main README).

## Gate funnel (optional, first draft, not printed or measured yet)

![funnel](out/funnel_preview.png)

A foil-covered funnel for a gate that stands on the ground beside the opening: the receivers hear the quads in the
opening and much less of the rest of the track. The gate case slides in from behind as it is. Model: `gate_funnel.py`,
105 × 204 × 147 mm plus two stands that tilt it 30–45° up.

| Print | File | Notes |
|---:|---|---|
| 1 | `out/funnel_body.stl` | mouth down, no supports; needs a bed of at least 210 mm |
| 3 | `out/funnel_card.stl` | the dividers |
| 4 | `out/funnel_antenna_table.stl` | one per 5.8 GHz antenna |
| 1 + 1 | `out/funnel_stand.stl`, `out/funnel_stand_mirrored.stl` | four M4 × 12 screws; holes in the feet for tent pegs |

1. Cover the inside of the funnel and its back plate with aluminium foil (spray glue), and both sides of the three cards.
   Overlap every seam by 1 cm and fold the foil over the mouth's edge. Keep foil out of the bay behind.
2. Slide the cards into their ribs from the mouth, so that their foil touches the walls' foil.
3. Stick each flat antenna on a table, all turned the same way, pass its lead through the cell's hole and push the
   table's pegs through the foil into the back plate. The antenna must sit 15 mm in front of the foil and touch it nowhere.
4. Plug the leads into the boards, slide the case in with its antenna holes towards the funnel and the master (one
   dot) at the top, and hold it with a hook-and-loop strap through the slots.
5. **Leave the LoRa antenna outside**, out of the open end of the bay.
6. Quads now read stronger: try `GAIN MANUAL 15` and `CONFIG SAVE`, then calibrate the receivers with the VTX in the
   middle of the opening and redo the fly-bys.

Measure first: `TABLE_X`, `TABLE_Y` (34 × 40 mm, the largest antenna that fits) and your leads' length. `MOUTH_X` sets the
beam along the flight path: 100 mm is about 35°, a smaller mouth is wider.

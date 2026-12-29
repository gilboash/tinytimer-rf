# tinytimer

<img src="web/breaking_carbon.jpg" alt="Breaking Carbon" height="80">

<p align="center">
  <img src="docs/images/tinytimer-reel.webp" alt="The tinytimer rf film: gate and base units, phone setup, calibration and a race" width="360">
</p>

*The 44-second tour: gate, base, setup, calibration and a race. The units and the race page are real; the pilots,
drones and field are computer-made, and the race is staged.*

**Analog FPV lap timing for up to 8 pilots, with a gate you can grow.**
The **gate** listens to the pilots' 5.8 GHz video channels: one XIAO ESP32-C5 does it alone, or add up to three more
C5 **receivers** on a small I2C hub so every pilot is sampled more often. A tiny **base** station receives the laps over
LoRa and turns itself into a WiFi hotspot, and any phone that joins gets the race page. No laptop, no wiring to the track.

<p>
  <img src="docs/images/race-page.png" alt="The race page on a phone" height="520">
  &nbsp;&nbsp;
  <img src="docs/images/gate-case-and-base.jpg" alt="The multi-receiver gate in its printed case, next to the base" height="520">
</p>

*Left: the race page on a phone (demo data). Right: the gate unit (four C5s in one printed case, each with its own
antenna) next to the base.*

- [How it works](#how-it-works)
- [What you need](#what-you-need) · [Parts](#parts) · [Tools](#tools) · [Software](#software)
- [Assembly](#assembly) · [Antennas](#antennas-read-this-first) · [The gate (master)](#the-gate-receiver-1-the-master) · [Receivers and hub](#the-receivers-and-the-hub) · [The gate case](#the-gate-case) · [The base](#the-base)
- [Flashing](#flashing) (flash first, then the hub)
- [First run](#first-run)
- [Using it](#using-it) · [Race logic](#race-logic) · [Levels and thresholds](#levels-and-thresholds) · [Where settings live](#where-settings-live)
- [Troubleshooting](#troubleshooting)
- [Project layout](#project-layout) · [Credits and license](#credits-and-license)

---

## How it works

<img src="docs/images/architecture.svg" alt="System overview: gate, LoRa, base, WiFi, phones" width="100%">

| Piece | What it does |
|---|---|
| **Gate unit** | One box with up to four C5 boards on a shared I2C hub. The **master** (receiver 1: XIAO ESP32-C5 + Wio-SX1262) owns the LoRa link, the pilot names, channels, thresholds and race options in its own flash, and the pass logic. The **receivers** (receivers 2 to 4, plain XIAO ESP32-C5s) each scan only the pilots they are given and report their levels to the master over I2C. A gate with the master alone works too. One 5 V power bank on the master's USB-C powers all of it. |
| **Receivers** | The C5's WiFi radio used as a software-defined receiver. One C5 visits all 8 video channels about 50 times a second each; split the pilots over several and every pilot is sampled several times more often. Each pilot is scanned by exactly one receiver, chosen on the pages. |
| **Base** (XIAO ESP32-S3 + Wio-SX1262) | Receives and acknowledges the gate's packets, runs the race (laps, hole shot, standings), and serves the web pages from its flash over its own open WiFi network **`tinytimer_breaking`**. A captive portal opens the page when a phone joins. To the base the whole gate unit is still one gate with 8 pilots. |
| **Phones** | Join the hotspot and use the race page. Voice call-outs, lap beeps and the round history run in the phone's browser. |
| **Computer** (optional) | `server/lapserver.py` reads the master and the base over USB and serves the same pages plus a live signal graph, for tuning and debugging. |

Lap times are exact: the difference of two stamps from the gate's own clock, so radio delay never touches them.

---

## What you need

### Parts

For one base and a gate unit of a master and three receivers (the one in the photos and in the printed case); take
fewer C5s and no hub for a single-C5 gate.

| Qty | Part | Used for | Notes |
|---:|---|---|---|
| 1 to 4 | **Seeed Studio XIAO ESP32-C5** | the master and the receivers | The 5 GHz capable one. It has **B** (boot) and **R** (reset) buttons and a USB-C port. One is the master, the rest are receivers; they all run the same firmware. |
| 1 | **Seeed Wio-SX1262 for XIAO** (LoRa module, V1.0), the model to use for the master. Listed as *"Seeed Wio-SX1262 for XIAO Series (XIAO NRF52840 / XIAO ESP32S3) 868MHz LoRa Module 915MHz, Semtech SX1262 chip 862-930MHz"* | master | The loose module with a pin row on each side underneath and a socket row on top for the C5 to plug into (see the photos and [the straight stack](#the-gate-receiver-1-the-master)). It came with an S3 kit originally, but it is the same board and works with the C5. 868 MHz / 915 MHz versions exist; the firmware runs 868.1 MHz (EU) or 915 MHz (US), chosen on the pages. About US $9 from AliExpress (price seen 2026-12-06; the listing was sold out that day, so look for the same name from Seeed or another shop). |
| 1 | **STEMMA QT / Qwiic 5-port hub** (e.g. Adafruit 5625; the AliExpress *"5-Port Passive Hub Board with JST SH 1 Connector, Qwiic / Stemma QT"* at about US $4 is the same design) | the I2C bus | All five ports are wired in parallel (four are used); 25.6 × 17.8 mm with a mounting hole in each corner, which the [case](case/README.md) uses. Only for a gate with receivers. |
| 1 per C5 (4 for the master and 3 receivers) | **JST-SH 1.0 mm 4-pin cable**, 28 AWG, 10 cm (e.g. *"10PCS spacing 1.0mm wire cable connector SH1.0 JST 2/3/4/5/6/7/8/9/10 pin, double connect terminal plug"*, choose **4P, 10 CM**, about US $1.2 for 10) | hub to each C5 | A plug on each end: plug one end into the hub, cut the other off and solder the four wires to the board. |
| 1 | **Seeed XIAO ESP32-S3 with Wio-SX1262** (the kit) | base | The kit includes the S3 and its LoRa module as a matched pair. |
| 2 | **860–930 MHz antenna with U.FL lead** | one per LoRa module | The small flexible Seeed antenna ("A-03") that ships with the modules is what the photos show. |
| 1 per C5 | **5.8 GHz antenna** | each receiver and the master | The flat Seeed "XIAO FPC Antenna A-01" that comes with the C5 (stuck to the case in the photos), or any U.FL 5.8 GHz antenna. Point them all the same way and keep them a few cm apart. |
| 2 | **1×7 pin headers, 2.54 mm** | stacking the master's two boards | Two strips for the master stack (see photos). |
| 2 | **USB-C data cables** | flashing, powering | Must be data cables, not charge-only. |
| 1 | **USB power for the gate**: a **21700 battery power-bank case** (the red one in the photo below, with a built-in USB-C lead and a charge display) or any 5 V power bank, **5 V, 2 A or more** | powering the gate unit away from a computer | A 21700 cell in a power-bank case gives many hours; a gate with four C5s draws about 2 W at most. It plugs into the master only. |
| 1 set | **Gate case** (optional) | the gate unit | **3D-printed, in this repo:** `case/out/gate_case_base.stl` and `gate_case_lid.stl`, 105 × 40 × 33 mm, plus four M2 × 6 mm self-tapping screws. See [The gate case](#the-gate-case). |
| 5 (with the case) | **U.FL (IPEX MHF1) to SMA female bulkhead pigtail**, D-cut, 10–15 cm | antennas out of the gate case | Four for the C5s, one for the LoRa module. Without them, run the flat antennas' U.FL leads out through the same holes. |
| 4 + 1 (with the case) | **SMA antennas**: four 5.8 GHz, one 868 MHz (EU) or 915 MHz (US) | outside the gate case | RP-SMA or SMA: match the pigtails. |
| 1 | **Base case** (optional) | base | **[thing:7431467 on Thingiverse](https://www.thingiverse.com/thing:7431467)** (it also fits a single-C5 gate). Any case works that keeps the antenna outside metal and USB-C reachable. |
| – | A phone with WiFi | race page | Any modern phone. |

**Shopping list at a glance** (gate of a master and three receivers in the printed case, plus the base): 4 XIAO
ESP32-C5, 1 Wio-SX1262 for XIAO, 1 XIAO ESP32-S3 + Wio-SX1262 kit, 1 five-port STEMMA QT hub, 4 JST-SH 4-pin
10 cm cables, 2 strips of 1×7 headers, 5 U.FL-to-SMA pigtails, 4 SMA 5.8 GHz antennas and 1 SMA 868/915 MHz
antenna (or the antennas that ship with the boards), 4 M2 × 6 mm self-tapping screws, a 5 V power bank, two USB-C
data cables, and the printed case.

> **Region.** The LoRa link runs on **EU 868.1 MHz** (SRD band, 1 % duty cycle: the firmware stays well under
> it) out of the box, or **US 915 MHz** (500 kHz wide). Switch on the pages, see [Region](#region). Check your
> local rules.

### Tools

Soldering iron and solder (the master needs ~14 joints, each receiver 4 wires), flux, tweezers, flush cutters, a multimeter with a
continuity buzzer, and a magnifier if your eyes are like mine.

### Software

| What | Why | Notes |
|---|---|---|
| **Git** | get the code | |
| **Python 3.9+** | PlatformIO and the optional computer-side server | 3.11 was used |
| **PlatformIO Core 6.2 or newer** | builds and flashes both boards | A distro/system `pio` older than 6.2 is too old for the pinned ESP32-C5 platform: install it in a virtual environment (below). The first build downloads the ESP-IDF based toolchain (a few hundred MB). |
| **pyserial** | the optional USB server | `pip install pyserial` |
| **A browser** | Chrome, Safari or Firefox | for the pages; Chrome on a computer for the debug pages |

```sh
git clone https://github.com/gilboash/tinytimer-rf.git
cd tinytimer-rf
python3 -m venv .venv
.venv/bin/pip install "platformio>=6.2" pyserial
```

Everything below that says `pio` means `.venv/bin/pio`. On Windows use `.venv\Scripts\pio`.

---

## Assembly

**Build order.** 1) Stack and solder the master. 2) Solder a hub cable to every C5. 3) Flash each board over USB and
set its role, with its hub cable unplugged ([Flashing](#flashing)). 4) Fit the boards, the hub and the antennas in
the case. 5) Plug in the hub cables and power the master only.

### Antennas: read this first

**Never power a LoRa module without its antenna attached.** Transmitting into an open U.FL connector can
damage the radio. Press the antenna's U.FL plug straight down onto the module's U.FL socket until it clicks,
then stick the flat antenna somewhere clear of metal and away from the board. Do this before the first power-up.

### The gate (receiver 1, the master)

The master is the XIAO ESP32-C5 with the Wio-SX1262 underneath it. The two boards use the same pin
positions, so the pins simply connect straight through. (A gate without receivers is just this one unit.)

<p>
  <img src="docs/images/gate-top.jpg" alt="Gate, top side: the XIAO ESP32-C5" width="49%">
  <img src="docs/images/gate-underside.jpg" alt="Gate, underside: the Wio-SX1262 with its pin labels" width="49%">
</p>

*Left: the C5 on top. The two small buttons at its antenna end are **B** (boot) and **R** (reset); USB-C is at the
bottom. Right: the underside, where the LoRa module sits. Its silkscreen names the pins (RF-SW, NSS, RST, BUSY,
DIO1 on one row; SCK, MISO, MOSI, 3V3, GND, VIN on the other) and carries the U.FL antenna connector.*

1. **Line the boards up.** Hold the C5 with its USB-C port pointing towards you. The Wio-SX1262 goes under it with
   its silkscreen facing away from the C5 and its pin rows directly beneath the C5's two pin rows, antenna end to
   the antenna end. On the module the pin labels `DIO1, BUSY, RST, NSS, RF-SW` should sit under the C5's `D0, D1,
   D2, D3, D4`, and `SCK, MISO, MOSI` under `D8, D9, D10`.
2. **Place a 1×7 header through each of the two rows** so the long pins stick out of the module's side, and
   tack one pin on each strip while everything is held flat.
3. **Solder all pins** on both boards, about 14 joints. Keep the iron short on each joint: these boards are tiny
   and the pins are close together.
4. **Check for bridges.** With the multimeter on continuity, make sure no two neighbouring pins are connected,
   and that `3V3`, `GND` and `5V/VIN` are not shorted to each other.
5. **Attach the antenna** (see above).

> **A second way to stack it.** The module above can also sit *straight* under the C5, with its own silkscreen
> `DIO1, RST, BUSY, NSS, RF_SW` under the C5's `D1, D2, D3, D4, D5` (its `D0` pin under the C5's `D0`), instead of
> shifted one place as in the steps above. The gate firmware tries both pin layouts at start-up and uses whichever
> answers; `LORA?` shows `up:1`, and the boot log says `LORA up after N tries, pin layout straight` or `shifted`.
>
> <img src="docs/images/gate-stack-straight.jpg" alt="The C5 plugged straight onto the Wio-SX1262, with the hub cable soldered on" width="49%"> <img src="docs/images/wio-sx1262-pins-underside.jpg" alt="Wio-SX1262 for XIAO V1.0, pin side: D0, DIO1, RST, BUSY, NSS, RF_SW, D6 / VIN, GND, 3V3, MOSI, MISO, SCK, D7" width="49%">

What gets connected, so you can verify your joints (for the shifted stack):

<img src="docs/images/gate-wiring.svg" alt="Gate wiring: C5 pins to the Wio-SX1262 pins" width="100%">

| Wio-SX1262 pin | XIAO ESP32-C5 pin (GPIO) | Signal |
|---|---|---|
| NSS | D3 (7) | SPI chip select |
| BUSY | D1 (0) | radio busy flag |
| DIO1 | D0 (1) | radio interrupt line (polled) |
| RF-SW | D4 (23) | RX enable of the antenna switch |
| RST | D2 (25) | wired, but it does **not** reset the chip, see [Troubleshooting](#troubleshooting) |
| SCK / MISO / MOSI | D8 / D9 / D10 (8 / 9 / 10) | SPI |
| 3V3, GND, VIN | 3V3, GND, 5V | power |

These pins are set in `gate/src/gate/board_pins.h` if you wire it differently.

### The receivers and the hub

Every C5 other than the master is a **receiver**. They all hang on one STEMMA QT hub: four wires to each board, and
nothing else (their own 5.8 GHz antenna scans the pilots). Flash and set up each board **before** you wire it to the
hub, see [Flashing](#flashing).

<img src="docs/images/receivers-wiring.svg" alt="The gate (receiver 1) and up to three more receivers on a STEMMA QT hub: GND, 5 V, SDA and SCL to every board" width="100%">

| Hub wire | Every board (the master and each receiver) |
|---|---|
| GND | GND |
| VIN (red), carrying **5 V** | **5V** pin |
| SDA | **D7** |
| SCL | **D6** |

- **One power source.** The power bank (or a computer) plugs into the **master's USB-C only**; the master's 5V pin
  feeds every receiver through the red wire. **Never connect USB to an extra receiver while its hub cable is
  attached** (unplug the cable at the hub first), and never power the gate and the receivers from separate USB
  supplies at the same time: two supplies would fight over one 5 V line.
- **The red wire is 5 V here**, not the 3.3 V that STEMMA QT normally carries. Don't plug a regular STEMMA QT
  sensor into this hub.
- **No resistors needed.** Every board turns on its own I2C pull-ups. With long cables or bus errors add one
  4.7 kΩ from SDA to 3V3 and one from SCL to 3V3, on the master only.
- **Cable colours vary.** Solder the same colour to the same pin on every board, and match the colours to the hub's
  printed GND / VIN / SDA / SCL labels with a meter.
- **Every board uses the same two pins**, SDA on D7 and SCL on D6. On the master D6 is on the left row under the
  LoRa module (unused by it) and D7 on the right row. A receiver wired the other way round (SDA on D6) still works
  if you set it up with `ROLE RECEIVER <n> SWAP`.
- Keep the bus short (well under 50 cm) and the 5.8 GHz antennas a few cm apart.

Wiring one board:

1. **Cut one 4-pin cable** about 6–8 cm from one plug (the plug end goes to the hub) and strip 2 mm of each wire.
2. **Find the wires** with the meter: plug the cable into the hub and beep each loose wire against the hub's GND,
   VIN, SDA and SCL pads. Note the colours; use the same colours on every board.
3. **Tin and solder** GND to GND, VIN to 5V, SDA to D7 and SCL to D6, from the top of the board's pins. On the
   master solder to the C5's pins above the LoRa module.
4. **Check** with the meter that 5V and GND are not shorted and that no wire bridges to a neighbouring pin.
5. **Leave it unplugged from the hub** until the board is flashed and its role is set.


### The gate case

<p>
  <img src="docs/images/gate-case-ports.jpg" alt="The gate case, front: four USB-C ports" width="49%">
  <img src="docs/images/gate-case-inside.jpg" alt="Inside the gate case: four C5 on their rails and the hub" width="49%">
</p>

*Left: the front, one USB-C opening per board (dots above each one give the receiver number; the master's is the high
one). Right: inside, with the hub over receivers 2 to 4 and its four wires going to every board.*

One printed box holds the master, three receivers and the hub, about 105 × 40 × 33 mm, with the four USB-C ports out of
the front so each board can be flashed and its role set without opening it. The boards stand on their header pins,
each clicking under a hook at its back edge; the hub sits on four pillars above receivers 2 to 4 and the lid presses
it down. Antennas leave through round holes in the back wall (and the side wall for the LoRa one). Files, measurements
and the parameters to adjust for your parts are in [`case/README.md`](case/README.md); the model is `case/gate_case.py`.

Putting it together (print settings in [`case/README.md`](case/README.md#printing)):

1. **Solder the hub cables** to all four boards and **flash them** first (see [Flashing](#flashing)).
2. **Fit the SMA bulkheads** (nut inside, against the raised seat) and plug each pigtail's U.FL into its board: the
   four in the back wall go to the C5 in front of each, the one in the left wall to the LoRa module. Or, as in the
   photos, plug the boards' own flat antennas in and run their leads out through the same holes.
3. **Put the boards in**, USB-C first against the front wall: the master on the left (one dot), then receivers 2,
   3 and 4. Press each down at its back edge until it clicks under its hook. Each USB-C should sit right in its
   opening.

   <p>
     <img src="docs/images/case-assembly-hub-lifted.jpg" alt="The boards standing on their rails, each held by a back post, with the hub lifted and its cables plugged in" width="49%">
     <img src="docs/images/case-assembly-front.jpg" alt="The front wall: four USB-C sockets lined up with their openings" width="49%">
   </p>

   *Left: the hub lifted out of the way. The receivers stand on their header pins between the rails, the back edge of
   each clicked under its post, and their antenna leads leave through the back wall. Right: the front, with every USB-C
   socket in its opening and the number dots above them.*
4. **Put the hub on its pillars** (corner holes over the pegs, plugs up) and plug in the four cables.

   <p>
     <img src="docs/images/case-assembly-open.jpg" alt="The open case: the hub on its pillars above the receivers, four cables to the boards" width="49%">
     <img src="docs/images/case-assembly-master.jpg" alt="The master (C5 on the Wio-SX1262) at the left end, next to receiver 2 under the hub" width="49%">
   </p>

   *Left: the open case ready for the lid, the hub on its pillars above receivers 2 to 4 with a cable to every board.
   Right: the master at the end of the row (the C5 on the Wio-SX1262's black header), its hub cable soldered on top,
   next to receiver 2 under the hub.*
5. **Close the lid** (its tubes land on the hub's corners, its rib on the master) with four M2 × 6 mm screws.
6. **Screw the antennas on** outside, the 5.8 GHz ones all pointing the same way. Power goes into the master's
   USB-C only.

### The base

The base is the XIAO ESP32-S3 plus its Wio-SX1262 from the Seeed kit. The kit's radio talks to the S3 over fixed
internal connections (the pins are set in the base firmware), so no jumper wires are needed between them.

<p>
  <img src="docs/images/base-top.jpg" alt="Base: XIAO ESP32-S3 with the Wio-SX1262 and its antenna" width="49%">
  <img src="docs/images/base-pins.jpg" alt="Base, pin side" width="49%">
</p>

*The base. Left: the S3 with the Wio-SX1262 and its antenna lead. Right: the other side, with the header pins.
The base needs only the USB-C port for power.*

Attach the antenna before the first power-up, as above.

### The finished units

<img src="docs/images/gate-case-and-base.jpg" alt="The gate unit and the base in their printed cases" width="80%">

*The gate unit (black, four C5 boards with their 5.8 GHz antennas stuck to the case and the LoRa antenna leaving through
the top) and the base in its own printed case ([Thingiverse](https://www.thingiverse.com/thing:7431467)). Power the gate
unit from a power bank into the master's USB-C port. The base can run from any USB power source; a second power bank
works as well.*

<img src="docs/images/packaged-units.jpg" alt="The first-generation single-C5 gate and the base in their cases, with the 21700 battery power bank" width="60%">

*The first generation, a single-C5 gate, with the 21700 battery power-bank case that powers the gate at the track (its
USB-C lead plugs straight into the gate's USB-C port).*

Mount the gate where the quads pass, with its antenna clear of metal and carbon. The base can sit anywhere within
LoRa range (hundreds of metres in the open), with your phones within WiFi range of it.

---

## Flashing

You flash each board once over USB-C; after that all settings go over the air (a receiver's number is kept in its own
flash).

> **Flash first, then the hub.** Set up every board on its own, on USB, **before** it is wired to the hub. Boards on
> the hub share one 5 V line and one I2C bus: a board on USB with its hub cable plugged in puts two supplies on that
> line, and a board that restarts in the middle of a transfer can hold the bus. So the order is always:
> **1.** flash and configure each board alone, **2.** only then wire the hub, **3.** power the master.

### The sequence

1. **One board at a time**, so you know which port is which. The ports show up as:

   | OS | Looks like |
   |---|---|
   | macOS | `/dev/cu.usbmodem…` |
   | Linux | `/dev/ttyACM…` |
   | Windows | `COM…` |

2. **Flash the base** (XIAO ESP32-S3):

   ```sh
   cd base
   ../.venv/bin/pio run -e base -t upload --upload-port /dev/cu.usbmodemYYYY
   ```

   The base build also packs the web pages from `web/` into the firmware, so rebuild and reflash the base after
   changing anything in `web/`.

3. **Flash every C5**, the master and each receiver, with the *same* firmware, one by one, with **no hub cable
   plugged in** (a receiver whose cable is already soldered: unplug the cable at the hub end first):

   ```sh
   cd gate
   ../.venv/bin/pio run -e esp32c5 -t upload --upload-port /dev/cu.usbmodemXXXX
   ```

4. **Give each receiver its number**, while it is still alone on USB. Run `server/lapserver.py`, open
   `http://localhost:8421/gate`, and in **This board's role** pick **Receiver 2** (then 3, 4, 5 for the next boards) and
   press **Set role and restart** (terminal: `ROLE RECEIVER 2`). The master stays **Receiver 1**, the default. Label each
   board with its number. After a reflash check with `ROLE?` that the number is still there and set it again if not.
5. **Check each board before it goes on the hub.**
   - **Master:** `LORA?` answers `"up":1,"err":0`. If it says `"up":0`, see [Troubleshooting](#troubleshooting).
   - **Receiver:** `ROLE?` answers something like `{"role":3,"receiver":2,"addr":"0x11","i2c":"ESP_OK",...}`.
   - **Base:** the Base station page shows its hello and a heartbeat.
6. **Now the hub.** Unplug every receiver from USB, wire them as in [The receivers and the hub](#the-receivers-and-the-hub),
   fit them in the case, plug in the hub cables, and power the master only. At boot the master waits up to 8 seconds for
   its receivers to wake up and answer (about 3 seconds with three receivers), then starts LoRa, so the base's first
   status already lists them.

### Later reflashes

Same rule: **unplug that board's hub cable at the hub end**, flash it over USB, check its role, plug the cable back in.
A single C5 gate with no receivers can be flashed any time. The master and its receivers must run the same firmware
version: a receiver left on an older one shows as *not answering*.

### If the upload cannot connect (download mode)

- **C5 (master or receiver):** hold **B**, tap **R**, release **B**, then run the upload again. The C5 sometimes leaves
  download mode after a failed attempt; if it will not come back, see the flashing notes in
  [`docs/upstream/widscan58-CLAUDE.md`](docs/upstream/widscan58-CLAUDE.md).
- **S3 (base):** unplug it, hold its **BOOT** button, plug it in, release.

The first build downloads the toolchain and takes a few minutes; later builds take seconds. With several USB devices
the computer-side server (`.venv/bin/python server/lapserver.py`) finds the master and the base by what they answer.

---

## First run

1. Power the **gate unit** (power bank into the master's USB-C) and the **base**.
2. On a phone join the WiFi network **`tinytimer_breaking`** (no password; the name can be changed on the **Base
   station** page). The race page should pop up by itself
   (a "sign in to network" page). If it does not, open **http://192.168.4.1**. If the phone asks, choose to stay
   connected although there is no internet. On an iPhone the pop-up is a limited window: use *Open in Safari* for a
   real race (sound and screen-lock need it).
3. The first status packet from the gate arrives within 15 seconds; the page shows the gate's pilots and settings
   and, in the **Receivers** card, every receiver on the hub.
4. **Race page:** tick the pilots who are flying, type their names (they are saved in the gate), pick their channels.
5. **With receivers:** calibrate them once for the new gate, see [Levels and thresholds](#levels-and-thresholds), and choose who scans which pilot, see [Splitting the pilots over the receivers](#splitting-the-pilots-over-the-receivers).
6. Press **Start** and fly. Each pass is beeped and called out, and appears in the standings and lap table.
7. Set each pilot's thresholds for the track with a **Fly-by** on the **Base station** page (below).

A freshly flashed gate and base talk to each other straight away on the **open network**. That is fine with one
set at the field. To keep two sets apart, or before you hand a set to someone else, **pair** them (next section).

### Splitting the pilots over the receivers

- **The Receivers card** on the **Base station** page (and on the gate's own page) lists every connected receiver:
  whether it answers, which pilots it scans and their live level (start **Live levels** on the base page to see it
  move), with a **Test pass** button per pilot. A test pass starts on that receiver and travels through the gate and
  LoRa to the page, which shows how long it took; that checks each receiver on its own.
- **Choose who scans which pilot** in the **Receiver** column of the pilots table. It offers only receivers that are
  connected. The gate sends each receiver its channels and thresholds; a receiver with no pilots just idles. For
  example with three receivers: pilots 1–2 on Receiver 1 (the master), 3–4 on Receiver 2, 5–6 on Receiver 3, 7–8 on
  Receiver 4.

Thresholds, calibration, live levels and pass detection work the same for every pilot whichever receiver scans it. A
pass a receiver detects reaches the base within about 50 ms of one the master detects itself.

---

## Pairing a gate and a base

Every board starts on the **open network** (network 0), so a fresh gate and a fresh base work together with
nothing set up. Pairing gives your set its **own network number**: after that your base only hears your gate,
and two sets at the same field no longer count each other's laps or overwrite each other's settings. It is
done from the web pages, and the result is kept in each board's flash.

### Pair a new set (no computer needed)

1. Power the **base** and connect a phone to its WiFi (`tinytimer_breaking`).
2. Open the **Base station** page (`/base`). The **Pairing** card shows *open network (not paired)*.
3. Press **Pair a gate**. The base picks a random network number for this set and offers it for 60 seconds.
4. **Power on the gate** (or leave it on: a gate that has never been paired takes the first offer it hears).
5. Within a few seconds the card says **Gate 1 joined network N**. The gate's next status packet arrives on the
   new network and the page shows **Linked**.

Pair **one set at a time**: during those 60 seconds any unpaired gate in range would join.

### Pair a gate that is already paired

A paired gate ignores pairing offers, so another base cannot take it over. To move it to a new base, either:

- **From its old base:** on that base's page press **Unpair**. The gate and that base go back to the open network.
  Then pair it from the new base as above.
- **From the gate's own page** (gate on a computer's USB, `server/lapserver.py` running, open
  `http://localhost:8421/gate`): in the **LoRa** card press **Accept pairing (2 min)**, then **Pair a gate** on the
  new base. Use this when the old base is lost or broken. **Unpair** on the same card puts just the gate back on
  the open network.

### Unpair

**Base station page → Pairing → Unpair.** The base tells the gate to move to the open network, waits for it to
confirm, then moves itself. If the gate is off or out of range the base moves on its own and says so; unpair the
gate from its own page later (USB), or reflash it.

### Region

The **Region** setting picks the band: **EU 868 MHz** (868.1 MHz, 250 kHz) or **US 915 MHz** (915.0 MHz, 500 kHz).
Both boards must be on the same region to hear each other, and pairing only works between boards on the same
region.

- **Both boards already talking:** on the Base station page pick the region and press **Change region**. The gate is
  moved first over LoRa, then the base follows when the gate confirms.
- **A fresh board in the US:** boards come up on EU 868. Either set the region on each board's page first (the gate's
  from its own page over USB), or build with `-DLL_REGION_DEFAULT=1` added to `build_flags` in both
  `gate/platformio.ini` and `base/platformio.ini` so they come up on US 915.

Boards must run the same LoRa protocol version (the base reports it as `ver` in its hello): after updating,
reflash **both** boards.

---

---

## Using it

### Race page (`/`)

<img src="docs/images/race-page.png" alt="Race page" width="360">

- **Roster:** tick a pilot to include them, type over a name to change it, pick a channel, set enter/exit thresholds.
- **Standings:** position, lap count, best lap, best two consecutive, last lap, gap.
- **Lap times:** a table per round (the hole shot **HS**, each lap, best, two consecutive, total). The fastest lap
  of the round is highlighted. Rounds are kept in the phone, newest first.
- **Race options:** target laps, minimum lap time, countdown, whether the first lap counts, callout language and voice,
  lap beep, keep-screen-awake.

### Base station page (`/base`)

Link health (RSSI and SNR charts, packet counters), **Pairing** (network, region, pair / unpair), the table of pilots with their channel, enter and exit thresholds
and a **Gate has** column that says whether the gate agrees with what you set, **calibration** (*Calibrate receivers* once per gate,
*Fly-by* per track, see [Levels and thresholds](#levels-and-thresholds)), a **Live levels
over LoRa** graph, and the passes the base has received.

### Gate debug page (`/gate`, needs the gate on a computer's USB)

<img src="docs/images/gate-debug.png" alt="Gate debug page: live signal per pilot" width="100%">

*Live signal per pilot (simulator data in this screenshot), with the selected pilot's enter (dashed) and exit (dotted)
thresholds, calibration, test passes and the gate's LoRa state, including its network, region and an
**Accept pairing** button.*

---

## Race logic

The race rules are ported from the Chorus32 race page (*Chorus32-LapTimerBreakingCarbon*):

- Pilot names are edited inline in the roster or the standings.
- The **hole shot** (start to the first gate crossing) is timed, but it counts as a lap only if *First lap counts*
  is ticked.
- **Nothing scores after a pilot takes the flag**, but later laps are still timed and shown struck through.
- Position is **laps first, then time on track.**
- A lead change, the last lap and every finish are announced; each crossing gets a beep pitched per pilot.
- Target laps defaults to 20 so a practice round does not end by accident.

The base keeps the raw laps of the current round (lap 0 is the hole shot) and streams them; the page derives
everything else. A phone that reloads mid-race rebuilds the round from the base, and the history stays in the phone.

## Levels and thresholds

The gate reports each pilot's level as **SNR**: dB above that channel's own noise floor, re-measured on every
capture. Absolute noise floors differ by several dB between channels, SNR does not, so one threshold shape fits
every pilot and follows gain changes. The pages show and accept **dB**.

A crossing **starts** when the smoothed level reaches **enter** and **ends** when it falls below **exit**; the pass
is stamped in the middle of the peak. Defaults are enter 16 dB / exit 8 dB. Set up a gate in two steps:

**1. Once per gate: calibrate the receivers.** Antennas, cables and boards differ, so the same quad reads a few dB
apart on different receivers. Put one quad with its VTX at **25 mW**, on any analog channel, about 1 m in front of the
gate, turn every other VTX off, and press **Calibrate receivers** on the Base station page (or the Gate debug page). In
about 14 s the gate finds the channel, reads it on every receiver at the same time and gives each one a **trim** that
brings it to their average. From then on enter and exit mean the same whichever receiver a pilot is on. With no VTX on,
nothing is changed. The trims are kept in the master's flash; repeat this after changing an antenna or a board. (This is
Chorus32's "Calibrate RSSI", done against the average instead of a fixed scale.)

**2. Per track: fly-by.** Press **Fly-by** in a pilot's row (or **Fly-by: all pilots**), start away from the gate, and
fly through it once and away again within a minute. The gate takes the peak of the pass, and the level the pilot
stayed under for three quarters of the time as quiet, and sets enter and exit 60 % and 35 % of the way between them. It
sets and saves them itself, so it does not matter if the phone goes to sleep. A pass has to stand 10 dB above quiet and
end; a stronger one later in the minute replaces it, and another pilot's signal leaking in is ignored. A pilot that was
not seen keeps the old thresholds.

By hand instead: with the quads off *Measure noise*, with a quad in the gate *Measure peak*, then *Fill suggested
thresholds* uses the same 60 % and 35 %.

**Radio gain.** All receivers scan at gain 25, which the master sends them. A receiver that is overloaded reads *lower*,
not higher, so more gain makes a close pass look worse. If your pilots fly high power very close to the gate, try `GAIN
MANUAL 15` and then `CONFIG SAVE` on the master's terminal (10 steps are about 12 dB), and redo the fly-by.

## Where settings live

In the **master's flash**: pilot names (12 bytes each), channels, thresholds, receiver trims, target laps, countdown, the hole-shot
option and the minimum lap time, saved a couple of seconds after any change. The base and the computer server keep
only a cache and **adopt what the gate reports**. An edit is sent to the gate (USB if attached, else over LoRa,
retried until confirmed) and shielded for 20 s from a stale report. A gate powered on its own therefore comes back
as it was left, and every phone shows the same thing. Still per phone: round history, callout language and voice,
beep, screen-awake.

The base's **WiFi hotspot name and channel** (default `tinytimer_breaking`, channel 6; the **WiFi hotspot** card on the
Base station page, or `WIFI <channel> <name>` on the base's terminal) are kept in the base's flash. Use a name of its
own for each base when there are several at a field, and channel 1 for an ESP32 bridge that shows laps on HDZero goggles.
A change restarts the hotspot, so phones have to join it again; a running race carries on.

The **LoRa network and region** are kept by each board on its own (the gate in its flash, the base in its flash),
set by pairing; see [Pairing](#pairing-a-gate-and-a-base).

---

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Master `LORA?` shows `"up":0,"err":-2` | The LoRa chip is not found. The firmware tries both pin layouts (the module sitting *straight* under the C5, or shifted one place), retrying every second and then every 10 s, and the boot log says `LORA up after N tries, pin layout …` when it works. On USB type `LORA DIAG`: a good module answers `ReadRegister … 53 58 31 32 36` (the letters `SX126`) and its last line shows BUSY high for some of its 200 samples. If BUSY never goes high, check which silkscreen pin sits under which C5 pin (straight: DIO1 D1, RST D2, BUSY D3, NSS D4, RF_SW D5; shifted: see the table above), then the solder joints of NSS, BUSY, SCK, MISO, MOSI and the 3V3/GND pins. |
| LoRa was fine and now nothing is received, or `err -705` | The module's reset line is not reachable from the C5, so the radio chip only resets when it loses power. **Unplug the gate's USB cable and plug it back in.** |
| The page never loads on the phone | Join `tinytimer_breaking`, say *stay connected* if asked, and open `http://192.168.4.1` (not https). On Android keep the page open once so the phone treats the network as usable. |
| The phone shows "no internet" | Expected. The hotspot has no internet; it only serves the race. |
| The base page shows **No heartbeat** / **Not connected** | That page is reading the base over USB (computer server); on the base's own hotspot this chip is always connected. |
| No readings at all | Check the channel plan (the gate defaults to R1–R8), that the quad's VTX is on, and run *Measure noise* / *Measure peak*. |
| A pilot is counted when another one flies | Cross-talk between seats. The passes table on `/base` has an **Other seat** column that shows which other pilot was strongest at that crossing. Raise that pilot's enter threshold above the leakage, or move a pilot to another channel. |
| The base never hears the gate after flashing | Both must run this firmware (the same LoRa protocol version), be on the same **region**, and be on the same network: a gate paired to another base ignores this one. On `/base` the Pairing card counts packets heard from another network; if that grows, the gate is paired elsewhere. Pair again (see [Pairing](#pairing-a-gate-and-a-base)). |
| Pairing says "No gate answered" | The gate is off, on the other region, or already paired. Unpair it from its old base, or press **Accept pairing** on its own page over USB, then pair again. |
| **Every** receiver shows **not answering**, and `NODES SCAN` says `"sda":0` | Something holds the data line low. The firmware frees a stuck bus by itself within a few seconds (the master clocks the line free, and each receiver restarts its I2C side after 3 s of silence): `GATE?` shows how often in `"bus":{"recoveries":n}`, and every board's `ROLE?` / `GATE?` says why it last restarted in `"reset"`. If SDA stays `0`, unplug the receivers at the hub one at a time until it comes back: the last one out is miswired (SDA on GND or on the wrong pin), not getting 5 V, or sits in a bad hub port (try another port). As a last resort unplug the master's USB for a few seconds so every board restarts together. |
| The gate takes several seconds to show its LoRa link after power-up | Normal with receivers: at boot the master waits up to 8 s for them to answer (`GATE?` shows the wait in `"bus":{"boot_wait_ms":…}`), then starts LoRa. |
| A receiver shows **not answering** | On the gate's page (gate on USB) type `NODES SCAN` in the terminal: it lists every address that answers (receiver *n* answers at `0x1m` with *m* = *n* − 1, e.g. receiver 2 at `0x11`) and whether SDA and SCL idle high. `NODES LINES` checks each wire by timing how fast it rises after the master lets go: a few µs means a powered board's pull-up is on it, `-1` means nothing is (the unused D5 is measured too, as a control that should read `-1`). Both wires fast but nothing answering: check each receiver has SDA on **D7** and SCL on **D6** (or was set up with `ROLE RECEIVER <n> SWAP`), and its role with `ROLE?` on USB, which also says whether its I2C side started and how many polls it has seen. `NODES SWAP` swaps the gate's SDA and SCL in case the cable is wired the other way round. |
| Laps are missing | A pass lost over LoRa is retransmitted until acknowledged; check the link on `/base` (RSSI, SNR, "repeats", "dropped"). |
| The upload fails or the board will not appear | See [Flashing](#flashing): use a data cable, try another port, and use the BOOT/reset sequence. |
| Serial terminal shows nothing from the C5 | Its USB port is silent unless the host raises DTR; open it with DTR high. |

---

## Project layout

| Path | What |
|---|---|
| `common/lap_link.h` | LoRa wire format shared by gate and base |
| `common/node_wire.h` | I2C wire format between the gate (master) and its receivers |
| `gate/` | ESP-IDF/PlatformIO firmware for the C5 (GPL-3.0, derived from [Widscan58](https://github.com/CapnBry/widscan58)) |
| `gate/src/gate/` | pilot seats and pass detection (`gate.c`), USB events (`gate_io.c`), LoRa (`lora_link.cpp`), pins (`board_pins.h`) |
| `base/` | Arduino/PlatformIO firmware for the XIAO S3: LoRa (`src/main.cpp`), race engine and REST (`src/app.cpp`), hotspot, captive portal and pages (`src/web.cpp`); `embed_web.py` packs `web/` into the firmware at build |
| `server/lapserver.py` | the same engine and API on a computer, for the gate's USB debug path |
| `web/` | the pages (shared by the base and the computer server) |
| `case/` | the printed gate case: `gate_case.py` makes the STLs in `case/out/`, `case/README.md` has the measurements |
| `docs/images/` | photos and diagrams used in this README |
| `docs/upstream/` | Widscan58's own notes (RF details, gain, flashing quirks) |
| `gate/src/node/` | receivers: the protocol logic (`node_proto.c`) and the I2C master/slave glue (`node_link.c`) |
| `tests/lap_filter_test.c` | host test behind the EMA-filter default |
| `tests/cal_test.c` | host test of the fly-by detection and the receiver trims |
| `tests/node_proto_test.c` | host test of the receiver protocol over a lossy simulated bus |

LoRa radio settings: 868.1 MHz / BW 250 kHz (EU) or 915.0 MHz / BW 500 kHz (US), SF7, CR 4/5, sync word 0x12,
14 dBm. Every frame starts with the network byte (0 = open network); see `common/lap_link.h`. Passes are retransmitted until
acknowledged (up to 12 tries, 3 per packet) and deduplicated by `(gate, pilot, count, gate time)`.

## Credits and license

- The receiver comes from [**Widscan58** by CapnBry](https://github.com/CapnBry/widscan58) (which builds on
  esp-sdr): turning the ESP32-C5's WiFi PHY into a multi-channel software-defined receiver. This project is a fork
  of that firmware, so it is **GPL-3.0** (see `LICENSE`).
- The race page's rules and call-out logic come from the **Chorus32-LapTimerBreakingCarbon** race page.
- The Breaking Carbon logo is Breaking Carbon's.
- Radio driver: [RadioLib](https://github.com/jgromes/RadioLib). Web server on the base:
  [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer).

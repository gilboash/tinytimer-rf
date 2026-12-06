# tinytimer

<img src="web/breaking_carbon.jpg" alt="Breaking Carbon" height="80">

**Analog FPV lap timing for up to 8 pilots, on two coin-sized boards.**
A tiny gate listens to the pilots' 5.8 GHz video channels, a tiny base station receives the laps
over LoRa and turns itself into a WiFi hotspot, and any phone that joins gets the race page. No laptop,
no wiring to the track.

<p>
  <img src="docs/images/race-page.png" alt="The race page on a phone" height="520">
  &nbsp;&nbsp;
  <img src="docs/images/cases.jpg" alt="The gate and the base in their printed cases" height="520">
</p>

*Left: the race page on a phone (demo data). Right: the gate and the base in their 3D-printed cases.*

- [How it works](#how-it-works)
- [What you need](#what-you-need) · [Parts](#parts) · [Tools](#tools) · [Software](#software)
- [Assembly](#assembly) · [The gate](#the-gate) · [The base](#the-base) · [Antennas](#antennas-read-this-first)
- [Flashing](#flashing)
- [First run](#first-run)
- [Using it](#using-it) · [Race logic](#race-logic) · [Levels and thresholds](#levels-and-thresholds) · [Where settings live](#where-settings-live)
- [Troubleshooting](#troubleshooting)
- [Project layout](#project-layout) · [Credits and license](#credits-and-license)

---

## How it works

<img src="docs/images/architecture.svg" alt="System overview: gate, LoRa, base, WiFi, phones" width="100%">

| Piece | What it does |
|---|---|
| **Gate** (XIAO ESP32-C5 + Wio-SX1262) | Uses the C5's WiFi radio as a software-defined receiver to measure up to 8 video channels at once. Detects each quad crossing, stamps it with its own clock, and sends it over LoRa. Keeps the pilot names, channels, thresholds and race options in its own flash. Needs only 5 V (a power bank). |
| **Base** (XIAO ESP32-S3 + Wio-SX1262) | Receives and acknowledges the gate's packets, runs the race (laps, hole shot, standings), and serves the web pages from its flash over its own open WiFi network **`tinytimer_breaking`**. A captive portal opens the page when a phone joins. |
| **Phones** | Join the hotspot and use the race page. Voice call-outs, lap beeps and the round history run in the phone's browser. |
| **Computer** (optional) | `server/lapserver.py` reads the gate and the base over USB and serves the same pages plus a live signal graph, for tuning and debugging. |

Lap times are exact: the difference of two stamps from the gate's own clock, so radio delay never touches them.

---

## What you need

### Parts

For one gate and one base:

| Qty | Part | Used for | Notes |
|---:|---|---|---|
| 1 | **Seeed Studio XIAO ESP32-C5** | gate | The 5 GHz capable one. It has **B** (boot) and **R** (reset) buttons and a USB-C port. |
| 1 | **Seeed Wio-SX1262 for XIAO** (LoRa module, V1.0), the model to use for the gate. Listed as *"Seeed Wio-SX1262 for XIAO Series (XIAO NRF52840 / XIAO ESP32S3) 868MHz LoRa Module 915MHz, Semtech SX1262 chip 862-930MHz"* | gate | The loose module with a pin row on each side underneath and a socket row on top for the C5 to plug into (see the photos and [the straight stack](#the-gate)). It came with an S3 kit originally, but it is the same board and works with the C5. 868 MHz / 915 MHz versions exist; the firmware runs 868.1 MHz (EU) or 915 MHz (US), chosen on the pages. About US $9 from AliExpress (price seen 2026-12-06; the listing was sold out that day, so look for the same name from Seeed or another shop). |
| 1 | **Seeed XIAO ESP32-S3 with Wio-SX1262** (the kit) | base | The kit includes the S3 and its LoRa module as a matched pair. |
| 2 | **860–930 MHz antenna with U.FL lead** | one per LoRa module | The small flexible Seeed antenna ("A-03") that ships with the modules is what the photos show. |
| 2 | **1×7 pin headers, 2.54 mm** | stacking the gate's two boards | Two strips for the gate stack (see photos). |
| 2 | **USB-C data cables** | flashing, powering | Must be data cables, not charge-only. |
| 1 | **USB power for the gate**: a **21700 battery power-bank case** (the red one in the photo below, with a built-in USB-C lead and a charge display) or any 5 V power bank | powering the gate away from a computer | A 21700 cell in a power-bank case gives many hours; the gate draws well under 1 W. |
| 2 | **Enclosure** (optional) | one for the gate, one for the base | **3D-printable case: [thing:7431467 on Thingiverse](https://www.thingiverse.com/thing:7431467).** The photo below shows the printed cases with the USB-C port open at the bottom and the antenna leaving through the top. Any case works that keeps the antenna outside metal and USB-C reachable. |
| – | A phone with WiFi | race page | Any modern phone. |

> **Region.** The LoRa link runs on **EU 868.1 MHz** (SRD band, 1 % duty cycle: the firmware stays well under
> it) out of the box, or **US 915 MHz** (500 kHz wide). Switch on the pages, see [Region](#region). Check your
> local rules.

### Tools

Soldering iron and solder (the gate needs ~14 joints), flux, tweezers, flush cutters, a multimeter with a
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

### Antennas: read this first

**Never power a LoRa module without its antenna attached.** Transmitting into an open U.FL connector can
damage the radio. Press the antenna's U.FL plug straight down onto the module's U.FL socket until it clicks,
then stick the flat antenna somewhere clear of metal and away from the board. Do this before the first power-up.

### The gate

The gate is the XIAO ESP32-C5 with the Wio-SX1262 soldered underneath it. The two boards use the same pin
positions, so the pins simply connect straight through.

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

<img src="docs/images/packaged-units.jpg" alt="The gate and the base in their cases, with the 21700 battery power bank" width="80%">

*The gate and the base in their 3D-printed cases ([Thingiverse](https://www.thingiverse.com/thing:7431467)), labelled, with the flat LoRa antenna leaving through the top of each. Below
them, the 21700 battery power-bank case that powers the gate at the track (its USB-C lead plugs straight into the
gate's USB-C port). The base can run from any USB power source; a second power bank works as well.*

Mount the gate where the quads pass, with its antenna clear of metal and carbon. The base can sit anywhere within
LoRa range (hundreds of metres in the open), with your phones within WiFi range of it.

---

## Flashing

You flash each board once over USB-C; after that all settings go over the air.

Plug **one board at a time** so you know which port is which. The ports show up as:

| OS | Looks like |
|---|---|
| macOS | `/dev/cu.usbmodem…` |
| Linux | `/dev/ttyACM…` |
| Windows | `COM…` |

**Gate** (XIAO ESP32-C5):

```sh
cd gate
../.venv/bin/pio run -e esp32c5 -t upload --upload-port /dev/cu.usbmodemXXXX
```

**Base** (XIAO ESP32-S3):

```sh
cd base
../.venv/bin/pio run -e base -t upload --upload-port /dev/cu.usbmodemYYYY
```

The base build also packs the web pages from `web/` into the firmware, so rebuild and reflash the base after
changing anything in `web/`.

The first build downloads the toolchain and takes a few minutes; later builds take seconds.

**If the upload cannot connect (put the board in download mode):**

- **C5 (gate):** hold **B**, tap **R**, release **B**, then run the upload again. The C5 sometimes leaves download
  mode after a failed attempt; if it will not come back, see the flashing notes in
  [`docs/upstream/widscan58-CLAUDE.md`](docs/upstream/widscan58-CLAUDE.md).
- **S3 (base):** unplug it, hold its **BOOT** button, plug it in, release.

**Check each board.** Easiest is the computer-side server, which finds both boards by what they answer:

```sh
.venv/bin/python server/lapserver.py       # then open http://localhost:8421/gate and /base
```

On the gate page type `LORA?` in the terminal. A good gate answers with `"up":1,"err":0`. If it says `"up":0`
the radio is not talking, see [Troubleshooting](#troubleshooting).

---

## First run

1. Power the **gate** (power bank or USB) and the **base**.
2. On a phone join the WiFi network **`tinytimer_breaking`** (no password). The race page should pop up by itself
   (a "sign in to network" page). If it does not, open **http://192.168.4.1**. If the phone asks, choose to stay
   connected although there is no internet. On an iPhone the pop-up is a limited window: use *Open in Safari* for a
   real race (sound and screen-lock need it).
3. The first status packet from the gate arrives within 15 seconds; the page shows the gate's pilots and settings.
4. **Race page:** tick the pilots who are flying, type their names (they are saved in the gate), pick their channels.
5. Press **Start** and fly. Each pass is beeped and called out, and appears in the standings and lap table.
6. If a pilot reads too eagerly or not at all, open the **Base station** page and calibrate (below).

A freshly flashed gate and base talk to each other straight away on the **open network**. That is fine with one
set at the field. To keep two sets apart, or before you hand a set to someone else, **pair** them (next section).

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

## More receivers (optional)

One C5 scans every pilot's channel in turn, visiting each about 50 times a second. You can add **1 to 4 more
XIAO ESP32-C5s**: each scans only the pilots you give it, so each pilot is sampled more often.

The pages call every C5 that scans pilots a **receiver**. **Receiver 1 is the gate itself**: it keeps the LoRa
link, all settings and the pass logic, scans its own pilots and polls the others over a shared **I2C bus** (a
STEMMA QT / Qwiic hub). The extra C5s are **receivers 2 to 5**. The base, the race page and pairing work as before;
to them it is still one gate with 8 pilots.

> **New.** Tested on the bench with the gate and one extra receiver (bus, live levels, settings over LoRa).

### Extra parts

| Qty | Part | Notes |
|---:|---|---|
| 1–4 | **Seeed Studio XIAO ESP32-C5** with its 5.8 GHz antenna | one per extra receiver, nothing soldered to it except the cable |
| 1 | **STEMMA QT / Qwiic 5-port hub** (e.g. Adafruit 5625; the AliExpress *"5-Port Passive Hub Board with JST SH 1 Connector, Qwiic / Stemma QT"* at about US $4 is the same design) | all five ports are wired in parallel; 25.6 × 17.8 mm with a mounting hole in each corner, which the [case](case/README.md) uses |
| 1 per board (4 for the gate and 3 receivers) | **JST-SH 1.0 mm 4-pin cable**, 28 AWG, 10 cm (e.g. *"10PCS spacing 1.0mm wire cable connector SH1.0 JST 2/3/4/5/6/7/8/9/10 pin, double connect terminal plug"*, choose **4P, 10 CM**, about US $1.2 for 10) | a plug on each end: plug one end into the hub, cut the other off and solder the four wires to the board |
| 1 | **Power bank, 5 V, 2 A or more** | powers the gate, which feeds the other receivers |

### Wiring

<img src="docs/images/receivers-wiring.svg" alt="The gate (receiver 1) and up to four more receivers on a STEMMA QT hub: GND, 5 V, SDA and SCL to every board" width="100%">

| Hub wire | Every board (the gate and each extra receiver) |
|---|---|
| GND | GND |
| VIN (red), carrying **5 V** | **5V** pin |
| SDA | **D7** |
| SCL | **D6** |

- **One power source.** The power bank (or a computer) plugs into the **gate's USB-C only**; the gate's 5V pin
  feeds every receiver through the red wire. **Never connect USB to an extra receiver while its hub cable is
  attached** (unplug the cable at the hub first), and never power the gate and the receivers from separate USB
  supplies at the same time: two supplies would fight over one 5 V line.
- **The red wire is 5 V here**, not the 3.3 V that STEMMA QT normally carries. Don't plug a regular STEMMA QT
  sensor into this hub.
- **No resistors needed.** Every board turns on its own I2C pull-ups. With long cables or bus errors add one
  4.7 kΩ from SDA to 3V3 and one from SCL to 3V3, on the gate only.
- **Cable colours vary.** Solder the same colour to the same pin on every board, and match the colours to the hub's
  printed GND / VIN / SDA / SCL labels with a meter.
- **Every board uses the same two pins**, SDA on D7 and SCL on D6. On the gate D6 is on the left row under the
  LoRa module (unused by it) and D7 on the right row. A receiver wired the other way round (SDA on D6) still works
  if you set it up with `ROLE RECEIVER <n> SWAP`.
- Keep the bus short (well under 50 cm) and the 5.8 GHz antennas a few cm apart.

### Setting up

1. **Flash every extra C5 with the gate firmware before it goes on the hub**, exactly like the gate (see
   [Flashing](#flashing)), with its hub cable unplugged. The same goes for any later reflash: unplug its cable at
   the hub first, both so that two supplies never drive the 5 V line and so that a board restarting mid-transfer
   can't hold the bus.
2. **Give each one its receiver number** while it is still on USB: run `server/lapserver.py`, open
   `http://localhost:8421/gate`, and in **This board's role** pick **Receiver 2** (then 3, 4, 5 for the next
   boards) and press **Set role and restart** (terminal: `ROLE RECEIVER 2`). The number is kept in its flash. The
   gate itself stays **Receiver 1**, the default.
3. Unplug the receivers from USB and wire everything to the hub as above. Then **power the whole set off and on
   once** (unplug the gate's USB for a few seconds), so every board starts together with the bus idle.
4. **The Receivers card** on the **Base station** page (and on the gate's own page) lists every connected receiver:
   whether it answers, which pilots it scans and their live level (start **Live levels** on the base page to see it
   move), with a **Test pass** button per pilot. A test pass starts on that receiver and travels through the gate
   and LoRa to the page, which shows how long it took; that checks each receiver on its own.
5. **Choose who scans which pilot** in the **Receiver** column of the pilots table. It offers only receivers that
   are connected. The gate sends each receiver its channels and thresholds; a receiver with no pilots just idles.
   For example with two extra receivers: pilots 1–2 on Receiver 1 (the gate), 3–5 on Receiver 2, 6–8 on Receiver 3.

Thresholds, calibration, live levels and pass detection work the same for every pilot whichever receiver scans it.
A pass a receiver detects reaches the base within about 50 ms of one the gate detects itself.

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
and a **Gate has** column that says whether the gate agrees with what you set, **calibration** (*Measure noise* with
the quads off, *Measure peak* with a quad held in the gate, *Fill suggested thresholds*, *Send all*), a **Live levels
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
is stamped in the middle of the peak. Defaults are enter 16 dB / exit 8 dB. Calibrate for the real setup: with the
quads off *Measure noise*, with a quad in the gate *Measure peak*, then *Fill suggested thresholds* sets them 60 % and
35 % of the way from noise to peak.

## Where settings live

In the **gate's flash**: pilot names (12 bytes each), channels, thresholds, target laps, countdown, the hole-shot
option and the minimum lap time, saved a couple of seconds after any change. The base and the computer server keep
only a cache and **adopt what the gate reports**. An edit is sent to the gate (USB if attached, else over LoRa,
retried until confirmed) and shielded for 20 s from a stale report. A gate powered on its own therefore comes back
as it was left, and every phone shows the same thing. Still per phone: round history, callout language and voice,
beep, screen-awake.

The **LoRa network and region** are kept by each board on its own (the gate in its flash, the base in its flash),
set by pairing; see [Pairing](#pairing-a-gate-and-a-base).

---

## Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Gate `LORA?` shows `"up":0,"err":-2` | The LoRa chip is not answering: check the solder joints of NSS, BUSY, SCK, MISO, MOSI and the 3V3/GND pins, and that the module is not shifted by one pin. |
| LoRa was fine and now nothing is received, or `err -705` | The module's reset line is not reachable from the C5, so the radio chip only resets when it loses power. **Unplug the gate's USB cable and plug it back in.** |
| The page never loads on the phone | Join `tinytimer_breaking`, say *stay connected* if asked, and open `http://192.168.4.1` (not https). On Android keep the page open once so the phone treats the network as usable. |
| The phone shows "no internet" | Expected. The hotspot has no internet; it only serves the race. |
| The base page shows **No heartbeat** / **Not connected** | That page is reading the base over USB (computer server); on the base's own hotspot this chip is always connected. |
| No readings at all | Check the channel plan (the gate defaults to R1–R8), that the quad's VTX is on, and run *Measure noise* / *Measure peak*. |
| A pilot is counted when another one flies | Cross-talk between seats. The passes table on `/base` has an **Other seat** column that shows which other pilot was strongest at that crossing. Raise that pilot's enter threshold above the leakage, or move a pilot to another channel. |
| The base never hears the gate after flashing | Both must run this firmware (the same LoRa protocol version), be on the same **region**, and be on the same network: a gate paired to another base ignores this one. On `/base` the Pairing card counts packets heard from another network; if that grows, the gate is paired elsewhere. Pair again (see [Pairing](#pairing-a-gate-and-a-base)). |
| Pairing says "No gate answered" | The gate is off, on the other region, or already paired. Unpair it from its old base, or press **Accept pairing** on its own page over USB, then pair again. |
| **Every** receiver shows **not answering**, and `NODES SCAN` says `"sda":0` | Something holds the data line low: usually a receiver that restarted (flashed, reset or plugged in) in the middle of a transfer and is still waiting for it to finish. Unplug the gate's USB for a few seconds and plug it back in; that restarts every board on the hub together. If SDA is still `0`, unplug the receivers at the hub one at a time until it comes back: the last one out is miswired (SDA on GND or on the wrong pin) or not getting 5 V. |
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
| `docs/images/` | photos and diagrams used in this README |
| `docs/upstream/` | Widscan58's own notes (RF details, gain, flashing quirks) |
| `gate/src/node/` | receivers: the protocol logic (`node_proto.c`) and the I2C master/slave glue (`node_link.c`) |
| `tests/lap_filter_test.c` | host test behind the EMA-filter default |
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

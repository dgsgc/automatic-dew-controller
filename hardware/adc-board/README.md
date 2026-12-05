# ADC board (Automatic Dew Controller, v0.3, not yet ordered)

One board in place of the hand-wired boxes: 12 V in, the 5 V buck, the ESP32-C3, two strap outputs and the
sensor socket, all on a 64 × 56 mm two-layer board that JLCPCB can make and assemble.

![The board from above](images/top.png)

**Status (4 Dec 2026): designed and quoted, order on hold.** KiCad's design-rule check passes (0 errors,
0 unconnected), and every pad's connection is checked against the parts list by script (`scripts/check.py`).
JLCPCB quoted Standard assembly, everything fitted: 5 boards £89, 20 boards £165 (about £5 a board after the
fixed setup, stencil and feeder fees), before shipping and VAT. On hold while a removable, solder-free sensor
probe is found for a commercial version (ready-made probes with 2.5 mm plugs are the older AM2301 type; options
are an SHT probe made to order, a small JLCPCB-assembled SHT40 probe board, or the AM2301). The sensor socket may
change before ordering. Order a few, test one on the bench (below) before trusting it on a rig.

## What's on it

| Part | What it does |
|---|---|
| J1, 5.5 × 2.1 mm jack | 12 V in (centre +) |
| F1, 4 A resettable fuse | Trips on a short; resets when cool |
| Q1, P-channel MOSFET | Reverse-polarity protection: a reversed plug does nothing |
| U2, LMR51430 buck | 12 V to 5.1 V, 3 A (TI's datasheet values: 6.8 µH, 2 × 22 µF) |
| D1, D2, U3 | The ESP32 runs from the buck or from USB, then a 3.3 V regulator |
| U1, ESP32-C3-WROOM-02 | Same chip as the Super Mini, with a proper antenna (hangs over the top edge) |
| J5, USB-C | Programming and serial log; powers the ESP32 only, never the straps |
| J2, J3 | Strap outputs CH1 and CH2. Centre = strap supply, sleeve = switched by the MOSFET |
| Q2, Q3, AO3400A | Low-side MOSFETs, driven straight from the ESP32 (same as the LR7843 modules) |
| D3, D4 | Catch diodes across each strap |
| D6, D7 | Red LED per channel, lit while that channel's output is on (dim, for night use) |
| J6, 4-pin JST-XH | Sensor cable: 1 3V3, 2 GND, 3 SCL, 4 SDA (SHT31 or SHT40, with 4.7k pull-ups on the board) |
| J7, J8, 2-pin JST-PH | Optional strap thermistors for CH1 and CH2 (10k NTC; 10k to ground on the board) |
| R24, R25, C15 | Input voltage sense: 75k/10k divider and filter to GPIO 1 (12 V reads 1.4 V; up to about 25 V) |
| SW1, SW2 | RESET and BOOT (hold BOOT, tap RESET for USB download mode if ever needed) |

## Two models, one board: the strap link

The straps' supply (the jacks' centre pins) comes through **one** 0 Ω link:

| Model | Fit | Strap supply | Limit |
|---|---|---|---|
| 12 V straps (RC6 style) | **R20** | 12 V input, after the fuse | 4 A in all (the fuse) |
| 5 V straps (USB straps, 102ED style) | **R21** | The 5.1 V buck | 3 A in all: about one and a half 10 W straps |

Never fit both: that would join 12 V to the buck's output. The JLCPCB files come in a 12 V set and a 5 V set,
which differ only in which link is fitted. A board can be changed later by moving the link (2512 size, easy to
solder) or bridging its pads with solder and wire.

A 5 V strap plugged into a 12 V board gets five times its power: label the boxes, or use the 5 V model only on
rigs with 5 V straps.

## Pins

The Super Mini's pins, except CH2, which moves to GPIO 6 so GPIO 1 (an ADC pin) can read the input voltage.

| Signal | GPIO |
|---|---|
| CH1, CH2 | 0, 6 |
| Input voltage | 1 |
| Probe CH1, CH2 | 3, 4 |
| Sensor SDA, SCL | 8, 9 (9 is also BOOT) |
| USB D−, D+ | 18, 19 |

Build firmware 2.7.0 or later with `BOARD=pcb` (adds `-DDEW_PCB`: the PCB's pin map, the voltage reading, and the
module's WiFi at full power); the default two channels match the board. A Super Mini build would drive CH2 on the wrong pin.


```bash
BOARD=pcb tools/ota_upload.sh dew-newbox.local
```

The first upload goes over USB-C (no 12 V needed for that).

## Ordering (JLCPCB)

Files in [fab/](fab/):

| File | What it is |
|---|---|
| `adc-board-gerbers.zip` | Gerbers and drill files: 2 layers, 64 × 56 mm, 1.6 mm, any colour |
| `jlcpcb/adc-board-12v-full-bom.csv`, `…-cpl.csv` | Everything fitted, 12 V model (Standard assembly) |
| `jlcpcb/adc-board-5v-full-bom.csv`, `…-cpl.csv` | Everything fitted, 5 V model |
| `jlcpcb/adc-board-12v-bom.csv`, `…-cpl.csv` (and `5v`) | Surface-mount parts only: you solder the jacks and JST sockets (Economic) |

Options: 2 layers, 1.6 mm, 1 oz copper, HASL lead-free, minimum track/space 0.2/0.15 mm, minimum hole 0.3 mm.

**Check every part in JLCPCB's placement preview before paying.** The placement file uses each part's body
centre and KiCad's rotations, with corrections measured in JLCPCB's 2D preview on 4 Dec (in `scripts/check.py`):
the barrel jacks (3.3 mm towards the back, 2.4 mm towards pin 3), the ESP32 module (3.1 mm away from the
antenna), the USB-C socket (1.45 mm in from the edge) and the JST sockets (placed on their pin centre, as
JLCPCB's models are). The jacks and the ESP32 were confirmed lined up; **the USB-C and JST sockets still need
checking** in the preview (USB pins centred on their pads in the top view; each JST pin in the middle of its
hole in the bottom view). In particular:

- diodes D1–D4 and the LEDs: the cathode band/mark must match the board's silkscreen;
- Q1–Q3 and U2, U3: pin 1 where the silkscreen dot is;
- U1: the antenna end hangs off the **top** edge; the module's pads line up with the two rows on the board;
- the USB-C socket opens at the top edge, the jacks at the left and bottom edges.

Prices and stock change daily: check every part is in stock.

| Part | LCSC | Class |
|---|---|---|
| ESP32-C3-WROOM-02-N4 | C2934560 | Extended |
| LMR51430XDDCR buck | C5185863 | Extended |
| FNR8040S6R8MT 6.8 µH | C168125 | Extended |
| JMTP4407A P-FET | C7527416 | Extended |
| AO3400A ×2 | C20917 | Basic |
| ME6211C33M5G-N | C82942 | Extended |
| BSMD2920-400-24V fuse | C960036 | Extended |
| B5819W ×4 | C8598 | Basic |
| 0 Ω 2512 link | C46961764 | Extended |
| TYPE-C-31-M-12 | C165948 | Extended |
| DC-005-5A-2.0 jack ×3 | C381116 | Extended |
| B4B-XH-A, B2B-PH-K-S | C144395, C131337 | Extended |
| Resistors, capacitors, LEDs, buttons | see the BOM | Basic |

The DC-005 jacks use KiCad's generic `BarrelJack_Horizontal` footprint (pins 6 mm and 4.7 mm apart). Check the
pin layout on C381116's drawing before ordering; any jack that fits a 5.5 × 2.1 mm plug and this footprint will do.

## First test on the bench

1. Before fitting anything: meter for a short between 12 V and ground at J1.
2. USB only: the power LED lights, the board shows up as a USB serial port; upload the firmware.
3. 12 V from a current-limited supply (0.5 A), no straps: 5.1 V at C6, 3.3 V at C9, under 100 mA drawn. The page
   footer's input voltage should match a meter at J1 to within about 0.2 V.
4. Reverse the 12 V: nothing happens, no current.
5. Plug in a strap per channel, use the page's 100% buttons: the channel LED lights and the strap warms.

## Files

- `adc-board.kicad_pcb`: the KiCad 10 board. There's no KiCad schematic: the circuit is in
  [`scripts/parts.py`](scripts/parts.py), one line per part with its pad connections.
- `scripts/`: how it was made. `make.sh` runs them all: `build.py` places the parts and draws the power tracks,
  `route.py` routes the rest (numpy/scipy), `finish.py` adds ground fills and labels, `check.py` checks every
  connection and writes the JLCPCB files.

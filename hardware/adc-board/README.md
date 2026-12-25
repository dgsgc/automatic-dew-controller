# ADC board (Automatic Dew Controller, v0.3, not yet ordered)

One board in place of the hand-wired boxes: 12 V in, the 5 V buck, the ESP32-C3, two strap outputs and the
sensor socket, all on a 64 × 56 mm two-layer board that JLCPCB can make and assemble.

![The board from above](images/top.png)

**Status: a design only, never made. Not tested.** KiCad's design-rule check passes (0 errors, 0 unconnected), and
every pad's connection is checked against the parts list by script (`scripts/check.py`). It's on hold while a
removable, solder-free sensor probe is found, so the sensor socket may change. There are no ready-to-order files
here: some parts' rotations still need correcting for JLCPCB.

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

Never fit both: that would join 12 V to the buck's output. The two models differ only in which link
is fitted. A board can be changed later by moving the link (2512 size, easy to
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

## Main parts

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
| Resistors, capacitors, LEDs, buttons | see `scripts/parts.py` | Basic |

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
  connection. `make.sh` also writes order files to `fab/`, which isn't published: don't order from them without
  checking every part's position and rotation in JLCPCB's preview.

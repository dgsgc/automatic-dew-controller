# Automatic Dew Controller (ADC)

Dew heaters that only heat when dew is coming.

The ADC is a small DIY box for your telescope that runs one or two dew heater straps by itself. A humidity
sensor measures how close the air is to its dew point, and the box powers each strap just enough to stay
ahead of it: off on a dry night, a little as the air dampens, full power when dew is close. You check it and
change its settings from your phone, and N.I.N.A. sees it as a switch and a weather device over ASCOM Alpaca.

- **Project page:** https://astroimagingtools.com/automatic-dew-controller/
- **Build guide, with the parts list, wiring sheets and the firmware installer:**
  https://astroimagingtools.com/automatic-dew-controller/build/

It's part of [Astro imaging tools](https://astroimagingtools.com/): free tools for astrophotographers, each
doing one job.

## What it does

- **Works out the dew point** from an SHT31 (or BME280) sensor, and heats each strap in proportion to how
  close the air is to it. A trickle setting keeps a little heat on when the air is humid.
- **One or two straps,** 12V or USB (5V), each with its own maximum power. A primary mirror can be capped
  low to avoid tube currents while a secondary or objective gets full power.
- **A phone page, no app:** readings, each strap's power, a quick manual override, every setting, and a red
  night view. On your home WiFi (two can be saved, such as house and garden), or on the box's own hotspot
  in the field, and back on the WiFi by itself when it's in range again. To watch several boxes
  together, with logging and warnings, Astro Rig Monitor is recommended.
- **N.I.N.A. and other ASCOM software** find it on the network with no driver (ASCOM Alpaca): a Switch for
  each strap and an ObservingConditions device for temperature, humidity and dew point.
- **Safe when things go wrong:** straps stay off until the first good reading; if the sensor fails they run
  at a fixed fallback power, never off and never full. A wet SHT31 is dried with its own heater.
- **Installs from your browser:** plug the bare ESP32 into a computer, open the build guide in Chrome or
  Edge and install. The page sets the box's WiFi over the same cable, then you finish on your phone at
  the box's address (or join the box's own WiFi, and its setup page opens by itself).

## Build one

Everything you need is on the [build guide page](https://astroimagingtools.com/automatic-dew-controller/build/):
choose one or two straps, 12V or USB and your ESP32 chip, and it gives you the parts list, a numbered
wiring sheet with a checklist, and the firmware installer.

The same material as text: [build guide](docs/guide/build-guide.md) and [user guide](docs/guide/user-guide.md).

> ⚠️ **Never connect the ESP32 to USB while the box has 12V on.** Unplug the 12V and the straps first: with
> a USB strap still plugged in, your computer could end up powering it. Install the firmware
> on the bare ESP32 before wiring it in. The straps draw several amps: use a fused supply and 20 AWG wire
> for the power and strap leads.

**Supported chips:** the original ESP32 (recommended: a DevKit with good WiFi), the ESP32-C3 (small and
cheap, weaker WiFi), the ESP32-S3 and the ESP32-S2. Any board with one of these chips, 4 MB of flash and
the pins brought out should work. Not supported: Seeed XIAO boards (their 5V pin is the USB supply),
the ESP32-C6, H2, CAM and ESP8266.

## What's in this repository

| Folder | What |
|---|---|
| `firmware/adc/` | The firmware (Arduino, ESP32 core 3.x): control, phone page, setup page, ASCOM Alpaca |
| `firmware/test/` | Tests for the dew maths and the box-to-box link that run on a computer |
| `docs/guide/` | The build guide web page with the installer, the wiring page, the release firmware, and the guides as text |
| `docs/home/` | The project page |
| `diagram/` | The script that draws every wiring sheet and checks each one |
| `enclosure/` | Printable cases for one strap and for two (STEP and STL), the scripts that make them and the 3D mockup |
| `hardware/adc-board/` | A custom PCB that replaces the hand wiring (designed, not yet made) |
| `tools/` | Release build, upload over WiFi, and site publishing scripts |

How the firmware works, its API and how to build and test it: [docs/development.md](docs/development.md).

## Building the firmware yourself

Most people should use the installer on the build guide page. To change the code:

1. Install the **Arduino IDE 2** and, in Boards Manager, **esp32 by Espressif** (3.x).
2. In Library Manager, install **Adafruit BME280** and **Adafruit Unified Sensor**.
3. Optional: copy `firmware/adc/secrets.example.h` to `secrets.h` to give a box WiFi details and passwords
   from the start. It's ignored by git: never commit it.
4. Open `firmware/adc/adc.ino` and choose the board: **ESP32 Dev Module** for an original ESP32,
   **ESP32C3 / ESP32S3 / ESP32S2 Dev Module** with **USB CDC On Boot: Enabled** for the others.
5. Upload with the 12V and the straps disconnected.

## Status

Built and in use on two scopes (a 12V two-strap box and a USB one-strap box). They run on the
original ESP32 and the ESP32-C3. The S3 and S2 install and set up fully (press the RESET button once after
installing). Not tested: an S3 or S2 with a sensor and straps, and the PCB, which is designed but not yet ordered.

## Licence

[MIT](LICENSE). The firmware and the pages also use other people's libraries, under their own licences:
see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Build at your own risk: you're wiring a 12V supply to heaters that draw several amps.

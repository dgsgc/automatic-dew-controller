# Development notes

How the ADC firmware works, its interfaces, and how to build, test and release it. For building and using
a box, see the [build guide](guide/build-guide.md) and [user guide](guide/user-guide.md).

## Firmware layout

| File | What |
|---|---|
| `firmware/adc/adc.ino` | Main sketch: pins per chip, sensor, control loop, outputs, WiFi, web server, settings |
| `firmware/adc/dew_logic.h` | Pure logic, no Arduino: dew/frost point, smoothing, per-channel duty, slow PWM, SHT31 decoding, sensor drying, strap probes |
| `firmware/adc/link_logic.h` | Pure logic for the master/remote link: packet format, signing, freshness |
| `firmware/adc/alpaca.ino` | ASCOM Alpaca: discovery and the Switch and ObservingConditions devices |
| `firmware/adc/improv.ino` | Serial commands from the install page (`ADCSET`, `ADCINFO`) and Improv WiFi over USB |
| `firmware/adc/web_page.h` | The phone page, served at `/` once set up |
| `firmware/adc/page_head.h` | The start of both pages: their look and shared helpers |
| `tools/page_preview.py` | Serves both pages on a computer with pretend readings, to work on them without a box |
| `firmware/adc/setup_page.h` | The first-time setup page, served at `/` until set up |
| `firmware/adc/secrets.example.h` | Optional build-time defaults (copy to `secrets.h`, which git ignores) |

The pure logic is tested on a computer:

```bash
c++ -std=c++17 -Wall -o /tmp/test_dew firmware/test/test_dew_logic.cpp && /tmp/test_dew
c++ -std=c++17 -Wall -o /tmp/test_link firmware/test/test_link_logic.cpp && /tmp/test_link
```

## Chips and pins

The firmware picks the pins for the chip it's built for. One to three strap channels (the **Channels in
use** setting, after a restart; most boxes use one or two).

| | Original ESP32 | ESP32-C3 | ESP32-S3 / S2 |
|---|---|---|---|
| Sensor SDA / SCL | 21 / 22 | 8 / 9 | 8 / 9 |
| Straps CH1 / CH2 / CH3 | 25 / 26 / 27 | 0 / 1 / 10 | 4 / 5 / 6 |
| Strap probes CH1 / CH2 / CH3 | 32 / 33 / 34 | 3 / 4 / none | 1 / 2 / 7 |
| WiFi transmit power | 19.5 dBm | 13 dBm (Super Mini antennas fail at full power) | 19.5 dBm |

The output pins are not boot pins and float low at start-up, so the straps stay off while the chip boots.
The CPU runs at 80 MHz: plenty for the job, and less warmth next to the sensor. The S2 stays at 240 MHz: its single
core at 80 MHz is too slow for the WiFi password handshake (it timed out every time on a LOLIN S2 Mini, 10 Dec 2026).

## Control

- **Sensor:** found at power-up or after a fault: an SHT31 (0x44 or 0x45) first, then a BME280 (0x76 or
  0x77). Read every 5 s. If an SHT31 reads 98%+ for 10 minutes, its heater runs for 30 s to dry it, then
  readings are ignored for 90 s while it cools (state DRYING; the straps keep their last power).
- **Per channel:** off above a set spread (air temperature minus dew point, default 7 °C), full below
  another (default 2 °C), linear between; capped at the channel's maximum; plus an optional trickle when
  the humidity is above a set level. A manual override (Off, 25, 50, 100%) resets to auto on restart.
- **Air temperature correction:** an offset for a sensor warmed by the box. The humidity is adjusted to
  match, so the dew point is unchanged and only the spread is corrected.
- **Strap probes (optional):** with a 10k NTC on the strap and **Strap probe fitted** ticked, the channel
  holds the strap a set margin above the dew point instead, with an overheat cut-out. A faulty probe falls
  back to air control. Unticked, the pin isn't read.
- **Outputs:** slow time-proportional switching on a 2 s cycle, channels offset so they don't switch on
  together. Off until the first good reading; after 3 bad readings in a row, a fixed fallback power
  (default 50%, capped at each channel's maximum).

## WiFi and setup

- The box joins the saved home WiFi. If there's none, or it isn't found within 20 s, it starts its own
  hotspot, **ADC-** and the box name (just the name if it already starts with "adc"; page at http://192.168.4.1), password `adc-setup` until changed.
- **Two networks (2.12.0):** a second WiFi can be saved (such as a garden or observatory network). With two
  saved, the box scans at boot and joins the stronger one it can see; if that fails it tries the other.
  The page lists the networks the box can see for either one.
- **WiFi lost (2.12.0):** after a short drop the WiFi rejoins by itself. If it's gone for 2 minutes the box
  tries the other saved network, then the same one, then starts its hotspot.
- **Back from the hotspot (2.12.0):** on the hotspot, every 3 minutes and only while nobody is joined to it,
  the box scans for its saved networks and rejoins one that's in range. After a failed join (such as a wrong
  password) it looks less often (up to every 30 minutes), so the hotspot stays up to fix it. Before 2.12.0 a
  box on its hotspot stayed there until restarted.
- **WiFi over USB (2.14.0):** the install page (`docs/guide/wifi-usb.js`) sets the WiFi with Improv serial
  (`improv.ino`). The box tries it: joined, it saves and restarts; wrong password, nothing is saved and it goes back
  to how it was; not in range, it's saved for later. The setup page then opens at the box's address and skips the WiFi step (2.14.0 wrongly skipped the whole setup page; fixed in 2.14.1).
- **First-time setup:** until setup is done, the hotspot is a captive portal. A DNS server answers every
  name with 192.168.4.1 and unknown addresses (the phones' "am I online?" checks) redirect there, so joining
  the hotspot on a phone opens the setup page. It asks for the box name, home WiFi (from a scan), a hotspot
  password (required while it's `adc-setup`), an update password, and what each strap is on; then it saves,
  and finishes. If the phone reached it over home WiFi, the page restarts the box itself, waits for it and shows **Open your box**. On the hotspot it shows the steps to reach the box's page, and the box restarts when **Finish** is tapped (or after 3 minutes). If the box can't join that WiFi, setup comes back on the hotspot saying so.
  **Set up again** on the phone page brings it back.
- Settings are saved on the board (Preferences): namespace `dew` for the box and strap settings, `net` for
  WiFi, passwords and whether setup is done. Passwords are never sent back by the page or API.
- **Updates over WiFi** (ArduinoOTA) are off until an update password is set. Once it's set, changing the
  network settings needs it too. The straps turn off during an update.

```bash
tools/ota_upload.sh adc-rc6.local                 # an original ESP32 box
BOARD=c3 tools/ota_upload.sh 192.168.4.1          # a C3 box, from its hotspot
```

`ota_upload.sh` reads the update password from `firmware/adc/secrets.h`. For a box set up with its own
update password, put `ASK=1` in front and type it.

## Finding boxes

Each box (2.12.0) adds `adc=<firmware>` to its mDNS `_http._tcp` entry, so a monitor can find boxes on the
network without a fixed list. To watch several boxes together, with logging and warnings, Astro Rig Monitor
is the recommended tool: it reads each box's `/api/status`. Otherwise each box has its own page.

## HTTP API

| Request | What |
|---|---|
| `GET /api/status` | Readings and each channel's power and mode (JSON). Read-only: fine for logging every 30 s or so |
| `GET`, `POST /api/settings` | Box and strap settings (form fields as on the page) |
| `POST /api/override` | `ch`, `pct` (−1 for auto) |
| `GET`, `POST /api/net` | Network settings (`ssid`, `pass`, `ssid2`, `pass2`, `ap`, `ota`, `link`, `cur`); passwords only as "set or not"; `on` is the network in use |
| `GET`, `POST /api/setup`, `GET /api/scan`, `POST /api/rerun` | The setup page |
| `POST /api/restart`, `GET /api/i2c` | Restart; list I2C addresses that answer |

## ASCOM Alpaca

The box answers Alpaca discovery (UDP 32227), so N.I.N.A. and other ASCOM software find it with no driver.
Two devices: a **Switch** (per channel a power switch, 0–100%, that overrides auto, and an auto switch; then
read-only air temperature, humidity and dew point) and **ObservingConditions** (temperature, humidity, dew
point, and pressure with a BME280). Changes over ASCOM behave like the page's buttons: not saved.

## Master and remote boxes

A box can share its air readings with others over ESP-NOW, so one sensor serves several rigs. It works but
is hidden on the page for now. Design and bench test: [wireless-master-remote.md](wireless-master-remote.md).

## The install page

The build guide page (`docs/guide/index.html`) asks a few questions (straps, 12V or USB, what each strap is
on, a box name), detects the chip with esptool-js, flashes the matching release with ESP Web Tools, then
sends the answers over the same USB cable as one line:

```
ADCSET name=adc-rc6&nch=2&c0name=Secondary&c0max=100...
```

The box answers `ADCSET OK {settings}` (including whether setup is done) and restarts if the name or
channel count changed. `ADCINFO` reads the settings without changing them. **Check my board** reads the
chip, flash size and USB type and says whether a board will work.

After `ADCSET OK` the page keeps the port open and listens for the box's log lines: `# Setup saved` once
the phone setup is saved, then `# WiFi connected: http://NAME.local or http://IP` once it has joined the home
WiFi, which ticks off the last step and shows a final panel. The port stays open because reopening it
resets an original ESP32 (DTR/RTS) mid-setup; on the C3, S3 and S2 the USB link drops when the box restarts,
so the page waits for it to come back and opens it again. After an install, an S3 (and an S2) may stay in flashing mode until its RESET button is pressed: the install tool's restart over USB doesn't always take. It gives up after 20 minutes, and stops listening
before any other step uses the port.

The page reuses a port picked earlier on the same page visit, so Chrome doesn't ask each time (Chrome's
permission covers the whole site, so a port allowed on another page isn't reused); **Choose another port** asks again. For that, the install button opens ESP Web
Tools' `ewt-install-dialog` itself, and its **Next** after an install is changed to **Done** to close it.

Installing from the page needs Chrome or Edge on a computer, and the page served from its own https
address (or localhost when testing).

## Releases and the site

```bash
tools/build_release.sh     # builds every chip without secrets.h into docs/guide/firmware/, with manifest.json
python3 diagram/make_guide_diagrams.py   # redraws and checks every wiring sheet in docs/guide/img/
tools/publish_site.sh      # maintainer: copies docs/home and docs/guide into the site repo
```

`build_release.sh` refuses to build if a value from `secrets.h` or a home folder path turns up in the sources
or the images.

**Built with (release 2.13.0):** Arduino ESP32 core (esp32 by Espressif) 3.3.2, Adafruit BME280 Library
2.3.0, Adafruit Unified Sensor 1.1.15 and Adafruit BusIO 1.17.4, through the arduino-cli 1.6.0 that comes
with the Arduino IDE. Install these versions to rebuild the same images. Update this line with each
release. Their licences: [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md).

## Roadmap

- Outdoor tests to settle the air temperature correction for a sensor beside the box (first night 11–12 Dec
  2026: both boxes kept their scopes dry down to −0.8 °C with the dew point 1.7 °C below the air; the
  boxes disagreed by about 1.5–2 °C on air temperature but agreed on dew point within 0.5 °C).
- The custom PCB ([hardware/adc-board/](../hardware/adc-board/README.md)).
- Possibly: a low-voltage cut-off for battery use.

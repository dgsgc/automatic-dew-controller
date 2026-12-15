# Third-party notices

The Automatic Dew Controller's own code, case files and PCB files are under the [MIT licence](LICENSE).
It also uses other people's work, listed here with their licences.

## In the firmware images

The release images in `docs/guide/firmware/`, which the build guide installs, are built with these and
contain parts of them.

| Software | Licence | Source |
|---|---|---|
| Arduino core for the ESP32 (esp32 by Espressif) | LGPL-2.1 or later | https://github.com/espressif/arduino-esp32 |
| ESP-IDF, the Espressif framework the core is built on, including Mbed TLS and lwIP | Apache-2.0 (most of it), with BSD and MIT parts | https://github.com/espressif/esp-idf |
| Adafruit BME280 Library | BSD | https://github.com/adafruit/Adafruit_BME280_Library |
| Adafruit Unified Sensor | Apache-2.0 | https://github.com/adafruit/Adafruit_Sensor |
| Adafruit BusIO (used by the BME280 library) | MIT | https://github.com/adafruit/Adafruit_BusIO |

The versions used for each release are listed in [docs/development.md](docs/development.md#releases-and-the-site).

**LGPL source:** the Arduino ESP32 core is under the LGPL. Its full source, for the version listed, is at the
link above. This repository has the firmware's own source and the script that builds the images
(`tools/build_release.sh`), so you can rebuild them yourself, with a changed copy of the core if you
like.

## Loaded by the web pages

The build guide and the case pages load these from public CDNs when you open them. They aren't stored
in this repository.

| Software | Licence | Used for |
|---|---|---|
| [ESP Web Tools](https://github.com/esphome/esp-web-tools) 10.5.2 | Apache-2.0 | Installing the firmware from the browser |
| [three.js](https://github.com/mrdoob/three.js) r147 | MIT | The 3D case views |

Each licence's full text is in the project linked above.

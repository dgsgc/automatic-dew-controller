# Build your own Automatic Dew Controller (ADC)

A small box on the telescope that switches one or two dew heater straps on and off by itself, by
measuring how close the air is to its dew point. You check it and change its settings from your phone.
It works with ordinary 12V straps and with USB (5V) straps.

This guide uses the parts that have been built and tested on two rigs (an RC6 with two 12V straps, and a
102ED refractor with a USB strap). Where a different part will very likely work, it says so. Where one
won't, it says that too.

**Using the box once it's built:** see the [user guide](user-guide.md).

---

## 1. How it works

Dew forms when a surface cools to the **dew point**: the temperature at which the air can't hold its
moisture. The box has a humidity and temperature sensor outside the case. From those two readings it works
out the dew point, and then the **spread**: air temperature minus dew point.

- A **big spread** (say 10 °C) means dry air: no heat needed.
- A **small spread** (2 °C or less) means dew is on its way: the straps get full power.
- In between, the power rises in a straight line as the spread closes.

With the default settings each strap is **off at 7 °C spread** or more and **full at 2 °C** or less. An
optional **trickle** (say 10% whenever humidity is over 50%) keeps the optics a little above the air
temperature all night, so they never cool to the dew point in the first place.

Each strap is switched by a MOSFET module, on and off over a 2-second cycle (50% means on for 1 s, off for
1 s). The strap's mass smooths this out. Each channel has its own maximum, so a gentle strap (such as an RC
or SCT primary, where too much heat causes tube currents) can be capped at, say, 40%.

**Safety behaviour, built in:**

- Straps stay off at power-up until the first good sensor reading.
- If the sensor fails, the straps run at a fixed **fallback** power (default 50%, never off and never
  full) so the optics stay clear.
- If the sensor gets soaked (98% for 10 minutes), the SHT31's built-in heater dries it out.
- Straps switch off while a firmware update runs.

---

## 2. Choose your version

Choose 1 channel for a single refractor or lens, 2 for a scope and its guide scope or an RC/SCT's secondary
and primary, and USB straps only for small scopes and lenses. The build guide web page gives the wiring sheet
and bill of materials for each version.

| | 1 channel | 2 channels |
|---|---|---|
| Typical use | One refractor objective, or a camera lens | RC/SCT secondary + primary, or main scope + guide scope |
| 12V straps | ✓ | ✓ |
| USB 5V straps | ✓ | ✓ (2 × 2 A from one 5 A buck) |
| Strap probes (optional) | ✓ | ✓ |

### Which ESP32

- **Recommended: an ESP32 DevKit** with the original ESP32 chip on an **ESP32-WROOM-32** module (4 MB),
  usually sold as "ESP32 DevKit V1" or "ESP32-DevKitC". The 38-pin board was tested; the 30-pin version has
  the same GPIO numbers and also works. Buy one with the headers already soldered. It has a proper antenna
  and big, labelled pins.
- **Alternative: an ESP32-C3 Super Mini**, if space is tight. Same firmware, but its antenna is poor: on the
  test rig it held WiFi at about −80 dBm from the house, which is usable but weak. Fine near the router, or
  if you don't need WiFi at the scope (the box works without it).
- **Also supported (installed and set up on bare boards, not yet built into a box):** ESP32-S3 boards
  (DevKitC-1, S3 Super Mini, Waveshare S3-Zero), and ESP32-S2 boards (LOLIN S2 Mini, Saola-1); press
  RESET once after installing,
  or any board with one of these chips and 4 MB of flash whose pins come out (see
  the pin table). Apart from the XIAO boards below, the brand doesn't matter: the chip sets the firmware and the GPIO numbers. The web page asks
  only for the chip, with tips for common boards.
- **Not supported:** Seeed XIAO boards (their 5V pin is the USB supply), ESP32-C6 boards (no gain
  for a dew box, and its firmware was nearest the space limit), ESP32-H2 boards (no WiFi),
  the ESP32-CAM (the camera uses the pins), ESP32-C2, C5 and P4 boards (no firmware yet), the ESP8266
  (NodeMCU, Wemos D1) and Arduino boards.
- **Not sure?** On the build guide web page, **Check my board** reads the chip over USB, says whether it
  will work, and for an unlisted board walks you through finding the pins it needs.

**12V or USB straps?** 12V straps give more heat for the same current and are the norm for larger scopes.
USB straps are fine for small refractors and lenses. Both are switched the same way. **Never power a USB
strap from a mini PC, ASIAIR or hub USB port:** those give 0.5–0.9 A, and a 2 A strap then barely warms
up. The box powers USB straps from its own 5 A supply.

---

## 3. Parts

### Every box

| Part | Qty | Notes |
|---|---|---|
| **ESP32 DevKit** (original ESP32, WROOM-32 module, 4 MB; recommended) or **ESP32-C3 Super Mini** | 1 | See "Which ESP32" above. Buy one with the headers already soldered if you can |
| **SHT31-D breakout** (I2C, 3.3 V) | 1 | Tested. Has a built-in heater the firmware uses to dry it. A **BME280** also works (not a BMP280: it has no humidity sensor). **Salt-test it before fitting** (section 7) and never clean either with IPA |
| **5V buck module**, fixed output, "12V/24V to 5V 5A", with screw terminals | 1 | Tested. Powers the ESP32 and any USB straps. **Check it reads 5.0–5.2 V before connecting anything.** For a box with only 12V straps, a small Mini-360 set to 5.0 V also works (the ESP32 draws about 0.25 A), but not for USB straps |
| **Panel DC jack**, 5.5 × 2.1 mm | 1 | Or a cable gland and a fixed lead. Match your power leads |
| **Wago 221 lever connectors** | 2–5 | One group for 12V, one for GND, one for 5V if you have USB straps. The wiring sheet for your version says which sizes (221-413 3-way, 221-415 5-way) and how many. Inside our printed cases the wiring is shorter, so two small ones are enough: see `enclosure/README.md` |
| **Hook-up wire** | | 20 AWG for 12V, GND and strap wires; 22–26 AWG (or Dupont jumpers) for the sensor and PWM wires |
| **Case** | 1 | One of ours (section 9) printed in PETG, or a small plastic project box. Not PLA: it softens on a black tube in the sun. Sensor outside the box, in a hood open at the bottom |
| Inline blade fuse | optional | Fit a 5 A one **unless** the 12V port you plug into is already fused, as on most power boxes |
| 470 µF 25 V capacitor | optional | Across 12V and GND, only if the ESP32 resets when straps switch. Neither test box needed one: the buck module already has 470 µF + 100 µF on its output |

### Per channel

| Part | Qty | Notes |
|---|---|---|
| **LR7843 MOSFET module**, optocoupled | 1 | Tested. Green terminals: PWM and GND (from the ESP32). Blue terminals: **+**, **LOAD**, **−**. Usually sold in packs of 4. Terminal names vary a little by seller: match them by job |
| **12V strap**, or a **USB strap** with a **USB-A female socket** (breakout or panel type) | 1 | A USB socket means the strap's plug stays as it is. For 12V straps, hardwire the lead through a cable gland (PG7 suits 3–6.5 mm cable) or fit an RCA or 2.1 mm socket |
| Cable gland PG7 | 1 | For a hardwired strap lead |

### Parts that look right but won't work

- **IRF520 MOSFET modules** (the common red/blue "IRF520 MOS driver"): the IRF520 needs about 10 V on its
  gate to switch fully on; a 3.3 V ESP32 pin leaves it half on and hot.
- **A BMP280** sensor: no humidity, so no dew point. It looks almost identical to a BME280.
- **Feeding an LR7843 module's + from 5V** (for a USB strap): the module drives its MOSFET from its own +
  terminal, so at 5 V the MOSFET only half switches on. On the test box this left 0.81 V across it at
  1.5 A: module and strap ran hot and the strap only got 3.9 V. **Module + always goes to 12V**, and the USB
  strap's + goes to 5V. The wiring diagrams show this.

### Should also work

- Other optocoupled MOSFET modules built on logic-level MOSFETs (for example AOD4184 or D4184 modules),
  as long as the module is happy with a 3.3 V input.
- SHT30 and SHT35 boards: same chip family and commands as the SHT31, so they should be found as an SHT31
  (the SHT30 is a little less accurate). The newer SHT40 family uses different commands and isn't
  supported yet.

---

## 4. Power budget

| Load | Current at 12V |
|---|---|
| ESP32 + sensor + modules | about 0.1–0.2 A |
| Each 12V strap | strap watts ÷ 12 (a typical 8.9 Ω strap: about 1.35 A, 16 W) |
| Each USB strap (5 V 2 A, through the buck) | about 0.9–1 A |

So a 2-channel box with two typical 12V straps can draw about 2.9 A at full power: use a port that can
supply 4 A or more. The straps rarely all run at 100%, but size for it.

---

## 5. Wiring

**Pick the diagram for your version.** Every wire is numbered, with a tick-off list. A coloured flag on a
wire (12V, 5V or GND) means it goes into that Wago group.

| | 12V straps | USB straps |
|---|---|---|
| **ESP32 DevKit** (recommended) | [1 ch](img/wiring-devkit-1ch-12v.svg) · [2 ch](img/wiring-devkit-2ch-12v.svg) | [1 ch](img/wiring-devkit-1ch-usb.svg) · [2 ch](img/wiring-devkit-2ch-usb.svg) |
| **ESP32-C3 Super Mini** | [1 ch](img/wiring-c3-1ch-12v.svg) · [2 ch](img/wiring-c3-2ch-12v.svg) | [1 ch](img/wiring-c3-1ch-usb.svg) · [2 ch](img/wiring-c3-2ch-usb.svg) |

**Mixing strap types** (say a 12V strap on the main scope and a USB strap on the guide scope): wire each
channel as its own diagram shows. The only difference is where the strap's + goes: 12V strap red to the
12V Wago, USB socket VBUS to the 5V Wago. The module's + goes to 12V either way.

### Pins

| Job | ESP32 DevKit | ESP32-C3 | ESP32-S3 | ESP32-S2 |
|---|---|---|---|---|
| Sensor SDA | GPIO 21 | GPIO 8 | GPIO 8 | GPIO 8 |
| Sensor SCL | GPIO 22 | GPIO 9 | GPIO 9 | GPIO 9 |
| Sensor power | 3V3 (**never 5V**) | 3V3 | 3V3 | 3V3 |
| CH1 PWM | GPIO 25 | GPIO 0 | GPIO 4 | GPIO 4 |
| CH2 PWM | GPIO 26 | GPIO 1 | GPIO 5 | GPIO 5 |
| Power in (5 V from the buck) | VIN | 5V | 5V | 5V (VBUS on the S2 Mini) |
| Strap probes (optional) CH1 / CH2 | GPIO 32 / 33 | GPIO 3 / 4 | GPIO 1 / 2 | GPIO 1 / 2 |

The web page's wiring sheet draws every board in the list; the diagrams above cover the DevKit and C3.

None of the output pins are boot pins, and the modules stay off while the ESP32 starts up.

### The rules that matter

1. **The strap's negative goes only to its module's LOAD terminal.** Never to the blue − or GND: that
   bypasses the switch and runs the strap at full power all the time. Check with a meter on diode test,
   power off: red probe on −, black on LOAD reads about 0.5 V.
2. **Module + always goes to 12V**, even for a USB strap.
3. **Sensor power from 3V3, never 5V.**
4. **SDA to SDA, SCL to SCL.** Swapped, the sensor isn't found at all.
5. **Never plug the ESP32 into USB while 12V is connected** (the ESP32 would be fed from both). Unplug
   the 12V and the straps first: with a USB strap still plugged in, your computer could end up powering it.
   Do the first flash with the bare ESP32, before wiring it in.
6. On the buck, **OUT− is joined to IN− on the board**: it needs no wire of its own.
7. On an SHT31-D, leave ADR, RST and AL/INT unconnected.

### Build order

1. **Flash the bare ESP32** (section 6) and check its page comes up.
2. **Power the buck alone** from 12V and check its output with a meter: 5.0–5.2 V.
3. Wire the ESP32 and the sensor, power up, and check the page shows air temperature and humidity.
4. Wire the modules, with no straps. Power up and use the page's manual buttons: each module's LED should
   follow (on at 100%, off at Off, blinking slowly at 50%). A very faint glow when off is normal on these
   modules.
5. Connect the straps, power up, set each channel to 100% for a minute and feel it warm. Then put it back
   on Auto.
6. With a meter at 100%: strap + to strap − should read close to the supply (12 V, or 5 V for USB), and
   the module's LOAD to − under 0.1 V. Much more (say 0.8 V) means the module isn't switching fully on
   (check its + is on 12V).

---

## 6. Firmware

**The easy way: install from the build guide web page.** Plug the bare ESP32 into a computer by USB
(**12V disconnected**), open the page in Chrome or Edge, and use **Install from this page**.
From your answers in **Your build**, it detects the board, installs the right firmware, sends the box its name
and strap settings, then puts it on your WiFi, all over the same cable. You finish on your phone (section 8). Leave the page open with the box plugged in: each step ticks off as it's
done, and the last one ticks once the box has joined your WiFi, with its address. No Arduino IDE and no
passwords in files.

**Or build it yourself** (for changes to the code). The firmware is one Arduino sketch,
`firmware/adc/`. It builds for the original ESP32, the ESP32-C3, S3 and S2 and picks the right pins for
each.

1. Install the **Arduino IDE 2** and, in Boards Manager, **esp32 by Espressif**.
2. In Library Manager, install **Adafruit BME280** and **Adafruit Unified Sensor** (needed to build even if
   you use an SHT31).
3. Optional: in `firmware/adc/`, copy `secrets.example.h` to **`secrets.h`** with your home
   WiFi, a hotspot password (8+ characters) and an update password, so the box starts with them. Without
   it, set them on the box's page (section 8). Keep this file private: don't share or publish it.
4. Board settings:
   - DevKit: **ESP32 Dev Module**, upload speed **115200** (faster speeds failed on the test board).
   - C3 Super Mini: **ESP32C3 Dev Module**, with **USB CDC On Boot: Enabled**. Press its RST button after
     uploading.
   - S3 or S2: **ESP32S3 / ESP32S2 Dev Module**, with **USB CDC On Boot: Enabled**.
5. Plug the bare ESP32 into the computer by USB (**12V disconnected**) and upload.
6. Open the Serial Monitor at 115200: it prints the box's address once it joins WiFi, or that it started
   its hotspot. A box built without `secrets.h` starts with the setup page (section 8).

Once the box has an update password, later updates go over WiFi: in the Arduino IDE, choose the box under
**Port → Network ports** (it asks for the update password), or use `tools/ota_upload.sh` on a Mac or Linux
computer.

**Updating later:** unplug the 12V and the straps, then connect the box by USB and run the installer on the
build guide page again. Choose not to erase: its WiFi, passwords and settings are kept. One firmware suits every build.

---

## 7. Test the sensor first (salt test)

Humidity sensors vary, and one that reads 10% high will heat your straps all night for nothing. The salt
test is cheap and accurate:

1. Put a little table salt in a small bowl and add just enough water to make a damp slush. Some crystals
   must stay undissolved.
2. Seal the bowl and the sensor (still wired to the ESP32) in an airtight box. A food container is
   better than a bag: a bag leaks round the wires.
3. Leave it for several hours (a large bag can take a day). The air above saturated salt sits at
   **75% RH**.
4. A good sensor reads **72–78%**. A leak can only make it read lower, never higher.

A BME280 on the test rig read well above 75% after being cleaned with IPA, and was retired. The SHT31-D
read 70% in a leaky bag and was accepted.

---

## 8. First setup

**On your phone.** The install page can put the box on your WiFi over the USB cable (**Choose its Wi-Fi**). If
you did that, open **http://<box name>.local** with your phone on the same WiFi: the setup page below opens there,
and doesn't ask for the WiFi again.

Otherwise, a new box runs its own hotspot: **ADC-** and the name you gave it in the installer (e.g.
**ADC-newt**; a name that already starts with adc, like **adc-rc6**, is used as it is; a box never given one is called adc- and the end of its MAC
address), password **adc-setup**. Join it on your phone and the box's setup page opens by itself (if it
doesn't, open **http://192.168.4.1**). It takes five steps:

1. **Box name**, already filled in: change it if you like. It's the box's address (name.local) and its
   hotspot's name.
2. **Home WiFi**: pick it from the list and enter its password, or choose hotspot only.
3. **Passwords**: your own **hotspot password** (8+ characters, replaces adc-setup) and an **update
   password** (needed for updates over WiFi; recommended).
4. **Dew straps**: what each is on, filled in from the installer, or **No second strap**. Then tap **Save**.
5. **The end**: if the box is already on your WiFi, it finishes by itself in about 20 seconds; then tap
   **Open your box**. On its hotspot, the page shows the box's address; tap **Finish** when you've read it,
   and the box joins your WiFi. Put your phone on that WiFi too and open **http://<box name>.local**.

If the box can't join your WiFi, its hotspot comes back with the setup page,
so you can fix the details. A second WiFi network is optional, such as a garden or observatory network:
the box joins whichever it can see. Add it on the box's page, under Settings, **WiFi**.
**Set up again**, also under Settings, brings the setup page back later.

**Fine-tuning, under Settings** (not needed to start):

Set **Straps on this box** (1 or 2; restart after changing it), then:

1. **Name and updates**: the box name, for example `adc-rc6`. Its address becomes `adc-rc6.local` after a restart.
2. Open each strap to **name** it (Objective, Secondary, Guide scope…), and turn on **In use** if it's fitted.
3. **Most heat**: 100% for a refractor objective or a guide scope. **40%** is a good start for an
   RC or SCT primary.
4. **Gentle warmth**: least heat 10% when humidity is over 50% is a good start.
5. **Save**.

The defaults, all changeable: start warming 7 °C above the dew point, full heat at 2 °C, fixed heat 50% if the sensor fails.

---

## 9. Case and mounting

**The box needs a case.** It spends all night on the scope in dew, so bare boards would short or corrode,
and the sensor needs its hood. Our cases in `enclosure/` are a starting point for yours: one for one strap
and one for two, ready to print as they are or to change for your parts and your scope. Each is one flat
layer about 33 mm tall, with the sensor hood held 10 mm off the buck's wall and a finder shoe mount that
screws underneath. Print in PETG with no supports. Before printing, check your 5V buck is no longer than
63 mm and that the foot (32 mm wide, 42 mm long) fits your finder shoe; shoes vary. Turn them around in 3D on the
[case page](https://astroimagingtools.com/automatic-dew-controller/build/case/).

Whatever case you use:

- **Sensor outside the box** and away from the straps, in a hood or under a small roof, open at the
  bottom. Inside the box it reads the electronics' warmth, not the air. Keep it away from the ESP32 too: on
  the RC6 box a vented pocket on the case wall next to the ESP32 read 2–5 °C high. The dew point stays right
  (and the warmth keeps the sensor dry), but the air temperature needs the **Air temperature correction** setting.
  A sensor on a lead, or at the far end of the lid on a hood, avoids it.
- **Box on the tube or top rail**, near the straps, with short strap leads.
- Holes, glands and any drain hole on the side that faces **down while imaging**.
- **Conformal-coat** the ESP32 and the buck if you can: the box spends all night in 90%+ humidity.
- Plastic, not metal, so the WiFi gets out; keep the ESP32's antenna end clear of the buck and the wiring.
- A way to reach the ESP32's USB port, for the first install and for recovery.

---

## 10. Troubleshooting

| What you see | Likely cause |
|---|---|
| Page says **Sensor not working** | Sensor not found. Open **http://<box>/api/i2c**: an SHT31 shows `0x44`, a BME280 `0x76` or `0x77`. Nothing listed: SDA and SCL swapped, a bad solder joint on the sensor's header (a header just pushed in, not soldered, doesn't work), or no 3V3 |
| Humidity reads high, straps on in dry weather | Salt-test the sensor. Has it been cleaned with IPA? |
| Strap only gently warm at 100% | Module + not on 12V (see the parts section), or a USB strap on a weak USB port. Meter across LOAD and −: it should be under 0.1 V |
| Strap hot all the time, even on Off | Strap negative wired to − or GND instead of LOAD |
| Module LED glows faintly when off | Normal on these modules |
| Box not on WiFi, hotspot appears | Out of range (C3). It goes back to your WiFi by itself once it's in range; a restart near the router makes it try straight away. If the WiFi details from setup were wrong, the setup page comes back on the hotspot to fix them |
| ESP32 restarts when a strap switches | Add the 470 µF capacitor across 12V and GND (or 5V and GND for USB straps) |
| Page won't load at `name.local` | Some routers and Android phones don't do `.local` names. Use the box's IP address: the installer shows it when the box joins your WiFi, and the box's page has it under Settings, **Advanced** |

---

## 11. Safety

- These straps draw several amps. Use 20 AWG or thicker wire for power and strap leads, and a fused
  supply.
- Run the straps under their rated power: each strap's **Most heat** setting caps it.
- Keep the box's 12V and the computer's USB apart (rule 5 above).
- Don't leave a box running unattended indoors on a bench with straps rolled up: a strap needs to be
  on something to shed its heat.

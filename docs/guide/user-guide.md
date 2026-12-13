# Automatic Dew Controller (ADC): user guide

How to use an ADC box once it's built. Building one: see the [build guide](build-guide.md).

## At a glance

Plug in 12V and the box looks after itself: it reads the air, works out how close it is to the dew point,
and powers each strap as much as needed. You only need the phone page to check on it or change settings.

## The phone page

Open **http://\<box name\>.local** (for example `http://adc-rc6.local`), or the box's IP address. In the
field with no home WiFi, join the box's own hotspot (**ADC-** and the box's name, e.g. ADC-newt; a name that already starts with adc, like adc-rc6, is used as it is) and open
**http://192.168.4.1**.

The top card shows:

| Reading | Meaning |
|---|---|
| **Air temp** | From the sensor outside the box |
| **Humidity** | Relative humidity, % |
| **Dew point** | The temperature at which dew forms. Below 0 °C this is the frost point |
| **Spread** | Air temp minus dew point. The smaller it is, the closer you are to dew |

The badge by the name shows the box's state:

| State | Meaning |
|---|---|
| **OK** | Reading normally, straps under automatic control |
| **WAIT** | Just powered up, waiting for the first reading. Straps off |
| **HOLD** | One reading failed; keeping the last values for a moment |
| **DRYING** | The sensor was saturated (98%+ for 10 minutes) and its heater is drying it. Straps keep their power |
| **FALLBACK** | The sensor has failed: every strap runs at the fixed fallback power (50% by default, capped at each channel's max) |

Each channel has its own card: its power now, why (Auto, Trickle, Manual, Fallback…), and buttons for
**Auto / Off / 25% / 50% / 100%**. The manual buttons are for testing and for odd nights; they go back to
Auto when the box restarts.

**Night mode** (bottom of the page) turns the page red and dim.

## Settings

| Setting | Default | What it does |
|---|---|---|
| Box name | Set by the installer (adc-xxxx, the end of its MAC address, if never set) | Its web address (name.local) and its hotspot's name. Takes effect after a restart |
| Channels in use | 2 | How many strap channels the box has (1 or 2). Takes effect after a restart |
| Sensor fault: fixed % | 50 | Strap power if the sensor fails |
| Air temp correction | 0 °C | Added to the air temperature, for a sensor warmed by the box (minus if it reads warm). The dew point doesn't change; only the air temperature and humidity shown, and the spread. See below |
| Channel name | Secondary / Primary | Shown on the page |
| Enabled | CH1 on, others off | Turn on each channel that has a strap |
| Off when spread above | 7 °C | No heat while the air is this far above the dew point |
| Full when spread below | 2 °C | Full power (up to Max %) this close to the dew point |
| Max % | 100 (CH2: 40) | Ceiling for this channel, including the manual buttons and fallback |
| Trickle % | CH1: 10 | Minimum power while humidity is above the next setting |
| Trickle when RH above | 85% | Set 50% for a gentle all-night warmth |
| Strap probe fitted | off | Only if a strap thermistor is wired to this channel |

Between the two spread settings the power rises in a straight line. With the defaults: 7 °C spread 0%,
4.5 °C 50%, 2 °C and below 100% (or the channel's Max %).

### Air temp correction

A sensor close to the ESP32 reads its warmth: in the RC6 box, about 2 °C high in a breeze and 5 °C in still
air. To set the correction, put a trusted thermometer near the box, shaded from the sky, with the box left
exactly as in use, and compare after 30 minutes, outdoors on a damp evening if you can. Err towards the more
negative value: a reading that's too low makes the box heat earlier, which is the safe side. The real cure is a
sensor away from the box's heat, after which the correction goes back to 0.

### Good starting points

| Scope | Settings |
|---|---|
| Refractor objective | Max 100%, trickle 10% above 50% RH |
| RC or SCT secondary | Max 100%, trickle 10% above 50% RH |
| RC or SCT primary | Max **40%**, no trickle: more heat here causes tube currents that soften stars |
| Guide scope or finder | Max 100%, trickle 10% above 50% RH |
| Camera lens | Max 50–100% depending on the strap |

If the optics still dew up, raise **Off when spread above** (say to 9 °C) so the straps start earlier, or
raise the trickle. If stars soften as the straps warm, lower that channel's Max %.

## Master and remote boxes

> **Hidden for now:** the box's page doesn't show Role, Master's box name or Link key on a standalone box, while sharing is set aside. The firmware still supports it, and a box that already has a role set still shows them, so it can be set back to Standalone.

Boxes on rigs close together can share one sensor's readings. Set one box's **Role** to **Master** and the
others to **Remote**, then restart each. A remote's **Master's box name** can be left blank (any master) or
set to the master's name.

- The master shares its air readings over a direct radio link every 5 seconds. Its page lists each remote,
  its strap power and whether it's linked.
- A remote uses the master's readings while they arrive. Its page shows the master, the link signal and
  its own sensor's readings for comparison.
- If a remote hears nothing for a minute, it goes back to its own sensor, or to the fixed fallback power
  if it has none.
- All the boxes need the same link key (set when the firmware is built). Boxes on home WiFi must be on
  the same router. A remote on its own hotspot searches the WiFi channels for the master by itself.
- Each remote keeps its own channel settings (max %, trickle and so on) on its own page.

### What a remote does without its master

A remote never depends on the master to keep working. What it does depends on whether it has its own
sensor:

| | Master heard | Master off or out of range |
|---|---|---|
| **Remote with a sensor** | Master's readings, its own settings | Its own sensor, exactly like a standalone box |
| **Remote without a sensor** | Master's readings, its own settings | Fixed power: **Sensor fault: fixed %** (50% by default, capped at each channel's Max %) |

- **Master goes off mid-session:** the remote keeps the master's last readings for 60 seconds, then
  switches as in the table. When the master comes back, it links again within about 10 seconds.
- **Master never comes on:** the remote starts straight away on its own sensor, or at the fixed power after
  about 15 seconds if it has none. It keeps listening and links as soon as the master appears.
- **Master's sensor fails:** the remote treats it as having no master reading and switches as in the
  table.
- **On the remote's page:** "No master heard" in amber. A remote without a sensor also shows state
  **FALLBACK**. With the master heard, a sensorless remote's own sensor shows FALLBACK too; that's
  expected and harmless.
- **Sensorless and on its own, it can't tell a dry night from a wet one.** 50% of a 10 W USB strap is
  about 5 W, enough for most nights. For cold, damp nights, raise the fixed % to 60–70% on that box.
- **In the field, on its own hotspot:** a remote that can't hear its master tries each WiFi channel in
  turn to find it. If your phone struggles to join the remote's hotspot, try again: the search stops once
  a phone is connected. If you're using that box without its master, setting its Role to **Standalone**
  stops the search.

Keep a sensor on each remote until the link has proven itself over a few damp nights.

## First-time setup

A new box runs its own hotspot, ADC- and the box name, password `adc-setup`. Join it on your phone and the
setup page opens by itself (or open http://192.168.4.1). It asks for the box name, your home WiFi, your own
hotspot and update passwords, and what each strap is on; tap **Restart the box** and it joins your WiFi. If it
can't join, the setup page comes back on the hotspot. **Run setup again** under Network and passwords brings
it back later (it needs the update password once one is set).

## Network and passwords

Under **Network and passwords** on the box's page:

| Setting | What it does |
|---|---|
| Home WiFi name and password | The network the box joins. With none set, or none found within 20 s of power-up, it starts its own hotspot |
| Second WiFi name and password | Optional, such as a garden or observatory network. At power-up the box joins whichever it can see (the stronger if both) and tries the other if that fails |
| Hotspot password | For the box's own hotspot, ADC- and the box name (page at http://192.168.4.1). It's `adc-setup` until the setup page changes it |
| Update password | Allows firmware updates over WiFi. Until it's set, updates over WiFi are off |
| Link key | Signs master/remote packets; every box in a group needs the same one. Blank: the update password |

**Find networks** lists the WiFi names the box can see: then tap a name box to pick one instead of typing it.

Passwords are never shown, only whether each is set; leave one blank to keep it. Once an update password is set,
any change here needs it. Restart the box to use new details.

## N.I.N.A. and other ASCOM software

The box speaks ASCOM Alpaca, so N.I.N.A. finds it on the network with no driver to install. In N.I.N.A.'s equipment
tabs, choose the box under **Switch** (each channel's power, 0–100%, and an auto on/off; plus read-only
air temperature, humidity, dew point and, on the PCB, input voltage) and under **Weather** (temperature,
humidity, dew point). Power set from N.I.N.A. works like the page's buttons: it isn't saved, and a restart returns
the channel to auto. The ASIAIR doesn't use ASCOM; use the phone page there.

## Updating the firmware

The easy way: unplug the 12V, connect the box to a computer by USB and run the installer on the
[build guide page](https://astroimagingtools.com/automatic-dew-controller/build/) again. Choose not to erase:
the box keeps its WiFi, passwords and settings.

Updates can also go over WiFi, once an update password is set. The straps switch off while an update runs,
and the box restarts on the new firmware. If an update fails over a weak link, just try again: the box keeps
running its old firmware.

## Monitoring from a computer

To watch several boxes together, with logging and warnings, the free
[Astro Rig Monitor](https://astroimagingtools.com/astro-rig-monitor/) finds them on your network.

The box answers **http://\<box\>/api/status** with its readings as JSON (name, state, air temperature,
humidity, dew point, spread, WiFi signal and each channel's power and mode), `role`,
and on a master or remote `wch` (WiFi channel) and `remotes` or `link`. On the PCB, `vin` is the input voltage. Logging tools can read this
every 30 seconds or so. Read it only (GET): never change settings from a script.

## Field checks

- **Before a night:** glance at the page. State OK, readings sensible (compare with a weather app).
- **Dew on the optics anyway:** check the strap is touching the dew shield or lens cell all round, that
  its channel is enabled, and the spread settings above.
- **Box not on the page:** it may have started its hotspot (it does if neither WiFi network is found within 20 s
  of power-up). Join the hotspot with the box's name. While nobody is joined to its hotspot it looks for the WiFi again
every few minutes; power-cycling it near the house makes it try straight away.

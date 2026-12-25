# Automatic Dew Controller (ADC): user guide

How to use an ADC box once it's built. Building one: see the [build guide](build-guide.md).

## At a glance

Plug in 12V and the box looks after itself: it reads the air, works out how close it is to the dew point,
and powers each strap as much as needed. You only need the phone page to check on it or change settings.

## The phone page

Open **http://\<box name\>.local** (for example `http://adc-rc6.local`), or the box's IP address. In the
field with no home WiFi, join the box's own hotspot (**ADC-** and the box's name, e.g. ADC-newt; a name that already starts with adc, like adc-rc6, is used as it is) and open
**http://192.168.4.1**.

The everyday screen shows, from the top:

- **How far the air is above the dew point.** The smaller this is, the closer you are to dew. The line under
  it is the box's heating line: no heat on the right, full heat on the left, and a dot for now. Below are the
  air temperature, the dew point (below 0 °C, the frost point) and the humidity.
- **What the box is doing**, in a few words, and why.
- **Each strap** and its heat now.
- **Full heat now** and **Straps off**, for odd nights and testing. Once you've set anything by hand they
  change to **Back to automatic**. The box also goes back to automatic when it restarts.

| It says | Meaning |
|---|---|
| **Keeping dew off** | The air is damp, so the straps are warming |
| **All clear** | No dew near; just a little gentle warmth |
| **Nice and dry** | Well above the dew point, so the straps are resting |
| **Starting up** | Waiting for the first reading. Straps off |
| **Missed a reading** | Using the last one for a moment |
| **Drying the sensor** | The sensor was soaked (98%+ for 10 minutes) and its heater is drying it. Straps keep their heat |
| **Sensor not working** | Every strap runs at the fixed heat (50% by default, up to its own limit) |
| **Can't reach the box** | Your phone can't hear it. The box carries on by itself |

Tap a strap to set it by hand: **Auto / Off / 25% / 50% / Full**. Its heat never goes over its own limit.

## Settings

Tap the sliders at the top right. **Night view** turns the page red and dim. The rest is in groups:

| Under | Setting | Default | What it does |
|---|---|---|---|
| Straps | Straps on this box | 2 | 1 or 2. Takes effect after a restart |
| Each strap | Name | Secondary / Primary | Shown on the page |
| | In use | First on, others off | Turn on each one that has a strap |
| | Most heat | 100% (second strap: 40%) | Its limit, also for the manual buttons and the fixed heat |
| | Start warming | 7 °C | No heat while the air is this far above the dew point |
| | Full heat | 2 °C | Full heat (up to its limit) this close to the dew point |
| | Least heat | 10% (second strap: 0%) | Gentle warmth: the least heat while humidity is over the next setting |
| | When humidity is over | 50%, set by the installer and the setup page (85% if you've used neither) | How damp the air must be for the least heat to come on |
| Sensor | Air temperature correction | 0 °C | Added to the air temperature, for a sensor warmed by the box (minus if it reads warm). The dew point doesn't change. See below |
| | Fixed heat | 50% | Strap heat if the sensor fails |
| Name and updates | Box name | Set by the installer (adc-xxxx, the end of its MAC address, if never set) | Its web address (name.local) and its hotspot's name. Takes effect after a restart |
| Advanced | Strap probes | None | Only if a temperature probe is wired to that strap |

**Advanced** also has the box's details (firmware, address, signal) and **Restart the box**.

Between **Start warming** and **Full heat** the heat rises in a straight line. With the defaults: 7 °C above the
dew point 0%, 4.5 °C 50%, 2 °C and below 100% (or the strap's limit).

### Air temperature correction

A sensor close to the ESP32 reads its warmth: in the RC6 box, about 2 °C high in a breeze and 5 °C in still
air. To set the correction, put a trusted thermometer near the box, shaded from the sky, with the box left
exactly as in use, and compare after 30 minutes, outdoors on a damp evening if you can. Err towards the more
negative value: a reading that's too low makes the box heat earlier, which is the safe side. The real cure is a
sensor away from the box's heat, after which the correction goes back to 0.

### Good starting points

| Scope | Settings |
|---|---|
| Refractor objective | Most heat 100%, least heat 10% above 50% humidity |
| RC or SCT secondary | Most heat 100%, least heat 10% above 50% humidity |
| RC or SCT primary | Most heat **40%**, least heat 0%: more heat here causes tube currents that soften stars |
| Guide scope or finder | Most heat 100%, least heat 10% above 50% humidity |
| Camera lens | Most heat 50–100% depending on the strap |

If the optics still dew up, raise **Start warming** (say to 9 °C) so the straps start earlier, or
raise **Least heat**. If stars soften as the straps warm, lower that strap's **Most heat**.

## Master and remote boxes

> **Hidden for now:** the box's page doesn't show Sharing readings or Link key on a standalone box, while sharing is set aside. The firmware still supports it, and a box that already has a role set still shows them, under Advanced, so it can be set back to On its own.

Boxes on rigs close together can share one sensor's readings. Under **Advanced**, **Sharing readings**, set one
box to **Main box** (the master) and the others to **Uses another's** (remotes), then restart each. A remote's **Main box's name** can be left blank (any master) or
set to the master's name.

- The master shares its air readings over a direct radio link every 5 seconds. Its page lists each remote,
  its strap power and whether it's linked.
- A remote uses the master's readings while they arrive. Its page says whose readings it's
  using and when it last heard them.
- If a remote hears nothing for a minute, it goes back to its own sensor, or to the fixed fallback power
  if it has none.
- All the boxes need the same link key (set when the firmware is built). Boxes on home WiFi must be on
  the same router. A remote on its own hotspot searches the WiFi channels for the master by itself.
- Each remote keeps its own strap settings (most heat, least heat and so on) on its own page.

### What a remote does without its master

A remote never depends on the master to keep working. What it does depends on whether it has its own
sensor:

| | Master heard | Master off or out of range |
|---|---|---|
| **Remote with a sensor** | Master's readings, its own settings | Its own sensor, exactly like a standalone box |
| **Remote without a sensor** | Master's readings, its own settings | Fixed power: **Fixed heat** (50% by default, up to each strap's limit) |

- **Master goes off mid-session:** the remote keeps the master's last readings for 60 seconds, then
  switches as in the table. When the master comes back, it links again within about 10 seconds.
- **Master never comes on:** the remote starts straight away on its own sensor, or at the fixed power after
  about 15 seconds if it has none. It keeps listening and links as soon as the master appears.
- **Master's sensor fails:** the remote treats it as having no master reading and switches as in the
  table.
- **On the remote's page:** "Using its own sensor" and when the main box was last heard. A remote without a
  sensor says **No readings** and runs the fixed heat.
- **Sensorless and on its own, it can't tell a dry night from a wet one.** 50% of a 10 W USB strap is
  about 5 W, enough for most nights. For cold, damp nights, raise the fixed heat to 60–70% on that box.
- **In the field, on its own hotspot:** a remote that can't hear its master tries each WiFi channel in
  turn to find it. If your phone struggles to join the remote's hotspot, try again: the search stops once
  a phone is connected. If you're using that box without its master, setting it to **On its own**
  stops the search.

Keep a sensor on each remote until the link has proven itself over a few damp nights.

## First-time setup

The installer can put a new box on your WiFi over the USB cable. If it did, open **http://\<box name\>.local** with
your phone on the same WiFi, and the setup page opens. Otherwise the box runs its own hotspot, ADC- and the box name,
password `adc-setup`: join it on your phone and the setup page opens by itself (or open http://192.168.4.1). It asks for the box name, your home WiFi, your own
hotspot and update passwords, and what each strap is on; tap **Save**, then **Finish**, and it joins your WiFi. (If the box is already on your
WiFi, it finishes by itself after **Save**, then **Open your box** takes you to its page.) If it can't join, the setup page comes back on the hotspot. **Set up again** under Settings brings
it back later (it needs the update password once one is set).

## WiFi and passwords

Under **Settings** on the box's page:

| Under | Setting | What it does |
|---|---|---|
| WiFi | Home | The network the box joins. With none set, or none found within 20 s of power-up, it starts its own hotspot |
| | Second network | Optional, such as a garden or observatory network. At power-up the box joins whichever it can see (the stronger if both) and tries the other if that fails |
| | The box's own WiFi | The password for its hotspot, ADC- and the box name (page at http://192.168.4.1). It's `adc-setup` until the setup page changes it |
| Name and updates | Update password | Allows firmware updates over WiFi. Until it's set, updates over WiFi are off |
| | Link key | Only on a box with a role: signs master/remote packets; every box in a group needs the same one. Blank: the update password |

**Choose** or **Change** lists the WiFi networks the box can see; **Type its name** is for one that isn't listed.

Passwords are never shown, only whether each is saved. Once an update password is set, any change to the WiFi or
passwords needs it. The box offers to restart when a change needs one.

## N.I.N.A. and other ASCOM software

The box speaks ASCOM Alpaca, so N.I.N.A. finds it on the network with no driver to install. In N.I.N.A.'s equipment
tabs, choose the box under **Switch** (each channel's power, 0–100%, and an auto on/off; plus read-only
air temperature, humidity, dew point and, on the PCB, input voltage) and under **Weather** (temperature,
humidity, dew point). Power set from N.I.N.A. works like the page's buttons: it isn't saved, and a restart returns
the channel to auto. The ASIAIR doesn't use ASCOM; use the phone page there.

## Updating the firmware

The easy way: unplug the 12V and the straps, then connect the box to a computer by USB and run the installer on the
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

- **Before a night:** glance at the page. No red or amber headline, readings sensible (compare with a weather app).
- **Dew on the optics anyway:** check the strap is touching the dew shield or lens cell all round, that
  it's **In use**, and its **Start warming** and **Full heat** settings.
- **Box not on the page:** it may have started its hotspot (it does if neither WiFi network is found within 20 s
  of power-up). Join the hotspot with the box's name. While nobody is joined to its hotspot it looks for the WiFi again
every few minutes; power-cycling it near the house makes it try straight away.

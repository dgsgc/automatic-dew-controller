# Feasibility: one master box driving remote strap boxes wirelessly

> **Design notes.** Sharing readings between boxes (master and remote) works in the firmware but is hidden on the box's page for now, while it's proven over more nights. These notes record how it was designed and bench tested on two boxes, one on an RC6 and one on a 102ED refractor.

**Question (4 Dec 2026):** could one box with the sensor (like the RC6 box) send wireless commands to other
strap boxes (like the 102ED box), so the remotes need fewer parts and everything is monitored in one place?

**Short answer: yes, it's feasible.** The ESP32s can do it with **ESP-NOW**, Espressif's direct
box-to-box radio link, with no new hardware. The two boxes you already have can test it. It's worth
doing if you want one sensor and one page to watch, but the saving in parts is small (one sensor and its
hood per remote). The real risk is that the master's sensor becomes a single point of failure, and the
design below deals with that.

**Decision (4 Dec 2026): the master shares its air readings, not power levels.** Each remote works out
its own strap power from those readings with its own channel settings, kept on its own page. Rigs need
different settings (the RC6's primary strap is capped at 40%, the 102ED's objective strap is not), and this
keeps each rig's settings on the box wired to that rig. The first sketch, where the master sent each remote a
power level, is dropped: see [Why readings, not power levels](#why-readings-not-power-levels).

---

## How it would work

```
            ┌─────────────────────────────┐     ESP-NOW, every 5 s:      ┌──────────────────────┐
            │ MASTER (RC6 box)            │ ─ "4.2°, 88%, dp 2.4°, ──▶  │ REMOTE (102ED box)   │
            │ ESP32 DevKit + SHT31        │     spread 1.8°, OK, 812"    │ C3 + MOSFET + strap  │
 phone ───▶ │ its own CH1, CH2            │ ◀── "812: CH1 100% Auto, ─── │ own channel settings │
 monitor ─▶ │ lists remotes, their power  │   own sensor OK, −48 dBm"   │ own sensor as backup │
            └─────────────────────────────┘                               └──────────────────────┘
```

- The **master** reads the air and works out the dew point and spread, as every box does today.
- Every 5 seconds it broadcasts those readings with its state and a sequence number.
- Each **remote** uses them in place of its own sensor and works out its own strap power with its own
  settings (max %, trickle and so on). It replies with its strap powers, its own sensor's readings,
  signal strength, uptime and firmware version.
- The master's page and **/api/status** list each remote with its strap power and link status (last
  heard, signal), so one page shows both rigs. Settings are changed on each box's own page.

### Why ESP-NOW

| Option | Verdict |
|---|---|
| **ESP-NOW** (direct ESP32 to ESP32) | **Best fit.** No router involved, so it works in the field. Range is tens of metres even with the C3's weak antenna, because the boxes are a few metres apart rather than at the far end of the garden from the house. Built into the ESP32 core: no libraries, no parts |
| Master calls the remote's page over home WiFi | Simplest to write, but it depends on the house router reaching every scope. The 102ED box already sits at about −80 dBm from the house: this would fail exactly when it's needed |
| Bluetooth LE | Works, but more code than ESP-NOW for no gain here |
| A cable from the master to each strap | Fine on one mount (that's just a 3-channel box). Not across two mounts that move independently |

ESP-NOW and home WiFi can run at the same time, as long as both use the same radio channel. The master
uses whatever channel the house router (or, in the field, its own hotspot) is on, and a remote finds it
by trying each channel in turn until the master answers. If the router changes channel, the remotes lose
the master for a minute and then find it again.

---

## Failure handling (the important part)

| What fails | What happens |
|---|---|
| Remote stops hearing the master (out of range, master off, master rebooting) | After 60 s the remote runs on its own: **with its own sensor**, normal automatic control (exactly as today); **without one**, a fixed fallback power (50% by default, capped at the channel's max). Never off, never full |
| Master's sensor fails | The master's own channels get the fallback power. Remotes see it has no reading and go back to their own sensors (or the fallback if they have none) |
| A remote stops answering | The master's page shows that channel as **offline**. Nothing else changes |
| Interference or a stray packet | Packets are signed with a key the boxes share and accepted only with a good signature (and, if set, only from the named master); an old sequence number is ignored |
| Firmware mismatch | Packets carry a version number; a remote ignores a version it doesn't understand, so after 60 s it runs on its own |

With an optional sensor left on the remote, a remote is never worse off than a standalone box is today.
That's the recommended build for anything that matters, at least until the link has proven itself.

---

## What it saves, honestly

| | Standalone box (today) | Remote box |
|---|---|---|
| ESP32 | C3 or DevKit | C3 (the link needs no great antenna) |
| SHT31 + sensor hood + 4 wires + salt test | yes | **optional** |
| MOSFET module, buck, Wagos, jack | yes | yes |
| Its own page and settings | yes | yes: its strap settings stay on its own page |
| Firmware updates over WiFi | yes | only if it can reach the house WiFi; otherwise USB, or relayed by the master (later) |

So the parts saving is a sensor (a few pounds) and some wiring. The bigger wins are:

1. **One page to watch:** the master's page shows every rig's strap power and link.
2. **One dew point for the whole site:** no arguing between two sensors that read 3% apart.
3. Remotes can be **tiny**: a C3, a module and a USB socket in an inline sleeve, nearly what the original
   inline USB adapter was.

And the costs:

1. **More firmware:** signing, channel search, link status and the remotes list on the master's page
   (done in 2.6.0, not yet tested on the boxes).
2. **Single sensor:** fine for rigs side by side on one patio (the air's moisture is the same a few metres
   apart). Not right for scopes at different sites, or one in a dome and one outside.
3. **Remote updates:** a remote that can't reach the house WiFi needs USB for updates, unless the
   master learns to relay them (later work).
4. Since the Astro Rig Monitor (0.3.6) already reads both boxes, the monitoring gain is smaller than it
   would have been last week.

---

## Recommendation

**Build it as an option, not a replacement:** one firmware with a **role** setting: *standalone* (today's
behaviour, the default), *master*, or *remote*.

1. **Phase 1, bench (no new hardware):** RC6 box as master, 102ED box as remote **keeping its SHT31** as
   backup. Link status on both pages. Prove range and the failover by unplugging the master.
2. **Phase 2 (small extras, if wanted after the test):** a link from the master's page to each remote's
   page (the master would need the remote's IP address in its reply); remotes in the guiding monitor via
   the master's `remotes` field (tell the "Astro guiding monitor" chat first).
3. **Phase 3 (optional):** sensorless remotes, relayed updates, and a "remote" section in the public build
   guide.

Not planned: the master sending power levels and holding every remote's settings (see below).

### Why readings, not power levels

The first sketch had the master work out every remote's strap power and send it. Sending the readings
instead is better for these rigs:

- **Each rig keeps its own settings on its own box.** The RC6's primary strap stays capped at 40% on the
  RC6 box; the 102ED's settings stay on the 102ED box. Swapping or adding a box needs no change on the
  master.
- **The same behaviour when the link drops.** A remote that goes back to its own sensor uses the same
  settings it always uses. With power levels it would need its own copy of settings set on the master,
  or run on something cruder.
- **Simpler:** the master doesn't need to know how many straps each remote has or what they're for.

What's given up: settings are changed on each box's page, not all on one. The master's page still shows
every remote's power and link, so watching both rigs needs one page.

---

## Phase 1 as built (firmware 2.6.0, 4 Dec 2026)

Compiles for all six board and channel versions; the link logic has its own tests
(`firmware/test/test_link_logic.cpp`).

**Bench test, 4 Dec 2026** (RC6 box on 12V as master, 102ED box on the Mac's USB as remote, both on home
WiFi channel 1):

- Linked within 15 s of the 102ED starting, at −54 to −56 dBm box to box (its WiFi to the house: −82).
  The two SHT31s agreed to 0.1 °C and 0.5% RH.
- RC6 unplugged: the 102ED kept the RC6's readings until 60 s, switched to its own sensor at 61–66 s,
  and kept running normally.
- RC6 plugged back in: linked again within about 10 s of it starting.
- Still to do: range across the patio, and a night with the straps heating.

The master shares its **air readings**, and each remote works out its own power with its own channel
settings (the decision above). `/api/status` keeps all its old fields and only gains new ones.

- **Role** setting (Standalone, Master or Remote; after a restart). Remote: optional **master's box
  name**, blank for any.
- **Master:** broadcasts temperature, RH, dew point, spread and its state every 5 s. Lists up to 4 remotes
  on its page and in `/api/status` (`remotes`).
- **Remote:** uses the master's readings while they're fresh and the master has a reading; otherwise its
  own sensor, which keeps running all the time (shown on its page under `link.own`). Replies to each
  master packet with its own readings, channel powers, signal, uptime and firmware.
- **Signing:** packets are broadcast and carry a 16-byte HMAC-SHA256 made with `LINK_KEY` (secrets.h;
  the update password if it isn't set), plus a boot number and sequence number so old packets are
  refused. No pairing by MAC address, so a remote can be swapped without changing the master.
- **Channels:** boxes on the same router share its channel. A remote on its own hotspot with nobody
  connected tries channels 1–13 in turn (5.5 s each) until it hears the master. Two boxes both on their
  own hotspots start on channel 1.

**Bench test plan:**

1. Flash both boxes with 2.6.0 (`tools/ota_upload.sh adc-rc6.local`, `CHANNELS=1 BOARD=c3
   tools/ota_upload.sh adc-102ed.local`).
2. RC6 box: Role Master, restart. 102ED box: Role Remote, master `adc-rc6`, restart.
3. Both pages show the link within 10 s; the 102ED's top card shows the RC6's readings, with its own
   SHT31 below for comparison.
4. Unplug the RC6 box: after 60 s the 102ED page says it's using its own sensor. Plug it back in: it
   links again.
5. Carry the 102ED box to the far side of the patio and check the signal on both pages (not done yet).

**Not recommended:** routing control through the house WiFi, or removing the remote's sensor before the
link has run through a few damp nights.

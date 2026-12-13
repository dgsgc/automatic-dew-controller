# Enclosure

Printable cases for a hand-wired ADC: one ESP32 DevKit, the 5V buck from the parts list, one or two
MOSFET modules, two Wagos and panel DC jacks. There is one case for **one strap** and one for **two
straps**, each in a single layer, as small as the parts allow, with a **finder shoe mount** that screws
under the floor. All of it is made by `make_case.py`. Nothing has been printed yet, so check your own
parts' sizes first (see the end of this page).

| Case | Folder | Outside | Across the corner posts | Across with the sensor hood |
|---|---|---|---|---|
| One strap | `out/single/` | 79 × 77.3 × 32.8 mm | 90 × 88.3 mm | 105.3 mm |
| Two straps | `out/double/` | 79 × 96.1 × 32.8 mm | 90 × 107.1 mm | 124.1 mm |

In each folder:

| File | Use |
|---|---|
| `*_base.stl`, `*_lid.stl` | Print in PETG (PLA softens on a black tube in the sun). The lid is already flipped top-down. No supports |
| `*_shoe_mount.stl` | The finder shoe mount, plate down on the bed. Its dovetail flanks lean about 20° and print without supports |
| `*.step` | For CAD |
| `preview_*.png` | Fit check, base, lid and the mount under the floor |
| `layout.json` | Where each part sits, used by the 3D case mockup on the build guide |

## Layout

Everything sits on the floor, in bands across the box:

- **Buck** on edge along the sensor hood's wall, parts facing inwards, behind a low rail that's
  open at both ends for its wires. Tighten its screw terminals before putting it in, because they face
  sideways once it's in.
- **MOSFET module** (two for two straps) flat between low rails, blue terminals towards the jacks.
- **Wagos** on edge beside the module(s): two **3-way** (221-413) for one strap, two **4-way** (221-414)
  for two straps.
- **ESP32** upside down on two rails against the far wall, away from the sensor, pins and jumper plugs pointing up, antenna end
  at the front. Foam tape on the rails; a presser on the lid holds it down (add a 2 mm foam pad).
- **Rear wall** (faces down while imaging): the DC jacks (output, input; or output 1, output 2, input) and
  a drain hole.
- **Sensor hood** outside the buck's wall, open towards the rear, with side slots. The ESP32 is the warmest
  part (about half a watt), so the hood is on the other side, beside the much cooler buck, and it's held
  10 mm off the wall on two thin fins so air flows between hood and box. (On the first RC6 case the hood
  sat against the ESP32's wall and read 4–5 °C warm.) The sensor's wires cross the gap and come in through
  a channel just past the buck's end: standard 20 cm jumpers reach the ESP32. Seal the channel with Blu
  Tack or hot glue after wiring.
- **Lid:** four M3 screws into posts on the outside corners. Each post is blended into both walls with
  straight sides, so it's one vertical shape that prints cleanly.

## Wiring in the case

Fewer wires go through the Wagos than on the build guide's general wiring sheet, so small Wagos are enough:

- The sensor's GND and each module's green GND go to the ESP32's GND pins.
- The ESP32 takes its ground from the buck's OUT− (joined to IN− on the buck's board).
- Each output jack's centre shares its module's blue + terminal, and its outer goes to LOAD.
- That leaves the **12V Wago:** input +, buck IN+ and each module's blue +; and the **ground Wago:**
  input −, buck IN− and each module's blue −.

## Finder shoe mount

A plate with a finder dovetail foot under it, running along the scope. Fit it **before** the parts go in:
four countersunk M3 × 8 screws go down through the case floor into the plate. Their heads sit flush, so
the module and ESP32 sit over them.

There's no official size for a finder foot. The settings at the top of `make_case.py` are 32 mm at the
widest (bottom), 26 mm where it meets the plate, 8 mm high and 42 mm long: measure your own shoe and
adjust before printing.

## Changing it

Part sizes are seller figures except the ESP32 (measured). Before printing, check the buck's length
(63 mm) and its thickness standing on edge (16 mm allowed, caps included), and the finder foot. Every size
is a setting at the top of `make_case.py`, and the layout follows from them. Rebuild:

    python3 -m venv ~/.venvs/cad && ~/.venvs/cad/bin/pip install build123d matplotlib numpy-stl
    ~/.venvs/cad/bin/python enclosure/make_case.py           # both cases
    ~/.venvs/cad/bin/python enclosure/make_case.py single    # or just one

Then rebuild the 3D case mockup (one standalone page, `enclosure/mockup/case-mockup.html`), which the
build guide's case page is made from:

    ~/.venvs/cad/bin/python enclosure/mockup/build_mockup.py

`make_case.py` also checks that none of the stand-in parts clash with the base or lid or with each other, that no
screw head lands on a rail, and that the mount doesn't overlap the base.

# Enclosure

Printable cases for a hand-wired ADC (one ESP32 DevKit, a buck and two MOSFET modules). Both are
sized for a two-strap box on a scope's top rail; adjust the scripts for other layouts.

## Compact case (not yet printed)

Two levels, made by `make_compact.py`, in `out/compact/`. Outside **77 × 69 × 54 mm** (85 mm across with
the sensor hood): about half the volume of the original case below.

| File | Use |
|---|---|
| `compact_base.stl`, `compact_shelf.stl`, `compact_lid.stl` | Print in PETG (lid already flipped top-down). No supports: the corner bosses are stepped underneath |
| `compact_*.step` | For CAD |
| `preview_*.png` | Fit check, floor level, base, shelf and lid |

- **Rear wall** (faces down while imaging): three 11 mm holes for panel DC jacks, output 1, input,
  output 2 (left to right looking at the outside with the sensor hood on the right), plus a drain hole.
- **Floor:** both MOSFET modules flat with their blue terminals towards the jacks; the 12V and power-ground
  Wagos on edge beside them; the 5V buck **on edge** across the front wall, held by a low rail. Tighten
  the buck's screw terminals before dropping it in, because they face sideways once it's in.
- **Shelf:** lifts out. The ESP32 sits on it **upside down**, pins and jumper plugs pointing up, PCB edges
  on two rails (foam tape on the rails), antenna end at the rear, away from the buck. Wires come up through
  the gap at the front of the shelf and the hole in its middle.
- **Lid:** four M3 screws into bosses in the top corners (2.6 mm pilot holes). A presser holds the ESP32's
  antenna end (add a 2 mm foam pad) and with it the shelf.
- **Wiring changes for this case:** the logic grounds (sensor GND, both modules' green GND) go to the
  ESP32's GND pins, and the ESP32 takes its ground from the buck's OUT−, so only two Wagos are needed:
  12V (in +, buck IN+, M1 +, M2 +) and power ground (in −, buck IN−, M1 −, M2 −). Each output jack's
  centre shares its module's + terminal and its outer goes to LOAD.
- **Check before printing:** the buck's thickness on edge (16 mm allowed, caps included) and its length
  (63 mm). The inside width (64 mm) is set by the buck.

## Original case

Base and lid for the ADC, sized to sit on the front of a scope's top
rail (designed on an RC6). The base is flat underneath; the mount (finder foot or a new handle) is
added later, so merge `out/adc_box_base.step` into the handle design in CAD.

| File | Use |
|---|---|
| `out/adc_box_base.stl`, `out/adc_box_lid.stl` | Print in Bambu Studio (lid is already flipped top-down) |
| `out/adc_box_base.step`, `out/adc_box_lid.step` | Merge into a handle or edit in CAD |
| `out/preview_*.png` | Pictures of the parts and a fit check with stand-in blocks |

Outside: 155 × 85 × 45 mm (101 mm across with the sensor hood). Print in **PETG**
(PLA softens on a black tube in the sun). No supports needed.

## Layout

- **Rear wall** (faces down while imaging): CH1 gland, DC jack (11.0 mm hole),
  CH2 gland (12.7 mm holes for PG7), and a 2.5 mm drain hole.
- **ESP32** on a cradle at the front, antenna end towards the front wall, pins
  pointing down with 25 mm for the jumper plugs. Put a small square of foam tape
  on each post; the lid's presser holds it down (add a 2 mm foam pad to the presser).
- **Buck** and both **MOSFET modules** sit between low side rails (ends open for
  wires); stick them down with foam tape. Module blue terminals face the glands.
- **Wagos** sit loose in the middle, or on foam tape.
- **Sensor hood** on the outside of the side wall, open towards the rear, with
  side slots. The jumper wires come through a 14 × 5 mm slot: seal it with
  Blu Tack or hot glue after wiring.
- **Lid**: four M3 screws straight into the corner bosses (2.6 mm pilot holes).

## Changing it

Every size is a setting at the top of `make_enclosure.py`. Part sizes are
seller figures except the ESP32 (measured): measure your buck and modules and
adjust if needed. Rebuild:

    python3 -m venv ~/.venvs/cad && ~/.venvs/cad/bin/pip install build123d matplotlib numpy-stl
    ~/.venvs/cad/bin/python enclosure/make_enclosure.py
    ~/.venvs/cad/bin/python enclosure/render_preview.py
    ~/.venvs/cad/bin/python enclosure/make_compact.py      # compact case, renders its own previews

`make_enclosure.py` also checks that none of the stand-in parts clash with the base or lid.

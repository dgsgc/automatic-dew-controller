#!/bin/sh
# Rebuild the board from the scripts: place, route, finish, check. Run from hardware/adc-board.
set -e
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3}
PY=${PY:-$HOME/.venvs/cad/bin/python}       # needs numpy and scipy
mkdir -p work
"$KPY" scripts/build.py work 2>&1 | grep -v -E "^$|stdpbase" || true
"$PY" scripts/route.py work CC2,USB_DP,USB_DN,CC1,VBUS,+3V3
"$KPY" scripts/finish.py work adc-board.kicad_pcb 2>&1 | grep -v -E "^$|stdpbase" || true
cp scripts/adc-board.kicad_pro.template adc-board.kicad_pro      # design rules (saving the board resets it)
"$KPY" scripts/check.py adc-board.kicad_pcb fab/jlcpcb 2>&1 | grep -v -E "^$|stdpbase" || true
kicad-cli pcb drc --severity-error --format json -o work/drc.json adc-board.kicad_pcb >/dev/null 2>&1 || true
python3 - <<'PY'
import json, collections
d = json.load(open("work/drc.json"))
v = d["violations"]
print("DRC errors:", len(v), dict(collections.Counter(x["type"] for x in v)), "unconnected:", len(d.get("unconnected_items", [])))
for x in v[:30] + d.get("unconnected_items", [])[:10]:
    print(" ", x["type"], "|", " / ".join(i["description"][:55] + " @" + str(round(i["pos"]["x"], 1)) + "," + str(round(i["pos"]["y"], 1)) for i in x["items"]))
PY
# Gerbers, drill files and pictures
rm -rf fab/gerbers; mkdir -p fab/gerbers images
kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask -o fab/gerbers adc-board.kicad_pcb >/dev/null
kicad-cli pcb export drill --format excellon --excellon-separate-th -o fab/gerbers/ adc-board.kicad_pcb >/dev/null
(cd fab/gerbers && rm -f ../adc-board-gerbers.zip && zip -q ../adc-board-gerbers.zip *)
kicad-cli pcb render --side top --width 1600 --height 1200 --quality high -o images/top.png adc-board.kicad_pcb >/dev/null 2>&1 || true
kicad-cli pcb render --side bottom --width 1600 --height 1200 --quality high -o images/bottom.png adc-board.kicad_pcb >/dev/null 2>&1 || true
echo "fab files and images written"

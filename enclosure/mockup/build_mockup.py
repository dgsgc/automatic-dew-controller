"""Build the 3D case mockup: one standalone HTML page with both cases and their parts.

    ~/.venvs/cad/bin/python enclosure/make_case.py            # first, if the cases changed
    ~/.venvs/cad/bin/python enclosure/mockup/build_mockup.py  # writes enclosure/mockup/case-mockup.html

The case shells (base, lid, finder shoe mount) come from the STLs in out/; the
parts inside (ESP32, modules, buck, Wagos, jacks) are drawn by viewer.tpl.html
from each case's layout.json, so the mockup always matches the design.
The page loads three.js r147 from jsDelivr.
"""
import base64
import json
import sys
from pathlib import Path

import numpy as np
from stl import mesh

HERE = Path(__file__).parent
OUT = HERE.parent / "out"


def load(p):
    v = mesh.Mesh.from_file(str(p)).vectors.reshape(-1, 3).astype(np.float32)
    return base64.b64encode(np.round(v, 2).astype(np.float32).tobytes()).decode()


def main(dest):
    stl, lay = {}, {}
    for n in ("single", "double"):
        stl[f"{n}_base"] = load(OUT / n / f"{n}_base.stl")
        stl[f"{n}_lid"] = load(OUT / n / "_lid_in_place.stl")
        stl[f"{n}_mount"] = load(OUT / n / "_mount_in_place.stl")
        lay[n] = json.loads((OUT / n / "layout.json").read_text())
    tpl = (HERE / "viewer.tpl.html").read_text()
    page = tpl.replace("/*STL*/null", json.dumps(stl)).replace("/*LAYOUT*/null", json.dumps(lay))
    Path(dest).write_text(page)
    print("wrote", dest, f"({len(page) // 1024} KB)")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else HERE / "case-mockup.html")

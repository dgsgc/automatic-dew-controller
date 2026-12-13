"""Put the 3D case mockup on the website: docs/guide/case/ (-> /automatic-dew-controller/build/case/).

    ~/.venvs/cad/bin/python enclosure/make_case.py                 # first, if the cases changed
    ~/.venvs/cad/bin/python enclosure/mockup/build_site_page.py    # then tools/publish_site.sh

It also writes docs/guide/case/mini.js (from mini.tpl.js, with the part builders from viewer.tpl.html)
and models-single.js, for the small viewer on the home page and in the build guide's Case step.
It writes docs/guide/case/models.js (the case shells and each case's layout.json, the same data
build_mockup.py puts in its standalone page) and swaps the viewer script from viewer.tpl.html into
docs/guide/case/index.html, between the <!-- viewer:start --> and <!-- viewer:end --> marks.
The rest of that page (header, wording, styles, footer) is the website's and is left as it is.
"""
import json
import re
from pathlib import Path

from build_mockup import HERE, OUT, load

PAGE = HERE.parent.parent / "docs" / "guide" / "case"


def main():
    stl, lay = {}, {}
    for n in ("single", "double"):
        stl[f"{n}_base"] = load(OUT / n / f"{n}_base.stl")
        stl[f"{n}_lid"] = load(OUT / n / "_lid_in_place.stl")
        stl[f"{n}_mount"] = load(OUT / n / "_mount_in_place.stl")
        lay[n] = json.loads((OUT / n / "layout.json").read_text())
    (PAGE / "models.js").write_text(
        "// Case models for the 3D mockup, made by enclosure/mockup/build_site_page.py: don't edit by hand.\n"
        "window.CASE_STL=" + json.dumps(stl, separators=(",", ":")) + ";\n"
        "window.CASE_LAYOUT=" + json.dumps(lay, separators=(",", ":")) + ";\n")

    tpl = (HERE / "viewer.tpl.html").read_text()
    js = re.search(r"<script>\n\{\n(.*)\n\}\n</script>", tpl, re.S).group(1)
    js = js.replace("const STL=/*STL*/null;", "const STL=window.CASE_STL;")
    js = js.replace("const LAY=/*LAYOUT*/null;", "const LAY=window.CASE_LAYOUT;")
    # Phones: back the first view off on a tall, narrow screen, and fit it once the size is known.
    js = js.replace("d=radius*3.3;", "d=radius*3.3/Math.min(1,Math.pow(cam.aspect,0.85));")
    js = js.replace("cam.aspect=w/h;cam.updateProjectionMatrix()});",
                    "cam.aspect=w/h;cam.updateProjectionMatrix();if(!ro.fit){ro.fit=1;resetView()}});")
    for need in ("window.CASE_STL", "window.CASE_LAYOUT", "Math.pow(cam.aspect", "ro.fit"):
        assert need in js, f"viewer.tpl.html changed: couldn't apply {need}"
    block = ("<!-- viewer:start -->\n"
             '<script src="https://cdn.jsdelivr.net/npm/three@0.147.0/build/three.min.js"></script>\n'
             '<script src="https://cdn.jsdelivr.net/npm/three@0.147.0/examples/js/controls/OrbitControls.js"></script>\n'
             '<script src="models.js"></script>\n<script>\n'
             "if(!window.THREE||!window.CASE_STL||!(()=>{try{const c=document.createElement('canvas');"
             "return !!(c.getContext('webgl')||c.getContext('experimental-webgl'))}catch(e){return false}})()){\n"
             " document.getElementById('load').textContent='The 3D viewer needs WebGL, which this browser has turned off or can\\'t load.';\n"
             "}else{\n" + js + "\n}\n</script>\n<!-- viewer:end -->")
    page = (PAGE / "index.html").read_text()
    page, n = re.subn(r"<!-- viewer:start -->.*?<!-- viewer:end -->", lambda m: block, page, flags=re.S)
    assert n == 1, "docs/guide/case/index.html has no viewer marks"
    (PAGE / "index.html").write_text(page)
    print("wrote", PAGE / "index.html", "and models.js", f"({(PAGE / 'models.js').stat().st_size // 1024} KB)")

    # The small viewer on the home page and in the build guide: one-strap case, no lid, no options.
    one = {"stl": {k: stl[k] for k in ("single_base", "single_mount")}, "layout": {"single": lay["single"]}}
    (PAGE / "models-single.js").write_text(
        "// The one-strap case for the small 3D viewer, made by enclosure/mockup/build_site_page.py: don't edit by hand.\n"
        "window.CASE_ONE=" + json.dumps(one, separators=(",", ":")) + ";\n")
    parts = re.search(r"(// ---------- materials ----------.*?)\nconst out=", js, re.S).group(1)
    parts = parts.replace("const LAY=window.CASE_LAYOUT;\n", "")
    assert "LAY=" not in parts, "viewer.tpl.html changed: the parts code sets LAY"
    mini = (HERE / "mini.tpl.js").read_text()
    assert "/*PARTS*/" in mini
    (PAGE / "mini.js").write_text(mini.replace("/*PARTS*/", parts))
    print("wrote mini.js and models-single.js", f"({(PAGE / 'models-single.js').stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()

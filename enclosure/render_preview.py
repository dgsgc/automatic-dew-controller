"""Render preview PNGs of the enclosure STLs (run make_enclosure.py first).

    ~/.venvs/cad/bin/python enclosure/render_preview.py
"""
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from stl import mesh

OUT = Path(__file__).parent / "out"
LIGHT = np.array([0.4, -0.5, 0.8]) / np.linalg.norm([0.4, -0.5, 0.8])
COLOURS = {"ESP32": "#2b6cb0", "plugs": "#222222", "buck": "#3a7bd5", "M1": "#2f855a",
           "M2": "#2f855a", "wago": "#ed8936", "glands": "#555555"}


def subdivide(tris, max_edge=4.0):
    """Split big triangles so matplotlib's per-face depth sort draws them in order."""
    out = []
    stack = list(tris)
    while stack:
        t = stack.pop()
        e = [np.linalg.norm(t[1] - t[0]), np.linalg.norm(t[2] - t[1]), np.linalg.norm(t[0] - t[2])]
        i = int(np.argmax(e))
        if e[i] <= max_edge:
            out.append(t)
            continue
        a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
        m = (a + b) / 2
        stack += [np.array([a, m, c]), np.array([m, b, c])]
    return np.array(out)


def add(ax, path, colour, alpha=1.0):
    m = mesh.Mesh.from_file(str(path))
    tris = subdivide(m.vectors)
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    n = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9)
    shade = 0.45 + 0.55 * np.clip(n @ LIGHT, 0, 1)
    base = np.array(matplotlib.colors.to_rgb(colour))
    fc = np.clip(base[None, :] * shade[:, None], 0, 1)
    pc = Poly3DCollection(tris, facecolors=np.c_[fc, np.full(len(fc), alpha)], linewidths=0)
    ax.add_collection3d(pc)


def view(name, elev, azim, parts, title):
    fig = plt.figure(figsize=(11, 9), dpi=120)
    ax = fig.add_subplot(projection="3d", computed_zorder=False)
    for path, colour, alpha in parts:
        add(ax, path, colour, alpha)
    ax.set_xlim(0, 150); ax.set_ylim(-25, 125); ax.set_zlim(-55, 95)
    ax.set_box_aspect((1, 1, 1))
    ax.view_init(elev=elev, azim=azim)
    ax.set_axis_off()
    ax.set_title(title)
    fig.savefig(OUT / name, bbox_inches="tight")
    plt.close(fig)


if __name__ == "__main__":
    shell = OUT / "adc_box_base.stl"
    dummies = [(p, COLOURS[p.stem.removeprefix("_dummy_")], 1.0) for p in sorted(OUT.glob("_dummy_*.stl"))]
    view("preview_base.png", 35, -60, [(shell, "#c8ccd2", 1.0)],
         "Base: rear wall (glands, DC jack) on the left, sensor hood on the right side")
    view("preview_fit.png", 60, -70, [(shell, "#c8ccd2", 0.35)] + dummies,
         "Fit check: ESP32 (blue, raised), buck, MOSFET modules (green), Wagos (orange)")
    view("preview_rear.png", 15, -150, [(shell, "#c8ccd2", 1.0)],
         "Rear wall: CH1 gland, DC jack, CH2 gland, drain hole")
    view("preview_hood.png", 25, 60, [(shell, "#c8ccd2", 1.0)],
         "Sensor hood on the side wall, open towards the rear (down while imaging)")
    view("preview_lid.png", 30, -60, [(OUT / "adc_box_lid.stl", "#c8ccd2", 1.0)],
         "Lid, as printed (top face down)")
    print("wrote previews to", OUT)

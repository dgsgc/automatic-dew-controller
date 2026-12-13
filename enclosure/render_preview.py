"""Drawing helpers for make_case.py's preview PNGs (matplotlib, no extra viewer needed)."""
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from stl import mesh

LIGHT = np.array([0.4, -0.5, 0.8]) / np.linalg.norm([0.4, -0.5, 0.8])
COLOURS = {"ESP32": "#2b6cb0", "plugs": "#222222", "buck": "#3a7bd5", "M1": "#2f855a",
           "M2": "#2f855a", "wago": "#ed8936", "jacks": "#555555"}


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

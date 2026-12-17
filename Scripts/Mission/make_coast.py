"""Writes the beach of Baía Brava to Saved/CoastArt: the ground in pieces, and the painted mask of its material.

  python Scripts/Mission/make_coast.py
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\import_coast.py -Tag Coast

The shape is in bay.py. The mask covers the same piece of the world as mission one's, because the material reads it there:
R = road over sand, G = contact shadow, B = large-scale variation.
"""
import os

import numpy as np
from PIL import Image

import bay
import world as W
from glb import Mesh

ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "CoastArt")
for d in ("Meshes", "Textures"):
    os.makedirs(os.path.join(ART, d), exist_ok=True)

CELL, CW, CH = 150, 3000, 6000
heights = np.vectorize(bay.height, otypes=[float])
triangles = 0
for cx in range(bay.X0, bay.X1, CW):
    for cy in range(bay.Y0, bay.Y1, CH):
        gx, gy = np.meshgrid(np.arange(cx, cx + CW + 1, CELL), np.arange(cy, cy + CH + 1, CELL), indexing="ij")
        n = np.stack([heights(gx - 60, gy) - heights(gx + 60, gy), heights(gx, gy - 60) - heights(gx, gy + 60), np.full(gx.shape, 120.0)], -1)
        a = np.arange(gx.size).reshape(gx.shape)
        q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
        m = Mesh()
        m.add("Ground", np.stack([gx - (cx + CW / 2), gy - (cy + CH / 2), heights(gx, gy)], -1), n / np.linalg.norm(n, axis=-1, keepdims=True),
              np.stack([gx, gy], -1) / 1000, np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]))
        name = f"SM_Bay_Terrain_{(cx - bay.X0) // CW:02d}_{(cy - bay.Y0) // CH}"
        m.save(os.path.join(ART, "Meshes", name + ".glb"), name)
        triangles += m.triangles()

MW, MH = 2048, 1024
gx, gy = np.meshgrid(W.X0 + (np.arange(MW) + 0.5) * (W.X1 - W.X0) / MW, W.Y0 + (np.arange(MH) + 0.5) * (W.Y1 - W.Y0) / MH)
rough = W.fbm(gx / 160, gy / 160, 3) - 0.5
road = W.smooth(2650, 2750, gy) * (1 - W.smooth(3750, 3950, gy + rough * 260))
shade = 1 - 0.55 * W.smooth(2050, 2500, gy + rough * 120) * (1 - W.smooth(2500, 2720, gy))
macro = W.fbm(gx / 1100 + 3, gy / 1100 + 8, 4)
mask = np.stack([road, shade, np.clip(macro * 0.9 + 0.05, 0, 1)], -1)
Image.fromarray(np.clip(mask * 255, 0, 255).astype(np.uint8)).save(os.path.join(ART, "Textures", "T_Bay_GroundMask.png"))
print(f"coast written: {triangles} triangles")

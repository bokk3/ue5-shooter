"""Minimal GLB writer. Input is Unreal space (cm, left-handed, Z up); triangles are oriented by the vertex normals."""
import json
import struct

import numpy as np


class Mesh:
    """Parts by material name: each part collects positions, normals, uvs and triangles."""

    def __init__(self):
        self.parts = {}

    def add(self, material, pos, nrm, uv, tri):
        p = self.parts.setdefault(material, [[], [], [], [], 0])
        pos, nrm, uv, tri = (np.asarray(a) for a in (pos, nrm, uv, tri))
        p[0].append(pos.reshape(-1, 3).astype(np.float64))
        p[1].append(nrm.reshape(-1, 3).astype(np.float64))
        p[2].append(uv.reshape(-1, 2).astype(np.float64))
        p[3].append(tri.reshape(-1, 3).astype(np.int64) + p[4])
        p[4] += len(p[0][-1])

    def merge(self, other, offset=(0, 0, 0), yaw=0.0, scale=1.0):
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        rot = np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])
        for mat, (P, N, U, T, _) in other.parts.items():
            base = 0
            for p, n, u, t in zip(P, N, U, T):
                self.add(mat, p @ rot * scale + np.asarray(offset, float), n @ rot, u, t - base)
                base += len(p)

    def quad(self, material, a, b, c, d, uv=((0, 0), (1, 0), (1, 1), (0, 1)), normal=None):
        a, b, c, d = (np.asarray(v, float) for v in (a, b, c, d))
        n = np.cross(b - a, d - a) if normal is None else np.asarray(normal, float)
        n = n / max(1e-9, np.linalg.norm(n))
        self.add(material, [a, b, c, d], [n] * 4, uv, [[0, 1, 2], [0, 2, 3]])

    def box(self, material, lo, hi, faces="xXyYzZ", uv_scale=100.0):
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        f = {
            "X": ([x1, y0, z0], [x1, y1, z0], [x1, y1, z1], [x1, y0, z1], (1, 0, 0), (y1 - y0, z1 - z0)),
            "x": ([x0, y1, z0], [x0, y0, z0], [x0, y0, z1], [x0, y1, z1], (-1, 0, 0), (y1 - y0, z1 - z0)),
            "Y": ([x1, y1, z0], [x0, y1, z0], [x0, y1, z1], [x1, y1, z1], (0, 1, 0), (x1 - x0, z1 - z0)),
            "y": ([x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1], (0, -1, 0), (x1 - x0, z1 - z0)),
            "Z": ([x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1], (0, 0, 1), (x1 - x0, y1 - y0)),
            "z": ([x0, y1, z0], [x1, y1, z0], [x1, y0, z0], [x0, y0, z0], (0, 0, -1), (x1 - x0, y1 - y0)),
        }
        for k in faces:
            a, b, c, d, n, (u, v) = f[k]
            u, v = u / uv_scale, v / uv_scale
            self.quad(material, a, b, c, d, ((0, 0), (u, 0), (u, v), (0, v)), n)

    def triangles(self):
        return sum(len(t) for p in self.parts.values() for t in p[3])

    def save(self, path, name):
        blob, views, accs, prims, mats = bytearray(), [], [], [], []

        def push(arr, target, ctype, atype, minmax=False):
            while len(blob) % 4:
                blob.append(0)
            raw = arr.tobytes()
            views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(raw), "target": target})
            blob.extend(raw)
            acc = {"bufferView": len(views) - 1, "componentType": ctype, "count": len(arr), "type": atype}
            if minmax:
                acc["min"], acc["max"] = arr.min(0).tolist(), arr.max(0).tolist()
            accs.append(acc)
            return len(accs) - 1

        for mat, (P, N, U, T, _) in self.parts.items():
            pos, nrm, uv, tri = np.concatenate(P), np.concatenate(N), np.concatenate(U), np.concatenate(T)
            g, gn = pos[:, [0, 2, 1]] / 100.0, nrm[:, [0, 2, 1]]
            gn = gn / np.maximum(np.linalg.norm(gn, axis=1, keepdims=True), 1e-9)
            face = np.cross(g[tri[:, 1]] - g[tri[:, 0]], g[tri[:, 2]] - g[tri[:, 0]])
            flip = (face * gn[tri].sum(1)).sum(1) < 0
            tri[flip] = tri[flip][:, [0, 2, 1]]
            prims.append({"attributes": {"POSITION": push(g.astype(np.float32), 34962, 5126, "VEC3", True),
                                         "NORMAL": push(gn.astype(np.float32), 34962, 5126, "VEC3"),
                                         "TEXCOORD_0": push(uv.astype(np.float32), 34962, 5126, "VEC2")},
                          "indices": push(tri.astype(np.uint32).reshape(-1), 34963, 5125, "SCALAR"), "material": len(mats)})
            mats.append({"name": mat, "pbrMetallicRoughness": {}})
        doc = {"asset": {"version": "2.0", "generator": "NobleFermi mission"}, "scene": 0, "scenes": [{"nodes": [0]}],
               "nodes": [{"mesh": 0, "name": name}], "meshes": [{"name": name, "primitives": prims}], "materials": mats,
               "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
        js = json.dumps(doc, separators=(",", ":")).encode()
        js += b" " * (-len(js) % 4)
        blob.extend(b"\0" * (-len(blob) % 4))
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(blob)))
            f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
            f.write(struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))

"""UE (headless): imports what make_coast.py wrote, with mission one's importer and ground material.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\import_coast.py -Tag Coast
"""
import os
import sys

import unreal

os.environ["NF_MISSION_STEPS"] = "none"  # its helpers only
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import import_mission_assets as art

art.ART = os.path.join(art.ROOT, "Saved", "CoastArt")
art.slot_material = lambda mesh_name, slot: f"{art.MAT}/MI_Bay_Ground"
art.import_textures()
sets = {f"{kind}{k}": f"{art.FAV}/{name}{suffix}" for k, name in (("A", "T_Sand"), ("B", "T_Cobble"), ("C", "T_Dirt"))
        for kind, suffix in (("Color", "_BC"), ("Normal", "_N"))}
art.mi("MI_Bay_Ground", unreal.load_asset(f"{art.MAT}/M_Mis_Ground"), {"TileA": 260, "TileB": 190, "TileC": 300, "Green": 0.85},
       {"TintA": (0.80, 0.84, 0.92), "TintB": (0.62, 0.64, 0.66)}, dict(sets, Mask=f"{art.TEX}/T_Bay_GroundMask"))
art.import_meshes()
unreal.log("[Coast] done")

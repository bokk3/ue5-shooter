"""UE (headless): puts the moods of make_layout.py (exposure, fog, light) in the finished map, without rebuilding it.

  python Scripts/Mission/make_layout.py
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\update_moods.py -Tag Moods
"""
import json
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MOODS = json.load(open(os.path.join(ROOT, "Saved", "MissionArt", "layout.json")))["moods"]

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if not les.load_level("/Game/NobleFermi/Maps/L_Mission_MareEscura"):
    raise RuntimeError("map did not load")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
atmosphere = next(a for a in actors if isinstance(a, unreal.FPSMissionAtmosphere))
moods = []
for m in MOODS:
    s = unreal.FPSMissionMood()
    for k, v in dict(x=m["x"], fog_density=m["fog"], fog_start=m["start"], fog_color=unreal.LinearColor(*m["fogcolor"], 1), key_light=m["key"],
                     key_color=unreal.LinearColor(*m["keycolor"], 1), sky_light=m["sky"], dawn=m["dawn"], exposure=m["exposure"], jungle_sound=m["jungle"],
                     town_sound=m["town"], sea_sound=m["sea"]).items():
        s.set_editor_property(k, float(v) if isinstance(v, int) else v)
    moods.append(s)
atmosphere.set_editor_property("moods", moods)
atmosphere.modify()
saved = les.save_current_level()
unreal.log(f"[Moods] exposures {[round(m.exposure, 2) for m in atmosphere.get_editor_property('moods')]}, saved {saved}")
unreal.log("[Moods] done")

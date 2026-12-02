"""Vega native SF2HF World 921209 stage export.

Selector 0C scroll chains have been relocated in stage_actors.py.
Preserve the cage and scenery planes separately; mixed native patches
are replacements, not cutout spectators. Do not invent controller behavior.
"""
import json
from collections import Counter
from blanka_stage import export_regions

def export_vega(p,g,folder,maps,entries,original,actors):
    from scene_export import W,H,LAYER,SIZE
    if len(actors)!=17:
        raise ValueError("Vega native spawn count mismatch")
    regions=[]
    pending=[]
    for a in actors:
        if a.get("classification")=="static_verified":
            continue
        record=dict(actor=a["index"],pool=a["pool"],selector=a["selector"],
                    subselector=a["subselector"],handler=a.get("handler"))
        if (a["pool"]!=8 or a["selector"]!=12 or a["scroll"] not in LAYER
                or not all(s in a["clips"] for s in ("fight","round_over"))):
            pending.append(dict(record,status=a["status"]))
            continue
        layer=LAYER[a["scroll"]]
        size=SIZE[layer]
        x=a["x"]//size*size
        y=(((~a["y"])&511)//size)*size
        if any(x<0 or y<0 or x+f["width"]*size>W or y+f["height"]*size>H
               for clip in a["clips"].values() for f in clip["frames"]):
            pending.append(dict(record,status="native region crosses atlas boundary; raw scene export only"))
            continue
        regions.extend(export_regions(p,g,folder,maps,entries,original,
                                      [a],selector=12,expected=1))
    counts=Counter((a["pool"],a["selector"]) for a in actors)
    audit=dict(stage_id=11,native_spawn_count=len(actors),
        spawn_groups=[dict(pool=k[0],selector=k[1],count=v) for k,v in sorted(counts.items())],
        decoded_regions=len(regions),decoded_frames=sum(a["frame_count"] for a in regions),
        unresolved_records=pending,
        limitations=["Mixed regions are native RGBA replacements, not transparent silhouettes.",
                     "Pool-12 behavior and cage interaction/priority are not simulated.",
                     "Original scroll planes remain separately editable."])
    (folder/"vega_actor_audit.json").write_text(json.dumps(audit,indent=2),encoding="utf-8")
    return regions

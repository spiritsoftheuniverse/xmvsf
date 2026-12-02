"""Balrog's native SF2HF World 921209 stage regions.

Selector 06 fight/round-over chains are decoded by stage_actors.py.
Keep context-bearing patches and state-dependent positions intact.
Never invent a clean crowd background, bird art or pool-12 behavior.
"""
import json
from collections import Counter
from blanka_stage import export_regions

def export_balrog(p,g,folder,maps,entries,original,actors):
    from scene_export import W,H,LAYER,SIZE
    if len(actors)!=25:
        raise ValueError("Balrog native spawn count mismatch")
    regions=[]
    pending=[]
    for a in actors:
        if a["pool"]!=8 or a["selector"]!=6:
            if a.get("classification")!="static_verified":
                pending.append(dict(actor=a["index"],pool=a["pool"],
                    selector=a["selector"],subselector=a["subselector"],
                    handler=a.get("handler"),status=a["status"]))
            continue
        if a["scroll"] not in LAYER or not all(s in a["clips"] for s in ("fight","round_over")):
            pending.append(dict(actor=a["index"],status="missing verified scroll chain"))
            continue
        size=SIZE[LAYER[a["scroll"]]]
        fits=True
        for state,clip in a["clips"].items():
            pos=a.get("round_over_position",{}) if state=="round_over" else {}
            x=pos.get("x",a["x"])//size*size
            y=(((~pos.get("y",a["y"]))&511)//size)*size
            for f in clip["frames"]:
                if not (0<=x<=W-f["width"]*size and 0<=y<=H-f["height"]*size):
                    fits=False
        if not fits:
            pending.append(dict(actor=a["index"],status="native patch crosses atlas boundary; raw scene export only"))
            continue
        regions.extend(export_regions(p,g,folder,maps,entries,original,[a],selector=6,expected=1))
    children=[dict(actor=a["index"],**a["child_spawn"]) for a in actors if "child_spawn" in a]
    counts=Counter((a["pool"],a["selector"]) for a in actors)
    audit=dict(stage_id=10,native_spawn_count=len(actors),
        spawn_groups=[dict(pool=k[0],selector=k[1],count=v) for k,v in sorted(counts.items())],
        decoded_regions=len(regions),decoded_frames=sum(a["frame_count"] for a in regions),
        unresolved_records=pending,unresolved_child_spawns=children,
        limitations=["Mixed regions are RGBA replacements, not transparent actors.",
                     "Pool-12 state behavior and unresolved OBJ images are not simulated.",
                     "Round-over frames are independent references, not a sequential state simulation."])
    (folder/"balrog_actor_audit.json").write_text(json.dumps(audit,indent=2),encoding="utf-8")
    return regions

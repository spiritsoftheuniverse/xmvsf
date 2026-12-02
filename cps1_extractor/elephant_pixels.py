"""Dhalsim native animation export, with no fabricated pixel ownership.

Rear elephants are mixed Scroll 2 background regions. Preserve the
complete source pixels, including temple architecture, for every frame.
Front elephants occupy a separate transparent Scroll 3 layer.
"""
import json

W,H=1024,512
# Fixed tile-aligned rectangles encompassing each rear elephant's
# resting body and all native 7x7 tile writes. Atlas coordinates.
REAR_REGIONS=((368,320,192,128),(720,320,192,128))

def crop_pixels(pix,box):
    x,y,w,h=box
    return b"".join(pix[((y+j)*W+x)*4:((y+j)*W+x+w)*4] for j in range(h))

def front_pose(pix,side):
    # Preserve every original RGBA pixel in the transparent elephant
    # layer, including shadows. Both animals lie below y=320.
    x0,x1=(0,640) if side==0 else (640,W)
    pts=[(x,y) for y in range(320,H) for x in range(x0,x1)
         if pix[(y*W+x)*4+3]]
    if not pts: raise ValueError("Missing front elephant pixels")
    x=min(a for a,b in pts); y=min(b for a,b in pts)
    box=(x,y,max(a for a,b in pts)-x+1,max(b for a,b in pts)-y+1)
    return box,crop_pixels(pix,box)

def extract_elephants(folder,actors,maps,entries,original,g):
    from scene_export import save,frame_tiles,stamp,SIZE
    from stage_extract import tile_rgba
    separated=[]; scenery={}; coverage={}
    for layer in (2,3):
        records=[a for a in actors if a["selector"]==7 and a["subselector"] in
                 ((1,2) if layer==2 else (3,4))]
        if len(records)!=2: raise ValueError("Missing native elephant children")
        base=original[layer]; bg=bytearray(base)
        for side,actor in enumerate(records):
            idx=actor["index"];size=SIZE[layer]
            dst=folder/"actors"/f"{idx:03d}";dst.mkdir(parents=True,exist_ok=True)
            # Delete stale generated files from the previous masking
            # implementation only, not user-created assets.
            for old in dst.glob("native_*.png"): old.unlink()
            for old in (dst/"initial.png",dst/"fight.json",dst/"round_over.json"):
                if old.exists(): old.unlink()
            for pattern in ("fight_[0-9][0-9][0-9].png","round_over_[0-9][0-9][0-9].png"):
                for old in dst.glob(pattern): old.unlink()
            mixed=layer==2
            if mixed:
                box=REAR_REGIONS[side]; resting=crop_pixels(base,box)
            else:
                box,resting=front_pose(base,side)
            x,y,w,h=box
            save(dst/"initial.png",resting,w,h)
            if not mixed:
                # Clear only the actual transparent-plane animal region.
                stamp(bg,W,H,bytes(w*h*4),w,h,x,y)
            origin=(actor["x"]//size,((~actor["y"])&511)//size)
            sequences={};count=0
            for state,clip in actor["clips"].items():
                frames=[]
                for f,frame in enumerate(clip["frames"]):
                    pose=bytearray(base)
                    px,py=origin[0]*size,origin[1]*size
                    pw,ph=frame["width"]*size,frame["height"]*size
                    writes=[]
                    for tx,ty,t,a in frame_tiles(frame,layer,origin,entries[layer]):
                        wx=(origin[0]+tx)*size;wy=(origin[1]+ty)*size
                        if mixed and not (x<=wx and wx+size<=x+w and y<=wy and wy+size<=y+h):
                            raise ValueError("Native rear-elephant write outside context region")
                        stamp(pose,W,H,tile_rgba(g,layer,t,a,maps[layer]["palette_words"]),size,size,wx,wy)
                        writes.append([tx,ty,t,a])
                    # Exact native patch, including existing pixels for
                    # skipped entries. It is a replacement, not an alpha blend.
                    patch=f"native_{state}_{f:03d}.png"
                    save(dst/patch,crop_pixels(pose,(px,py,pw,ph)),pw,ph)
                    if mixed:
                        b=box;rgba=crop_pixels(pose,b)
                    else:
                        b,rgba=front_pose(pose,side)
                    name=f"{state}_{f:03d}.png"
                    save(dst/name,rgba,b[2],b[3])
                    frames.append(dict(file=name,x=b[0],y=b[1],width=b[2],height=b[3],
                                       native_patch=patch,patch_rect=[px,py,pw,ph],tile_writes=writes,
                                       pc=frame["pc"],ticks=frame["ticks"],flags=frame["flags"],next=frame["next"]))
                    count+=1
                manifest=dict(state=state,loop_target=clip["loop_target"],frames=frames,
                    rendering="replace native background region (including temple pixels)" if mixed else "transparent actor pose",
                    contains_background=mixed,composite="replace_rgba" if mixed else "alpha_over")
                (dst/f"{state}.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
                sequences[state]=f"actors/{idx:03d}/{state}.json"
            separated.append(dict(actor=idx,classification="stateful",layer=layer,
                native_x=actor["x"],native_y=actor["y"],scroll_attachment=actor["scroll"],
                depth=actor["depth"],x=x,y=y,width=w,height=h,file=f"actors/{idx:03d}/initial.png",
                status="native mixed background region" if mixed else "full pose isolated by pixel ownership",
                contains_background=mixed,composite="replace_rgba" if mixed else "alpha_over",
                clips=sequences,transition=actor.get("transition"),frame_count=count))
        if layer==2 and bytes(bg)!=bytes(base):
            raise ValueError("Native mixed background was altered")
        # The rear base remains exactly as the ROM supplied it. No holes
        # are fabricated; the region is replaced when its state changes.
        scenery[layer]=bg
        coverage[layer]=dict(mode="native mixed region; resting backdrop intact" if layer==2 else "transparent actor plane",
                             actor_count=2,frames=sum(a["frame_count"] for a in separated if a["layer"]==layer))
        old=folder/f"occluded_scroll{layer}.png"
        if old.exists(): old.unlink()
    return separated,scenery,coverage

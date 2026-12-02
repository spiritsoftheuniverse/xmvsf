"""Native pixel ownership for Dhalsim's four elephants.

Scroll 2 is a baked, mixed temple/elephant plane. Scroll 3 is an
isolated elephant plane. Never classify an entire animation tile as
an animal merely because the game overwrites that tile.
"""
import json
from pathlib import Path

# RGB444 colors in the HF World 921209 elephant skin/gold ramps.
REAR_COLORS={0x630,0x850,0x960,0xc90,0xed0,0x455,0x566,0x677,
             0x788,0x8aa,0xacc,0xaaa,0x888,0x666,0xeee}
W,H=1024,512

def belongs(layer,side,x,y,rgba,extended=False):
    if not rgba[3]: return False
    if layer==3:
        # Original Scroll 3 consists of the two isolated animals and
        # their ground shadows. Clip to their respective half-plane.
        return 320<=y<464 and (x<640 if side==0 else x>=640)
    # Mirror about x=639.5; do not select the gray wall to the left
    # of the rear animal. The extended bounds include trumpet poses.
    xx=x if side==0 else 1279-x
    if not (320 if extended else 336)<=y<432: return False
    allowed=((y>=336 and 384<=xx<512) or (416<=y and 368<=xx<384) or
             (368<=y<400 and 512<=xx<528))
    if extended: allowed=allowed or (320<=y<416 and 512<=xx<560)
    rgb=(rgba[0]//17)*256+(rgba[1]//17)*16+rgba[2]//17
    return allowed and rgb in REAR_COLORS

def split_image(pixels,layer,side,extended=False):
    out=bytearray(len(pixels)); mask=bytearray(W*H)
    # Restrict work to the elephant's native region.
    for y in range(320,464):
        for x in range(0,640) if side==0 else range(640,W):
            k=y*W+x; pos=k*4
            q=pixels[pos:pos+4]
            if belongs(layer,side,x,y,q,extended):
                mask[k]=1; out[pos:pos+4]=q
    if layer==2:
        # Remove isolated matching-color specks (e.g. pillar glints).
        # The elephant's gold/skin pixels form one eight-connected body.
        remaining={i for i,v in enumerate(mask) if v}
        largest=set()
        while remaining:
            seed=remaining.pop(); group={seed}; stack=[seed]
            while stack:
                q=stack.pop(); x=q%W; y=q//W
                for dy in (-1,0,1):
                    for dx in (-1,0,1):
                        if not (0<=x+dx<W and 0<=y+dy<H): continue
                        n=q+dy*W+dx
                        if n in remaining:
                            remaining.remove(n); group.add(n); stack.append(n)
            if len(group)>len(largest): largest=group
        for i,v in enumerate(mask):
            if v and i not in largest: mask[i]=0; out[i*4:i*4+4]=bytes(4)
    return out,mask

def crop_pixels(pix,box):
    x,y,w,h=box
    return b"".join(pix[((y+j)*W+x)*4:((y+j)*W+x+w)*4] for j in range(h))

def bounds(mask):
    pts=[(i%W,i//W) for i,v in enumerate(mask) if v]
    if not pts: raise ValueError("Empty elephant mask")
    x=min(x for x,y in pts); y=min(y for x,y in pts)
    return x,y,max(a for a,b in pts)-x+1,max(b for a,b in pts)-y+1

def clear_owned(original,mask):
    bg=bytearray(original)
    for k,v in enumerate(mask):
        if v: bg[k*4:k*4+4]=b"\0"*4
    return bg

def restore_matching_donors(original,bg,mask):
    """Restore only pixels on which matching visible same-column tiles agree.

    No artist-authored or external pixels. Fully occluded tiles with
    no matching evidence remain marked unknown, not silently invented.
    """
    unknown=bytearray(mask)
    for y in range(320,432,16):
        for x in range(0,W,16):
            ids=[(y+j)*W+x+i for j in range(16) for i in range(16)]
            cut=[k for k,i in enumerate(ids) if mask[i]]
            if not cut or len(cut)>224: continue
            visible=[k for k in range(256) if not mask[ids[k]]]
            choices=[]
            for yy in range(0,H,16):
                donor=[(yy+j)*W+x+i for j in range(16) for i in range(16)]
                if any(mask[i] for i in donor): continue
                if all(original[4*ids[k]:4*ids[k]+4]==original[4*donor[k]:4*donor[k]+4]
                       for k in visible):
                    choices.append(donor)
            if not choices: continue
            for k in cut:
                c=original[4*choices[0][k]:4*choices[0][k]+4]
                if c[3] and all(original[4*d[k]:4*d[k]+4]==c for d in choices):
                    i=ids[k]; bg[4*i:4*i+4]=c; unknown[i]=0
    return unknown

def extract_elephants(folder,actors,maps,entries,original,g):
    from scene_export import save,frame_tiles,stamp,SIZE
    from stage_extract import tile_rgba
    separated=[]; scenery={}; covered={}
    for layer in (2,3):
        records=[a for a in actors if a["selector"]==7 and a["subselector"] in
                 ((1,2) if layer==2 else (3,4))]
        if len(records)!=2: raise ValueError("Missing native elephant children")
        base=original[layer]; union=bytearray(W*H)
        revealed={}; conflicts=set()
        for side,actor in enumerate(records):
            idx=actor["index"]; size=SIZE[layer]
            dst=folder/"actors"/f"{idx:03d}"; dst.mkdir(parents=True,exist_ok=True)
            resting,mask=split_image(base,layer,side)
            box=bounds(mask); x,y,w,h=box
            save(dst/"initial.png",crop_pixels(resting,box),w,h)
            for i,v in enumerate(mask): union[i]|=v
            # Reconstruct each full pose from the native initial map plus
            # the original tile replacement, then apply pixel ownership.
            count=0; sequences={}
            origin=(actor["x"]//size,((~actor["y"])&511)//size)
            for state,clip in actor["clips"].items():
                frames=[]
                for f,frame in enumerate(clip["frames"]):
                    pose=bytearray(base)
                    for tx,ty,t,a in frame_tiles(frame,layer,origin,entries[layer]):
                        px=(origin[0]+tx)*size; py=(origin[1]+ty)*size
                        stamp(pose,W,H,tile_rgba(g,layer,t,a,maps[layer]["palette_words"]),
                              size,size,px,py)
                    rgba,m=split_image(pose,layer,side,True)
                    if layer==2:
                        # Other genuine native poses reveal some background
                        # pixels occluded in the resting pose.
                        for i,v in enumerate(mask):
                            if not v or m[i]: continue
                            q=bytes(pose[i*4:i*4+4])
                            if not q[3]: continue
                            if i in revealed and revealed[i]!=q: conflicts.add(i)
                            else: revealed[i]=q
                    b=bounds(m); name=f"{state}_{f:03d}.png"
                    save(dst/name,crop_pixels(rgba,b),b[2],b[3])
                    frames.append(dict(file=name,x=b[0],y=b[1],width=b[2],height=b[3],
                                       pc=frame["pc"],ticks=frame["ticks"],flags=frame["flags"],
                                       next=frame["next"]))
                    count+=1
                manifest=dict(state=state,loop_target=clip["loop_target"],frames=frames,
                              rendering="full isolated actor pose, native layer coordinates")
                (dst/f"{state}.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
                sequences[state]=f"actors/{idx:03d}/{state}.json"
            separated.append(dict(actor=idx,classification="stateful",layer=layer,
                native_x=actor["x"],native_y=actor["y"],scroll_attachment=actor["scroll"],
                depth=actor["depth"],x=x,y=y,width=w,height=h,file=f"actors/{idx:03d}/initial.png",
                matched_pixels=sum(mask),status="full pose isolated by pixel ownership",
                clips=sequences,transition=actor.get("transition"),frame_count=count))
        bg=clear_owned(base,union)
        unknown=restore_matching_donors(base,bg,union) if layer==2 else bytearray(W*H)
        donor_count=sum(union)-sum(unknown) if layer==2 else 0
        for i,q in revealed.items():
            if i not in conflicts:
                bg[i*4:i*4+4]=q; unknown[i]=0
        # This mask marks genuinely obscured pixels, not lost visible scenery.
        rgba=bytearray(W*H*4)
        for i,v in enumerate(unknown):
            if v: rgba[i*4:i*4+4]=bytes((255,0,255,255))
        save(folder/f"occluded_scroll{layer}.png",rgba,W,H)
        scenery[layer]=bg
        covered[layer]=dict(actor_pixels=sum(union),unresolved_occluded_pixels=sum(unknown),
                            restored_donor_pixels=donor_count,
                            native_pose_revealed_pixels=len(revealed)-len(conflicts))
        # Pixel-level recomposition: actor silhouettes over cleared source
        # exactly recover the initial image; donor fills may be hidden.
        for i,v in enumerate(union):
            if not v and bg[i*4:i*4+4]!=base[i*4:i*4+4]:
                raise ValueError("Visible scenery was changed")
    return separated,scenery,covered

"""Ken stage: fixed OBJ scenery, native crowd/flag patches, boat motion.

SF2HF World 921209. The boat's hull and crowd are in Scroll 3; selector
03 adds an independent OBJ effect and drives that layer's vertical offset.
Never merge the boat effect or the interactive barrel into static art.
"""
import json
import struct
from export_png import encode_png

def word(p,a): return struct.unpack_from(">H",p,a)[0]

def describe_ken(p,g,folder,records):
    from blanka_stage import export_static
    if len(records)!=14:
        raise ValueError("Ken spawn table mismatch")
    for actor in records:
        if actor["pool"]==8 and actor["selector"]==1 and actor["subselector"] in (10,11):
            export_static(p,g,folder,actor,stage=4)
        elif actor["pool"]==8 and actor["selector"]==3:
            actor["classification"]="stateful"
            actor["status"]="native boat OBJ effect and scroll-3 bobbing"
            actor["native_script"]="0x1ddc6"
            actor["transition"]={"handler":"0x1dd70","random_mask":"0x74f6",
                "scroll3_y_offset":"animation_flags & 15",
                "timing":"random handler branches between ticking the action and drawing/updating YOff"}
        elif actor["pool"]==6:
            actor["status"]="interactive breakable prop; native image and damage states unresolved"

def boat_sprite(p,g,addr):
    n,attr,dim,ox,oy=struct.unpack_from(">3H2h",p,addr)
    if not n:
        return 1,1,0,0,bytes(4)
    if n!=30 or attr!=0x1e or dim!=35 or ox!=0 or oy!=16:
        raise ValueError("Unexpected Ken boat image descriptor")
    coord=0xa1284+word(p,0xa1284+dim*2)
    tiles=[]
    for i in range(n):
        t=word(p,addr+10+2*i)
        x,y=struct.unpack_from(">hh",p,coord+4*i)
        if t: tiles.append((t,x-ox,y+oy))
    left=min(x for t,x,y in tiles); top=min(y for t,x,y in tiles)
    width=max(x for t,x,y in tiles)+16-left
    height=max(y for t,x,y in tiles)+16-top
    pixels=bytearray(width*height*4)
    palette=struct.unpack_from(">256H",p,0xadc80+4*0x200)
    for t,x,y in tiles:
        if t>=0x9000: raise ValueError("Invalid boat OBJ code")
        for yy in range(16):
            for xx in range(16):
                k=yy*16+(xx^7)
                pen=(g[t*128+k//2]>>((k%2)*4))&15
                if not pen: continue
                rgb=palette[(0x1e-16)*16+(pen^15)]
                pos=((y-top+yy)*width+x-left+xx)*4
                pixels[pos:pos+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    return width,height,left,top,bytes(pixels)

def export_ken(p,g,folder,maps,entries,original,actors):
    from blanka_stage import export_regions
    results=export_regions(p,g,folder,maps,entries,original,actors,selector=5,expected=8)
    boat=next(a for a in actors if a["pool"]==8 and a["selector"]==3)
    idx=boat["index"]
    dest=folder/"actors"/f"{idx:03d}"
    dest.mkdir(parents=True,exist_ok=True)
    pc=0x1ddc6; seen=set(); frames=[]
    while pc not in seen:
        if len(frames)>=8: raise ValueError("Unexpected Ken boat action length")
        seen.add(pc)
        ticks,flags,image=struct.unpack_from(">HHI",p,pc)
        w,h,left,top,rgba=boat_sprite(p,g,image)
        name=f"boat_{len(frames):03d}.png"
        (dest/name).write_bytes(encode_png(rgba,w,h))
        nxt=struct.unpack_from(">I",p,pc+24)[0] if flags&0x8000 else pc+24
        frames.append(dict(file=name,pc=hex(pc),image=hex(image),ticks=ticks,flags=flags,
            next=hex(nxt),scroll3_y_offset=flags&15,
            x=boat["x"]+left,y=512-boat["y"]+top,width=w,height=h))
        pc=nxt
    if len(frames)!=8 or pc!=0x1ddc6:
        raise ValueError("Ken boat native animation chain mismatch")
    manifest=dict(state="fight",rendering="transparent OBJ plus native Scroll 3 YOff",
                  composite="alpha_over",loop_target=hex(pc),frames=frames,
                  timing=boat["transition"])
    (dest/"boat.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
    results.append(dict(actor=idx,classification="stateful",layer=3,
        status="native independent OBJ and scroll motion",native_x=boat["x"],native_y=boat["y"],
        scroll_attachment=boat["scroll"],contains_background=False,composite="alpha_over",
        clips={"fight":f"actors/{idx:03d}/boat.json"},transition=boat["transition"],frame_count=len(frames)))
    return results

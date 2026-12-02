"""Blanka native scenery actors, World 921209. No silhouette guesses."""
import struct,json
from pathlib import Path
from export_png import encode_png

def export_static(p,g,folder,actor,stage=2):
    sub=actor["subselector"]
    table=0x1cb18
    pc=table+struct.unpack_from(">H",p,table+2*sub)[0]
    ticks,flags,img=struct.unpack_from(">HHI",p,pc)
    count,attr,dim,ox,oy=struct.unpack_from(">3H2h",p,img)
    if (ticks,flags)!=(0xffff,0x8000) or not (stage==2 and 6<=sub<=9 or stage==4 and 10<=sub<=11 or stage==6 and sub==5):
        raise ValueError("Blanka fixed OBJ signature mismatch")
    paired=bool(count&0x8000);count&=0x7fff
    coord=0xa1284+struct.unpack_from(">H",p,0xa1284+2*dim)[0]
    tiles=[]
    if not paired and attr&0xff00:
        t=struct.unpack_from(">H",p,img+10)[0]
        x,y=struct.unpack_from(">hh",p,coord)
        nx,ny=((attr>>8)&15)+1,((attr>>12)&15)+1
        if nx*ny!=count: raise ValueError("OBJ block count mismatch")
        tiles=[((t&~15)+((t+i)&15)+16*j,attr&255,x+16*i-ox,y+16*j+oy)
               for j in range(ny) for i in range(nx)]
    else:
        # Native plain lists count nonzero tiles; zero entries still advance coordinates.
        for i in range(128 if stage==6 else count):
            if len(tiles)==count: break
            t=struct.unpack_from(">H",p,img+10+i*(4 if paired else 2))[0]
            a=struct.unpack_from(">H",p,img+12+i*4)[0] if paired else attr
            x,y=struct.unpack_from(">hh",p,coord+4*i)
            if t: tiles.append((t,a,x-ox,y+oy))
    if stage==6 and len(tiles)!=count: raise ValueError("Incomplete Zangief OBJ list")
    if not tiles or any(t>=0x9000 or not 16<=a&31<=31 or a&0xff00 for t,a,x,y in tiles):
        raise ValueError("Unsupported Blanka OBJ descriptor")
    left=min(t[2] for t in tiles);top=min(t[3] for t in tiles)
    width=max(t[2] for t in tiles)+16-left;height=max(t[3] for t in tiles)+16-top
    pix=bytearray(width*height*4);pal=struct.unpack_from(">256H",p,0xadc80+stage*0x200)
    for tile,a,x,y in tiles:
        for ty in range(16):
            for tx in range(16):
                sx=15-tx if a&32 else tx;sy=15-ty if a&64 else ty
                k=sy*16+(sx^7);pen=(g[tile*128+k//2]>>((k%2)*4))&15
                if not pen: continue
                rgb=pal[((a&31)-16)*16+(pen^15)]
                d=((y-top+ty)*width+x-left+tx)*4
                pix[d:d+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    name=f"static_prop_{actor['index']:03d}.png"
    (folder/name).write_bytes(encode_png(pix,width,height))
    actor["classification"]="static_verified"
    actor["static_evidence"]="selector 01 fixed-image subselector %d; no animation tick or position update"%sub
    actor["status"]="native stationary OBJ image extracted"
    actor["clips"]["static"]=dict(script=hex(pc),image=hex(img),file=name,width=width,height=height,
                                  origin_x=left,origin_y=top,tiles=tiles,ticks=ticks,flags=flags)

def export_regions(p,g,folder,maps,entries,original,actors,selector=8,expected=9):
    from scene_export import W,H,SIZE,LAYER,frame_tiles,stamp,save
    from stage_extract import tile_rgba
    results=[]
    for actor in actors:
        if actor["pool"]!=8 or actor["selector"]!=selector: continue
        idx=actor["index"];layer=LAYER[actor["scroll"]];size=SIZE[layer]
        dest=folder/"actors"/f"{idx:03d}";dest.mkdir(parents=True,exist_ok=True)
        clips={}
        for state,clip in actor["clips"].items():
            pos=actor.get("round_over_position",{}) if state=="round_over" else {}
            ox=pos.get("x",actor["x"]);oy=pos.get("y",actor["y"])
            origin=(ox//size,((~oy)&511)//size)
            frames=[]
            for i,f in enumerate(clip["frames"]):
                w,h=f["width"]*size,f["height"]*size
                x,y=origin[0]*size,origin[1]*size
                if not (0<=x<=W-w and 0<=y<=H-h): raise ValueError("Native region exceeds atlas")
                pix=bytearray(b"".join(original[layer][((y+j)*W+x)*4:((y+j)*W+x+w)*4] for j in range(h)))
                writes=[]
                for tx,ty,t,a in frame_tiles(f,layer,origin,entries[layer]):
                    stamp(pix,w,h,tile_rgba(g,layer,t,a,maps[layer]["palette_words"]),size,size,tx*size,ty*size)
                    writes.append([tx,ty,t,a])
                name=f"native_{state}_{i:03d}.png";save(dest/name,pix,w,h)
                frames.append(dict(file=name,rect=[x,y,w,h],ticks=f["ticks"],pc=f["pc"],next=f["next"],flags=f["flags"],tile_writes=writes))
            manifest=dict(state=state,layer=layer,composite="replace_rgba",contains_background=True,
                          loop_target=clip["loop_target"],native_anchor=[ox,oy],frames=frames)
            name=f"{state}.json";(dest/name).write_text(json.dumps(manifest,indent=2),encoding="utf-8")
            clips[state]=f"actors/{idx:03d}/{name}"
        results.append(dict(actor=idx,classification="stateful",layer=layer,status="native mixed background region",
                            native_x=actor["x"],native_y=actor["y"],scroll_attachment=actor["scroll"],
                            contains_background=True,composite="replace_rgba",clips=clips,transition=actor.get("transition"),
                            **({"child_spawn":actor["child_spawn"]} if "child_spawn" in actor else {}),
                            frame_count=sum(len(v["frames"]) for v in actor["clips"].values())))
    if len(results)!=expected: raise ValueError(f"Expected {expected} native animation regions")
    return results

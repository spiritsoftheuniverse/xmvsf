"""E. Honda stage native effects, SF2HF World 921209.

Preserve original mixed tile writes rather than removing scenery.
All anchors are native ROM addresses, not World Warrior addresses.
"""
import json,struct
from pathlib import Path

def w(p,a): return struct.unpack_from(">H",p,a)[0]
def l(p,a): return struct.unpack_from(">I",p,a)[0]

def describe_honda(p,records,folder):
    assert len(records)==11
    for a in records:
        sel,sub=a["selector"],a["subselector"]
        if sel==1:
            pc=0x1cb18+w(p,0x1cb18+sub*2)
            a["native_script"]=hex(pc)
            if sub==0:
                a["classification"]="stateful"
                a["status"]="post-round OBJ palette override sequence; image extraction pending"
                a["transition"]={"trigger":"fight_over","ticks_per_step":10,
                    "palette_banks":list(struct.unpack_from(">8H",p,0x1cbae))}
            else:
                a["status"]="native OBJ stage image; static classification and assembly pending"
        elif sel==9:
            a["status"]="bathwater controller: OBJ effects plus native Scroll 2 strips"
            a["native_script"]="0x1fc30"
            a["transition"]={"delay_ticks":[60,120,60,120,120,60,180,120],
                             "active_ticks":50,"child_selector":14}
        elif sel==10:
            a["status"]="post-round mural replacement; child OBJ effects pending"
            a["transition"]={"trigger":"fight_over","child_subselectors":[14,15]}
        elif sel==11:
            a["status"]="falling droplet OBJ actor; native script and trajectory pending assembly"
            a["classification"]="stateful"
            a["native_script_table"]="0x20054"
            a["transition"]={"delay_ticks":[60,120,180,240,240,180,120,60],
                "vertical_acceleration":-24,"terminal_velocity":-1024,
                "native_drop_distance":a["step"]}

def export_honda(p,g,folder,maps,entries,original,actors):
    from scene_export import save,stamp,frame_tiles,W,H
    from stage_extract import tile_rgba
    folder=Path(folder); dest=folder/"native_effects";dest.mkdir(exist_ok=True)
    result={"reference":"https://www.spriters-resource.com/arcade/streetfighter2/asset/27199/",
            "format":"native background replacements; no pixel masks","effects":[]}
    # Native action 09 writes 21 tile codes without changing attributes.
    a=next(a for a in actors if a["selector"]==9)
    x,y=a["x"]//16,((~a["y"])&511)//16
    frames=[]
    for n in range(4):
        ptr=0x1fd92+w(p,0x1fd92+2*n)
        codes=struct.unpack_from(">21H",p,ptr)
        pix=bytearray(336*16*4);writes=[]
        for i,code in enumerate(codes):
            pos=(x+i,y)
            if pos not in entries[2]: raise ValueError("Water strip outside native map")
            attr=entries[2][pos][1]
            stamp(pix,336,16,tile_rgba(g,2,code+0x2800,attr,maps[2]["palette_words"]),16,16,i*16,0)
            writes.append([i,0,code+0x2800,attr])
        name=f"water_{n:02d}.png";save(dest/name,pix,336,16)
        frames.append(dict(file=name,source=hex(ptr),rect=[x*16,y*16,336,16],tile_writes=writes))
    result["effects"].append(dict(actor=a["index"],name="bathwater",layer=2,composite="replace_rgba",
        frames=frames,trigger="native action 09 animation flags",timing_status="OBJ script timing still pending"))
    # Native action 0A, direct 8-byte scroll action (not a pointer table).
    a=next(a for a in actors if a["selector"]==10)
    x,y=a["x"]//32,((~a["y"])&511)//32
    pc=0x1fe9e;seen=set();frames=[]
    while pc not in seen:
        if len(frames)>=16: raise ValueError("Invalid Honda mural chain")
        seen.add(pc);ticks,flags,image=struct.unpack_from(">HHI",p,pc)
        width,height,attrs=struct.unpack_from(">3H",p,image)
        if (width,height,attrs)!=(3,3,1): raise ValueError("Unexpected mural image format")
        words=list(struct.unpack_from(">18H",p,image+6))
        frame=dict(width=width,height=height,explicit_attributes=True,words=words)
        pix=bytearray(96*96*4)
        for yy in range(96):
            src=((y*32+yy)*W+x*32)*4
            pix[yy*384:(yy+1)*384]=original[3][src:src+384]
        writes=[]
        for tx,ty,t,attr in frame_tiles(frame,3,(x,y),entries[3]):
            stamp(pix,96,96,tile_rgba(g,3,t,attr,maps[3]["palette_words"]),32,32,tx*32,ty*32)
            writes.append([tx,ty,t,attr])
        name=f"mural_{len(frames):02d}.png";save(dest/name,pix,96,96)
        nxt=l(p,pc+8) if flags&0x8000 else pc+8
        frames.append(dict(file=name,rect=[x*32,y*32,96,96],pc=hex(pc),ticks=ticks,
            flags=flags,next=hex(nxt),tile_writes=writes))
        pc=nxt
    result["effects"].append(dict(actor=a["index"],name="round_over_mural",layer=3,
        composite="replace_rgba",trigger="fight_over",loop_target=hex(pc),frames=frames))
    (dest/"effects.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    return {"manifest":"native_effects/effects.json","water_patterns":4,"mural_frames":len(frames),
            "remaining":"OBJ palette-cycle images, falling droplets, splash children, scene composition"}

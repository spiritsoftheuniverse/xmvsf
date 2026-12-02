"""Chun-Li's SF2HF 921209 stage: mixed scroll animations and separate OBJ actors.

The cyclist controller spawns a moving rider and a shadow child. Their
palette is overridden by the native controller. Selector 33 subselector
5 uses a fixed sprite but randomizes X; never bake it into scenery.
"""
import json, struct
from export_png import encode_png

def word(p,a): return struct.unpack_from(">H",p,a)[0]
def long(p,a): return struct.unpack_from(">I",p,a)[0]

def describe_chun(p,records):
    if len(records)!=11: raise ValueError("Chun-Li spawn table mismatch")
    for a in records:
        if a["selector"]==2 and a["subselector"]==0 and a["pool"]==8:
            a["classification"]="controller"
            a["status"]="native bicycle and shadow controller"
            a["spawn"]={"rider_subselector":1,"shadow_subselector":255,
                "delay_ticks":list(struct.unpack_from(">8H",p,0x1d7d4)),
                "max_active":3,"palette_choices":list(struct.unpack_from(">8H",p,0x1d878)),
                "relative_spawn_x":[464,-80],"direction_random":True,
                "velocity_words":list(struct.unpack_from(">2h",p,0x1d900))+list(struct.unpack_from(">2h",p,0x1d904)),
                "native_y":64,"depth":64,"scroll":0,
                "shadow_offset_y":64,"shadow_offset_x":[-8,8]}
        elif a["selector"]==0x33 and a["subselector"]==5 and a["pool"]==8:
            a["classification"]="stateful"
            a["status"]="random-position foreground OBJ; independent"
            a["x_offsets"]=list(struct.unpack_from(">16h",p,0x4f174))

def image(p,g,addr,bank):
    count,attr,dim,ox,oy=struct.unpack_from(">3H2h",p,addr)
    if count not in (2,26) or attr not in (0,11) or dim not in (11,42,50) or ox or oy:
        raise ValueError("Unexpected Chun-Li OBJ image")
    coord=0xa1284+word(p,0xa1284+dim*2)
    tiles=[]
    for i in range(128):
        if len(tiles)==count: break
        tile=word(p,addr+10+2*i)
        x,y=struct.unpack_from(">hh",p,coord+4*i)
        if tile: tiles.append((tile,x,y))
    if len(tiles)!=count or any(t>=0x9000 for t,x,y in tiles):
        raise ValueError("Invalid native OBJ tile list")
    left=min(x for t,x,y in tiles); top=min(y for t,x,y in tiles)
    width=max(x for t,x,y in tiles)+16-left
    height=max(y for t,x,y in tiles)+16-top
    # Native palette initialization copies common banks 0..15 from ADA80,
    # followed by the stage-specific banks 16..31 from ADC80.
    palette_addr=0xada80+bank*32 if bank<16 else 0xadc80+5*0x200+(bank-16)*32
    palette=struct.unpack_from(">16H",p,palette_addr)
    pixels=bytearray(width*height*4)
    for t,x,y in tiles:
        for yy in range(16):
            for xx in range(16):
                k=yy*16+(xx^7)
                pen=(g[t*128+k//2]>>((k%2)*4))&15
                if not pen: continue
                rgb=palette[pen^15]
                d=((y-top+yy)*width+x-left+xx)*4
                pixels[d:d+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    return dict(width=width,height=height,origin_x=left,origin_y=top,
                image=hex(addr),palette_bank=bank,tiles=tiles),pixels

def save_image(p,g,dest,name,addr,bank):
    info,pixels=image(p,g,addr,bank)
    (dest/name).write_bytes(encode_png(pixels,info["width"],info["height"]))
    return dict(file=name,**info)

def write(dest,name,data):
    (dest/name).write_text(json.dumps(data,indent=2),encoding="utf-8")

def export_chun(p,g,folder,maps,entries,original,actors):
    from blanka_stage import export_regions
    results=export_regions(p,g,folder,maps,entries,original,actors,selector=21,expected=8)
    controller=next(a for a in actors if a["selector"]==2 and a["subselector"]==0)
    idx=controller["index"];dest=folder/"actors"/f"{idx:03d}"
    dest.mkdir(parents=True,exist_ok=True)
    # Six 24-byte rider action records, last branches back to first.
    rider=[];pc=0x1d98a;seen=set()
    while pc not in seen:
        if len(rider)>=6: raise ValueError("Unexpected cyclist chain")
        seen.add(pc)
        ticks,flags,addr=struct.unpack_from(">HHI",p,pc)
        if ticks!=8: raise ValueError("Unexpected cyclist frame timing")
        variants=[save_image(p,g,dest,f"rider_{len(rider):02d}_pal{bank}.png",addr,bank)
                  for bank in (29,30,31)]
        nxt=long(p,pc+24) if flags&0x8000 else pc+24
        rider.append(dict(pc=hex(pc),ticks=ticks,flags=flags,next=hex(nxt),variants=variants))
        pc=nxt
    if len(rider)!=6 or pc!=0x1d98a: raise ValueError("Cyclist loop mismatch")
    shadows=[]; table=0x1dc3a
    for sub in range(8):
        pc=table+word(p,table+2*sub)
        ticks,flags,addr=struct.unpack_from(">HHI",p,pc)
        if (ticks,flags)!=(8,0x8000) or long(p,pc+24)!=pc:
            raise ValueError("Unexpected shadow record")
        variants=[save_image(p,g,dest,f"shadow_{sub:02d}_pal{bank}.png",addr,bank)
                  for bank in (29,30,31)]
        shadows.append(dict(subselector=sub,pc=hex(pc),ticks=ticks,flags=flags,variants=variants))
    manifest=dict(rendering="independent transparent OBJ rider and shadow; never merge",
                  composite="alpha_over",spawn=controller["spawn"],rider_frames=rider,
                  loop_target="0x1d98a",shadow_choices=shadows)
    write(dest,"bicycles.json",manifest)
    results.append(dict(actor=idx,classification="controller",status="native independent OBJ controller",
                        contains_background=False,composite="alpha_over",
                        clips={"rider":f"actors/{idx:03d}/bicycles.json"},frame_count=len(rider)+len(shadows)))
    for a in actors:
        if not(a["selector"]==0x33 and a["subselector"]==5): continue
        idx=a["index"];dest=folder/"actors"/f"{idx:03d}";dest.mkdir(parents=True,exist_ok=True)
        pc=0x4f1a0+word(p,0x4f1a0+10)
        ticks,flags,addr=struct.unpack_from(">HHI",p,pc)
        if (ticks,flags,addr)!=(0xffff,0x8000,0x4f2a0):
            raise ValueError("Random-position OBJ signature mismatch")
        info=save_image(p,g,dest,"initial.png",addr,11)
        info.update(native_x=a["x"],native_y=a["y"],x=a["x"]+info["origin_x"],
                    y=512-a["y"]+info["origin_y"],x_offsets=a["x_offsets"],pc=hex(pc),
                    ticks=ticks,flags=flags,depth=a["depth"],scroll_attachment=a["scroll"])
        write(dest,"position.json",info)
        results.append(dict(actor=idx,classification="stateful",status="native randomized OBJ",
            contains_background=False,composite="alpha_over",file=f"actors/{idx:03d}/initial.png",
            native_x=a["x"],native_y=a["y"],scroll_attachment=a["scroll"],depth=a["depth"],
            clips={"position":f"actors/{idx:03d}/position.json"},frame_count=1))
    return results

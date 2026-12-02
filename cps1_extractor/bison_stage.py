"""M. Bison Thailand stage, SF2HF World 921209.

Six native Scroll 3 actors; two destructible Scroll 1 statues and their
collision proxies. Native pixels only. Keep mixed replacement regions
intact and never merge the interactive statues or their debris.
"""
import struct,json
from export_png import encode_png

def w(p,a): return struct.unpack_from(">H",p,a)[0]
def l(p,a): return struct.unpack_from(">I",p,a)[0]

def describe_bison(p,records):
    from stage_actors import scroll_clip
    if len(records)!=8: raise ValueError("Bison spawn count mismatch")
    for a in records:
        if a["pool"]==8 and a["selector"]==13:
            sub=a["subselector"]
            a["clips"]={"fight":scroll_clip(p,0x209b8,sub)}
            if sub==3:
                a["clips"]["statue_broken"]=scroll_clip(p,0x20b4e,a["step"])
                a["transition"]=dict(trigger="statue_broken",statue_index=a["step"],native_flag="A5+0x802E+step")
            else:
                # HF handler 209DC reads SubSel, NOT Step as in WW C reference.
                a["clips"]["round_over"]=scroll_clip(p,0x209ec,sub)
                a["transition"]=dict(trigger="fight_over",native_flag="A5+0x0AD1")
            a["status"]="native scroll animation chains decoded"
        elif a["pool"]==6 and a["selector"]==3:
            a["classification"]="interactive"
            a["status"]="native statue collision proxy and destruction controller"
            a["transition"]=dict(trigger="decor_energy_negative",child_selector=0x18,
                statue_index=a["subselector"],reaction_flag="A5+0x802E+subselector",
                debris_selector=0x17,debris_count=15,patch_source="0x2407e",
                patch_gate="native camera X test at 0x24058")

def debris_image(p,g,addr):
    n,attr,dim,ox,oy=struct.unpack_from(">3H2h",p,addr)
    if n!=1 or attr not in (0x1f,0x11f) or dim not in (41,42) or ox or oy:
        raise ValueError("Unexpected Bison debris image")
    t=w(p,addr+10)
    coord=0xa1284+w(p,0xa1284+dim*2)
    x,y=struct.unpack_from(">hh",p,coord)
    nx,ny=((attr>>8)&15)+1,((attr>>12)&15)+1
    width,height=nx*16,ny*16
    pix=bytearray(width*height*4)
    pal=struct.unpack_from(">16H",p,0xadc80+8*0x200+15*32)
    tiles=[]
    for j in range(ny):
        for i in range(nx):
            tile=(t&~15)+((t+i)&15)+16*j
            if tile>=0x9000: raise ValueError("Invalid debris tile")
            tiles.append([tile,i*16,j*16])
            for yy in range(16):
                for xx in range(16):
                    k=yy*16+(xx^7);pen=(g[tile*128+k//2]>>((k%2)*4))&15
                    if not pen: continue
                    rgb=pal[pen^15]
                    d=((j*16+yy)*width+i*16+xx)*4
                    pix[d:d+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    return dict(width=width,height=height,origin_x=x,origin_y=y,image=hex(addr),
                palette_bank=31,tiles=tiles),pix

def export_bison(p,g,folder,maps,entries,original,actors):
    from blanka_stage import export_regions
    from scene_export import W,H,stamp,save
    from stage_extract import tile_rgba
    results=export_regions(p,g,folder,maps,entries,original,actors,selector=13,expected=6)
    # Action 18 writes 8 columns x 17 rows (D3 outer, D4 inner)
    # from 0x2407E. The native anchor is (0x144/0x344,0xE4).
    debris=folder/"actors"/"statue_debris";debris.mkdir(parents=True,exist_ok=True)
    variants=[]
    for sub in range(5):
        pc=0x20f98+w(p,0x20f98+2*sub)
        ticks,flags,addr=struct.unpack_from(">HHI",p,pc)
        if (ticks,flags)!=(0xffff,0x8000) or l(p,pc+24)!=pc:
            raise ValueError("Unexpected statue debris script")
        info,pix=debris_image(p,g,addr)
        name=f"fragment_{sub:02d}.png";save(debris/name,pix,info["width"],info["height"])
        variants.append(dict(file=name,subselector=sub,pc=hex(pc),**info))
    (debris/"debris.json").write_text(json.dumps(dict(variants=variants,
        selector=23,spawn_count=15,child_scroll=2,spawn_offset=[20,-64],
        motion="native random velocity, acceleration and bounce; simulation pending"),indent=2),encoding="utf-8")
    for a in actors:
        if a["pool"]!=6 or a["selector"]!=3: continue
        idx=a["index"];sub=a["subselector"]
        x0,y0=0x144+sub*0x200,0xe4
        x,y=(x0//8)*8,((~y0)&511)//8*8
        dest=folder/"actors"/f"{idx:03d}";dest.mkdir(parents=True,exist_ok=True)
        width,height=64,136
        base=bytearray(b"".join(original[1][((y+j)*W+x)*4:((y+j)*W+x+width)*4] for j in range(height)))
        broken=bytearray(base);writes=[]
        for tx in range(8):
            for ty in range(17):
                t,attr=struct.unpack_from(">HH",p,0x2407e+(tx*17+ty)*4)
                if t&0x8000: continue
                stamp(broken,width,height,tile_rgba(g,1,t+0x4000,attr,maps[1]["palette_words"]),
                      8,8,tx*8,ty*8)
                writes.append([tx,ty,t+0x4000,attr])
        save(dest/"intact_patch.png",base,width,height)
        save(dest/"broken_patch.png",broken,width,height)
        # Full statue context includes the lower body and pedestal.
        # Crop native silhouette region without altering the original atlas.
        box=[x-16,y-8,96,200]
        bx,by,bw,bh=box
        full=bytearray(b"".join(original[1][((by+j)*W+bx)*4:((by+j)*W+bx+bw)*4] for j in range(bh)))
        save(dest/"intact.png",full,bw,bh)
        stamp(full,bw,bh,broken,width,height,x-bx,y-by)
        save(dest/"broken.png",full,bw,bh)
        manifest=dict(layer=1,composite="replace_rgba",rect=[x,y,width,height],
            states={"intact":"intact_patch.png","broken":"broken_patch.png"},
            full_context_rect=box,full_context_states={"intact":"intact.png","broken":"broken.png"},
            tile_writes=writes,transition=a["transition"],debris="../statue_debris/debris.json")
        (dest/"statue.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
        results.append(dict(actor=idx,classification="interactive",layer=1,
            status="native interactive statue region",contains_background=False,composite="replace_rgba",
            native_x=a["x"],native_y=a["y"],scroll_attachment=a["scroll"],depth=a["depth"],
            clips={"destruction":f"actors/{idx:03d}/statue.json"},transition=a["transition"],frame_count=2))
    return results

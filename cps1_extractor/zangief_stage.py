"""Zangief's native 921209 stage: fixed OBJ and the spectator animation."""
import struct

def describe_zangief(p,g,folder,records):
    from blanka_stage import export_static
    if len(records)!=3: raise ValueError("Zangief spawn count mismatch")
    for a in records:
        if a["pool"]==8 and a["selector"]==1 and a["subselector"]==5:
            export_static(p,g,folder,a,stage=6)
        elif a["pool"]==8 and a["selector"]==4 and a["subselector"]==0:
            # Handler 1DFC0 selects 1E1A0 for subselector zero.
            pc=0x1e1a0; seen=set(); frames=[]
            while pc not in seen:
                if len(frames)>=3: raise ValueError("Unexpected Zangief action chain")
                seen.add(pc)
                ticks,flags,img=struct.unpack_from(">HHI",p,pc)
                width,height,attrs=struct.unpack_from(">3H",p,img)
                if (ticks,width,height,attrs)!=(12,8,10,0):
                    raise ValueError("Zangief native scroll image mismatch")
                words=list(struct.unpack_from(">80H",p,img+6))
                nxt=struct.unpack_from(">I",p,pc+8)[0] if flags&0x8000 else pc+8
                frames.append(dict(pc=hex(pc),ticks=ticks,flags=flags,image=hex(img),
                    width=width,height=height,explicit_attributes=False,words=words,next=hex(nxt)))
                pc=nxt
            if len(frames)!=3 or pc!=0x1e1a0: raise ValueError("Zangief loop mismatch")
            a["classification"]="stateful"
            a["status"]="native spectator animation decoded"
            a["clips"]["fight"]=dict(start="0x1e1a0",loop_target=hex(pc),frames=frames,
                                    format="native scroll image patch")
            a["transition"]=dict(trigger="fight_over",native_flag="A5+0x0AD1",
                ticks_per_frame=12,round_over_ticks_per_frame=6,
                behavior="same loop, action tick called twice per frame after round")

def export_zangief(p,g,folder,maps,entries,original,actors):
    from blanka_stage import export_regions
    return export_regions(p,g,folder,maps,entries,original,actors,selector=4,expected=1)

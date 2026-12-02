"""SF2HF World 921209 stage actors, scenery OBJ images and native state clips.

References: dasi/sf2ww FistBlue/lib.c setup_stage_actions, actions/actions.c
(selectors 0, 6, 19), sprite.c and gfxlib.c. All addresses below relocated
and checked against the HF ROM, not copied from World Warrior.
"""
import json
import struct
from pathlib import Path
from export_png import encode_png

SPAWN_TABLE=0xa3a20
DISPATCH=0x1c76a
COORD_TABLE=0xa1284
OBJ_PALETTE=0xadc80
COUNTS=(3,11,18,8,14,11,3,3,8,2,25,17)
NAMES=("Ryu","E_Honda","Blanka","Guile","Ken","Chun_Li","Zangief","Dhalsim","M_Bison","Sagat","Balrog","Vega")

def w(p,a): return struct.unpack_from(">H",p,a)[0]
def l(p,a): return struct.unpack_from(">I",p,a)[0]
def lookup(p,table,sub): return table+w(p,table+sub*2)

def actors(p,stage):
    ptr=l(p,SPAWN_TABLE+stage*4)
    count=w(p,ptr)+1
    if count!=COUNTS[stage] or ptr+2+12*count!=l(p,SPAWN_TABLE+4*(stage+1)):
        raise ValueError(f"Stage {stage} actor table mismatch")
    out=[]
    for i in range(count):
        pool,sub,sel,step,scroll,user,depth,x,y=struct.unpack_from(">6B3H",p,ptr+2+i*12)
        if pool not in (4,6,8,12): raise ValueError("Unknown native actor pool")
        out.append(dict(index=i,record=hex(ptr+2+i*12),pool=pool,selector=sel,subselector=sub,
                        step=step,scroll=scroll,user=user,depth=depth,x=x,y=y,
                        handler=hex(l(p,DISPATCH+4*sel)) if pool==8 else None,
                        clips={},status="spawn record verified; animation unresolved"))
    return out

def scroll_clip(p,table,sub):
    start=lookup(p,table,sub)
    a=start
    seen=set()
    frames=[]
    while a not in seen:
        if a<0 or a+12>len(p) or len(frames)>=256: raise ValueError("Invalid animation chain")
        seen.add(a)
        ticks,flags,image=struct.unpack_from(">HHI",p,a)
        if image+6>len(p) or not ticks: raise ValueError("Invalid scroll frame")
        width,height,attrs=struct.unpack_from(">3H",p,image)
        if not (1<=width<=64 and 1<=height<=64 and attrs in (0,1)): raise ValueError("Unknown scroll image")
        words=struct.unpack_from(">"+str(width*height*(1+attrs))+"H",p,image+6)
        next_pc=l(p,a+8) if flags&0x8000 else a+8
        frames.append(dict(pc=hex(a),ticks=ticks,flags=flags,image=hex(image),width=width,height=height,
                           explicit_attributes=bool(attrs),words=list(words),next=hex(next_pc)))
        a=next_pc
    return dict(table=hex(table),start=hex(start),loop_target=hex(a),format="native scroll image patch",frames=frames)

def obj_image(p,g,stage,addr,folder,name):
    count,attr,dim,ox,oy=struct.unpack_from(">5H",p,addr)
    # Verified stationary OBJ descriptors: plain tile lists or CPS1 blocks.
    bank=attr&31
    if not (0<count<=256 and 16<=bank<=31 and not (attr&0xe0) and dim<128 and ox==0 and oy==0):
        raise ValueError("Unsupported OBJ descriptor")
    coords=lookup(p,COORD_TABLE,dim)
    tiles=[]
    if attr&0xff00:
        nx=((attr>>8)&15)+1; ny=((attr>>12)&15)+1
        t=w(p,addr+10)
        x,y=struct.unpack_from(">hh",p,coords)
        if nx*ny!=count: raise ValueError("Unexpected native OBJ block count")
        tiles=[((t&~15)+((t+xx)&15)+16*yy,x+16*xx,y+16*yy)
               for yy in range(ny) for xx in range(nx)]
    else:
        for i in range(256):
            if len(tiles)==count: break
            t=w(p,addr+10+2*i)
            x,y=struct.unpack_from(">hh",p,coords+4*i)
            if t: tiles.append((t,x,y))
    if len(tiles)!=count: raise ValueError("Incomplete OBJ image")
    left=min(x for _,x,y in tiles);top=min(y for _,x,y in tiles)
    width=max(x for _,x,y in tiles)+16-left;height=max(y for _,x,y in tiles)+16-top
    pixels=bytearray(width*height*4)
    palette=struct.unpack_from(">256H",p,OBJ_PALETTE+stage*0x200)
    for tile,x,y in tiles:
        if not 0<=tile<0x9000: raise ValueError("Invalid S9263B OBJ tile")
        # S9263B sprite banks map code*128 directly for codes 0000..8fff.
        base=tile*128
        for ty in range(16):
            for tx in range(16):
                k=ty*16+(tx^7)
                pen=(g[base+k//2]>>((k%2)*4))&15
                if not pen: continue
                rgb=palette[(bank-16)*16+(pen^15)]
                dst=((y-top+ty)*width+x-left+tx)*4
                pixels[dst:dst+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    filename=name+".png"
    (folder/filename).write_bytes(encode_png(pixels,width,height))
    return dict(image=hex(addr),file=filename,width=width,height=height,origin_x=left,origin_y=top,
                palette_bank=bank,tiles=tiles,coordinate_table=hex(coords))

def extract_actors(p,g,out,stage_ids=None):
    stage_ids=range(len(NAMES)) if stage_ids is None else stage_ids
    total=0
    for stage in stage_ids:
        name=NAMES[stage]
        folder=Path(out)/f"{stage:02d}_{name}"
        records=actors(p,stage)
        # Default-deny: no unexamined actor may become static geometry.
        for actor in records:
            actor["classification"]="unresolved"
            if actor["pool"]==6:
                actor["classification"]="interactive"
                actor["status"]="interactive/destructible prop; never merge"
            elif actor["pool"]==12:
                actor["classification"]="stateful"
                actor["status"]="stage controller/actor; never merge"
            elif actor["pool"]==8 and actor["selector"] in (1,2,3,4,5,6,7,8,9,10,11,12,13,17,21):
                actor["classification"]="stateful"
        for actor in records:
            if actor["pool"]!=8: continue
            sub=actor["subselector"];sel=actor["selector"]
            if stage==3 and sel==0:
                actor["clips"]["fight"]=scroll_clip(p,0x1c8fa,sub)
                actor["status"]="native scroll animation chain decoded"
            elif stage==3 and sel==0x19:
                script=lookup(p,0x242d0,sub)
                delay,flags,image=struct.unpack_from(">HHI",p,script)
                if image not in (0x2430c,0x24320): raise ValueError("Guile jet image mismatch")
                actor["clips"]["static"]=dict(script=hex(script),ticks=delay,flags=flags,
                    **obj_image(p,g,stage,image,folder,["jet_cockpit","jet_tail"][sub]))
                actor["classification"]="static_verified"
                actor["static_evidence"]="HF selector 19 initializes fixed image then draws without ticking or position changes"
                actor["status"]="native stationary OBJ image extracted"
            elif sel==0x33 and sub<5:
                script=lookup(p,0x4f1a0,sub)
                delay,flags,image=struct.unpack_from(">HHI",p,script)
                if delay!=0xffff or flags!=0x8000 or actor["step"]!=0:
                    raise ValueError("Stationary prop signature mismatch")
                actor["clips"]["static"]=dict(script=hex(script),ticks=delay,flags=flags,
                    **obj_image(p,g,stage,image,folder,f"static_prop_{actor['index']:03d}"))
                actor["classification"]="static_verified"
                actor["static_evidence"]="HF selector 33 fixed-position variant, no animation tick; native stationary image"
                actor["status"]="native stationary OBJ image extracted"
            elif sel==0x33:
                actor["classification"]="stateful"
                actor["status"]="randomized native position; preserve as independent actor"
            elif stage==10 and sel==6:
                actor["clips"]["fight"]=scroll_clip(p,0x1e0cc,sub)
                actor["clips"]["round_over"]=scroll_clip(p,0x1e12a,sub)
                actor["transition"]=dict(trigger="fight_over",native_flag="A5+0x0AD1",handler="0x1E0A8")
                if sub==1: actor["round_over_position"]={"x":0x1d0,"y":0x90}
                if sub==5: actor["round_over_position"]={"x":0x310,"y":actor["y"]}
                if sub==4: actor["child_spawn"]={"selector":0x10,"pool":8,"count":10,
                    "trigger":"nonzero animation flags after fight_over; rearm on zero",
                    "scroll":4,"offset_x":16,"offset_y":4,"status":"native spawn path identified; child animation pending"}
                actor["status"]="native fight and round-over scroll animation chains decoded"
        # Relocated native action tables verified on World 921209.
        # Keep game-event transitions separate from timed clip loops.
        tables={5:(0x1e068,0x1e098),8:(0x1f6ac,0x1f6de),
                12:(0x2028a,0x202aa),21:(0x22c68,0x22ca8)}
        for actor in records:
            if actor["pool"]!=8: continue
            sel,sub=actor["selector"],actor["subselector"]
            if sel in tables:
                fight,over=tables[sel]
                actor["clips"]["fight"]=scroll_clip(p,fight,sub)
                if sel!=21 or sub<4:
                    actor["clips"]["round_over"]=scroll_clip(p,over,sub)
                    actor["transition"]={"trigger":"fight_over","native_flag":"A5+0x0AD1"}
                actor["status"]="native scroll animation chains decoded"
            elif sel==13:
                actor["clips"]["fight"]=scroll_clip(p,0x209b8,sub)
                if sub==3:
                    # Selector 0D uses a separate interaction flag and step
                    # to choose the action; do not label it round-over.
                    actor["status"]="native idle clip decoded; interaction transition unresolved"
                else:
                    actor["clips"]["round_over"]=scroll_clip(p,0x209ec,actor["step"])
                    actor["transition"]={"trigger":"fight_over","native_flag":"A5+0x0AD1"}
                    actor["status"]="native scroll animation chains decoded"
        if stage==7:
            controller=next(a for a in records if a["pool"]==8 and a["selector"]==7 and a["subselector"]==0)
            controller["classification"]="controller"
            controller["status"]="native elephant controller; four child actors expanded"
            controller["child_trigger"]={"fight":"random inactive elephant after delay",
                "delay_ticks":[60,120,180,60,120,60,180,120],"active_ticks":112,
                "round_over":"wait until active trumpets finish, then start all four round-over clips"}
            for sub in range(4):
                scroll=p[0x1ed64+sub]
                x,y=struct.unpack_from(">2H",p,0x1ed68+sub*4)
                # Native child initialization: scroll/x/y from the table,
                # subselector 1..4. Animation is triggered, not continuous.
                records.append(dict(index=len(records),record=hex(0x1ed68+sub*4),
                    pool=8,selector=7,subselector=sub+1,step=0,scroll=scroll,user=0,
                    depth=0,x=x,y=y,handler="0x1ec1a",classification="stateful",
                    parent=controller["index"],status="native elephant resting pose and triggered animation",
                    clips={"fight":scroll_clip(p,0x1ee18,sub),
                           "round_over":scroll_clip(p,0x1eed0,sub)},
                    transition={"trigger":"controller activation or fight_over","native_flag":"A5+0x0AD1",
                                "fight_clip_is_event_triggered":True,"active_ticks":112}))
        if stage==8:
            from bison_stage import describe_bison
            describe_bison(p,records)
        if stage==6:
            from zangief_stage import describe_zangief
            describe_zangief(p,g,folder,records)
        if stage==5:
            from chun_stage import describe_chun
            describe_chun(p,records)
        if stage==4:
            from ken_stage import describe_ken
            describe_ken(p,g,folder,records)
        if stage==2:
            from blanka_stage import export_static
            for actor in records:
                if actor["pool"]==8 and actor["selector"]==1 and 6<=actor["subselector"]<=9:
                    export_static(p,g,folder,actor)
        if stage==1:
            from honda_stage import describe_honda
            describe_honda(p,records,folder)
        (folder/"actors.json").write_text(json.dumps(records,indent=2),encoding="utf-8")
        total+=len(records)
    print(f"{total} native stage actors including expanded elephant children; static geometry and state clips exported.")

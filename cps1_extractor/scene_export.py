"""Editable stage export: native positions, detached scroll actors, static OBJ overlay.

Keep original block atlases immutable. Detach only tiles proven to belong
to a native actor via its fight animation, including the initial pose.
Do not invent scenery hidden beneath the original actor.
"""
import json
import struct
from pathlib import Path
from export_png import encode_png

W,H=1024,512
LAYER={0:2,2:1,4:3}
TILE_BASE={1:0x4000,2:0x2800,3:0x400}
SIZE={1:8,2:16,3:32}

def save(path, pixels, width, height):
    path.write_bytes(encode_png(pixels,width,height))

def load_json(path):
    return json.loads(path.read_text(encoding="utf-8"))

def write_json(path,data):
    path.write_text(json.dumps(data,indent=2),encoding="utf-8")

def stamp(dst,dw,dh,src,sw,sh,x,y,alpha=False):
    for yy in range(sh):
        if not 0<=y+yy<dh: continue
        for xx in range(sw):
            if not 0<=x+xx<dw: continue
            a=(yy*sw+xx)*4
            if alpha and not src[a+3]: continue
            b=((y+yy)*dw+x+xx)*4
            dst[b:b+4]=src[a:a+4]

def png_pixels(path):
    # Our own PNG writer emits RGBA8, filter zero; no external dependency.
    import zlib
    raw=path.read_bytes()
    if raw[:8]!=b"\x89PNG\r\n\x1a\n": raise ValueError("Invalid PNG")
    pos=8; chunks=[]
    while pos<len(raw):
        n,kind=struct.unpack_from(">I4s",raw,pos)
        data=raw[pos+8:pos+8+n]
        if kind==b"IHDR":
            w,h,depth,color,*_=struct.unpack(">IIBBBBB",data)
            if (depth,color)!=(8,6): raise ValueError("Expected RGBA8")
        if kind==b"IDAT": chunks.append(data)
        pos+=n+12
    scan=zlib.decompress(b"".join(chunks)); stride=w*4+1
    if len(scan)!=stride*h or any(scan[y*stride] for y in range(h)):
        raise ValueError("Unexpected PNG scanline encoding")
    return w,h,b"".join(scan[y*stride+1:(y+1)*stride] for y in range(h))

def frame_tiles(frame,layer,origin,map_entries):
    width,height=frame["width"],frame["height"]
    attrs=frame["explicit_attributes"]
    data=frame["words"]
    for x in range(width):
        for y in range(height):
            idx=(x*height+y)*(2 if attrs else 1)
            code=data[idx]
            if code&0x8000: continue
            pos=origin[0]+x,origin[1]+y
            # Native NOATTR writes change the code but preserve live attrs.
            if not attrs and pos not in map_entries: continue
            attr=data[idx+1] if attrs else map_entries[pos][1]
            yield x,y,code+TILE_BASE[layer],attr

def extract_editable_scenes(p,g,out,stage_ids=None):
    from stage_extract import tile_rgba
    out=Path(out)
    index=load_json(out/"index.json")
    if stage_ids is not None:
        index=[stage for stage in index if stage["id"] in stage_ids]
    totals=dict(detached_actors=0,detached_tiles=0,static_obj_images=0,scroll_clips=0,scroll_frames=0,actor_records=0,unresolved_actors=0,per_stage=[])
    for stage in index:
        folder=out/stage["path"]
        sid=stage["id"]
        actors=load_json(folder/"actors.json")
        totals["actor_records"]+=len(actors)
        maps={l:load_json(folder/f"scroll{l}.json") for l in (1,2,3)}
        entries={l:{(x,y):(t,a) for x,y,t,a in maps[l]["entries"]} for l in maps}
        removed={l:{} for l in maps}
        original={l:png_pixels(folder/f"scroll{l}.png")[2] for l in maps}
        obj=bytearray(W*H*4)
        scene_actors=[]; static=[]
        isolated_scenery={}; pixel_coverage={}
        elephant_ids=set()
        if sid==7:
            from elephant_pixels import extract_elephants
            isolated,isolated_scenery,pixel_coverage=extract_elephants(folder,actors,maps,entries,original,g)
            scene_actors.extend(isolated)
            elephant_ids={a["actor"] for a in isolated}
            totals["detached_actors"]+=sum(not a.get("contains_background",False) for a in isolated)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in isolated)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in isolated)
        if sid==11:
            from vega_stage import export_vega
            regions=export_vega(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions)
        if sid==10:
            from balrog_stage import export_balrog
            regions=export_balrog(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions)
        if sid==8:
            from bison_stage import export_bison
            regions=export_bison(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions if a.get("contains_background"))
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions if a.get("contains_background"))
            totals["interactive_statue_regions"]=sum(a["classification"]=="interactive" for a in regions)
        if sid==6:
            from zangief_stage import export_zangief
            regions=export_zangief(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions)
        if sid==5:
            from chun_stage import export_chun
            regions=export_chun(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions if a.get("contains_background"))
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions if a.get("contains_background"))
            totals["independent_obj_records"]=sum(a["frame_count"] for a in regions if not a.get("contains_background"))
        if sid==4:
            from ken_stage import export_ken
            regions=export_ken(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions)
        if sid==2:
            from blanka_stage import export_regions
            regions=export_regions(p,g,folder,maps,entries,original,actors)
            scene_actors.extend(regions)
            elephant_ids.update(a["actor"] for a in regions)
            totals["scroll_frames"]+=sum(a["frame_count"] for a in regions)
            totals["scroll_clips"]+=sum(len(a["clips"]) for a in regions)
        for actor in actors:
            i=actor["index"]; clips=actor["clips"]
            if i in elephant_ids: continue
            # Static OBJ geometry is kept in-place and as an individual PNG.
            if actor.get("classification")=="static_verified" and "static" in clips:
                if actor["pool"]!=8 or not (actor["selector"]==0x19 or (actor["selector"]==0x33 and actor["subselector"]<5) or (sid==2 and actor["selector"]==1 and 6<=actor["subselector"]<=9) or (sid==4 and actor["selector"]==1 and 10<=actor["subselector"]<=11) or (sid==6 and actor["selector"]==1 and actor["subselector"]==5)) or not actor.get("static_evidence"):
                    raise ValueError("Static merge attempted without native proof")
                data=clips["static"]
                w,h,pixels=png_pixels(folder/data["file"])
                x=actor["x"]+data["origin_x"]
                y=H-actor["y"]+data["origin_y"]
                stamp(obj,W,H,pixels,w,h,x,y,True)
                static.append(dict(actor=i,file=data["file"],x=x,y=y,width=w,height=h,
                                   native_x=actor["x"],native_y=actor["y"],depth=actor["depth"],
                                   scroll_attachment=actor["scroll"],layer="OBJ",
                                   static_evidence=actor["static_evidence"]))
                totals["static_obj_images"]+=1
                continue
            if "fight" not in clips or actor["scroll"] not in LAYER:
                scene_actors.append(dict(actor=i,classification=actor.get("classification","unresolved"),status=actor["status"],native_x=actor["x"],
                    native_y=actor["y"],depth=actor["depth"],scroll_attachment=actor["scroll"]))
                continue
            layer=LAYER[actor["scroll"]]; size=SIZE[layer]
            origin=(actor["x"]//size,((~actor["y"])&511)//size)
            initial=clips["fight"]["frames"]
            match=set()
            for frame in initial:
                for x,y,t,a in frame_tiles(frame,layer,origin,entries[layer]):
                    pos=(origin[0]+x,origin[1]+y)
                    if entries[layer].get(pos)==(t,a): match.add(pos)
            if not match:
                scene_actors.append(dict(actor=i,status="No initial tile match; left on original layer",
                    native_x=actor["x"],native_y=actor["y"],scroll_attachment=actor["scroll"],
                    clips=clips))
                continue
            # Never claim one tile for multiple actors, and keep unmatched
            # neighbors intact rather than clearing an entire rectangle.
            match-=removed[layer].keys()
            if not match:
                scene_actors.append(dict(actor=i,status="Overlapping ownership; not detached"))
                continue
            dest=folder/"actors"/f"{i:03d}"
            dest.mkdir(parents=True,exist_ok=True)
            bx=min(x for x,y in match)*size; by=min(y for x,y in match)*size
            bw=(max(x for x,y in match)+1)*size-bx
            bh=(max(y for x,y in match)+1)*size-by
            base=bytearray(bw*bh*4)
            for x,y in sorted(match):
                removed[layer][(x,y)]=i
                for yy in range(size):
                    src=((y*size+yy)*W+x*size)*4
                    end=src+size*4
                    d=((y*size-by+yy)*bw+x*size-bx)*4
                    base[d:d+size*4]=original[layer][src:end]
            # A native patch is not an isolated character. Save it for
            # inspection, but do not erase its rectangle from scenery.
            save(dest/"raw_patch.png",base,bw,bh)
            scene_actors.append(dict(actor=i,layer=layer,depth=actor["depth"],
                native_x=actor["x"],native_y=actor["y"],scroll_attachment=actor["scroll"],
                x=bx,y=by,width=bw,height=bh,raw_patch=f"actors/{i:03d}/raw_patch.png",
                matched_tiles=len(match),classification="stateful",status="mixed tile patch; pixel ownership unresolved",
                transition=actor.get("transition"),parent=actor.get("parent"),
                clip_source="actors.json",rendering="raw native tile replacements, not isolated sprites; do not composite as actors",
                fight_patch_origin_px=[origin[0]*size,origin[1]*size]))
            palette=maps[layer]["palette_words"]
            for state,clip in clips.items():
                if "frames" not in clip: continue
                totals["scroll_clips"]+=1
                st=actor.get("round_over_position",{}) if state=="round_over" else {}
                ox=st.get("x",actor["x"]); oy=st.get("y",actor["y"])
                anchor=(ox//size,((~oy)&511)//size)
                manifest=dict(state=state,anchor_px=[anchor[0]*size,anchor[1]*size],
                              native_anchor=[ox,oy],loop_target=clip["loop_target"],frames=[])
                for f,frame in enumerate(clip["frames"]):
                    fw,fh=frame["width"]*size,frame["height"]*size
                    pix=bytearray(fw*fh*4)
                    writes=[]
                    for x,y,t,a in frame_tiles(frame,layer,anchor,entries[layer]):
                        stamp(pix,fw,fh,tile_rgba(g,layer,t,a,palette),size,size,x*size,y*size)
                        writes.append([x,y,t,a])
                    name=f"raw_{state}_{f:03d}.png"
                    save(dest/name,pix,fw,fh)
                    manifest["frames"].append(dict(file=name,pc=frame["pc"],ticks=frame["ticks"],
                        flags=frame["flags"],next=frame["next"],width=fw,height=fh,tile_writes=writes))
                    totals["scroll_frames"]+=1
                manifest["rendering"]="raw tile patches; may include static scenery"
                write_json(dest/f"raw_{state}.json",manifest)
        unresolved=[a["actor"] for a in scene_actors if a.get("status") not in ("full pose isolated by pixel ownership","native mixed background region","native independent OBJ and scroll motion","native randomized OBJ","native interactive statue region") and a.get("classification")!="controller"]
        totals["unresolved_actors"]+=len(unresolved)
        totals["per_stage"].append(dict(stage_id=sid,name=stage["name"],actor_records=len(actors),
            static_verified=len(static),detached=sum(a.get("status")=="full pose isolated by pixel ownership" for a in scene_actors),
            native_background_regions=sum(a.get("contains_background",False) for a in scene_actors),
            unresolved=unresolved))
        layers=[]
        for layer in (1,2,3):
            pix=isolated_scenery.get(layer,original[layer])
            filename=f"scenery_scroll{layer}.png"
            save(folder/filename,pix,W,H)
            layers.append(dict(layer=layer,file=filename,original=f"scroll{layer}.png",
                               removed_tiles=0,pixel_ownership=pixel_coverage.get(layer),
                               separation_status=pixel_coverage[layer]["mode"] if layer in pixel_coverage else "original preserved; mixed actor patches unresolved"))
        save(folder/"static_objects.png",obj,W,H)
        minx,maxx,miny,maxy=struct.unpack_from(">4H",p,0xa5846+sid*8)
        ground=struct.unpack_from(">H",p,0xa58c6+sid*2)[0]
        center=struct.unpack_from(">6h",p,0xa58e6+sid*12)
        disp=struct.unpack_from(">H",p,0xa59a6+sid*2)[0]
        scene=dict(name=stage["name"],stage_id=sid,format="CPS1 editable native scene v1",
            native_atlas_size=[W,H],native_viewport=[384,224],
            camera=dict(min_x=minx,max_x=maxx,min_y=miny,max_y=maxy,
                visible_world_width=maxx-minx+384,initial_scrolls=[list(center[n:n+2]) for n in (0,2,4)],
                layer_order_top_to_bottom=[(disp>>n)&3 for n in (12,10,8,6)],display_order_word=disp),
            ground=dict(native_y=ground,atlas_boundary_y=H-ground),
            editing=dict(extend_upwards=True,actor_scale=1,keep_ground_fixed=True,
                suggested_top_padding=224,note="Padding is an authoring choice; never stretch native actors"),
            scenery=layers,static_objects=dict(file="static_objects.png",objects=static),
            actors=scene_actors,actor_source="actors.json",
            static_merge_policy="Only native verified stationary OBJ; never merge stateful, interactive or unresolved actors",
            pixel_ownership=pixel_coverage,
            unresolved_actor_ids=unresolved,
            completeness="Partial: unresolved actors may still be embedded in source scroll layers; hidden scenery, row scroll and priority composition pending")
        if sid==1:
            from honda_stage import export_honda
            scene['honda_native_effects']=export_honda(p,g,folder,maps,entries,original,actors)
        write_json(folder/"scene.json",scene)
        print(f"{stage['name']}: {len(elephant_ids)} resolved native actors/regions, {len(static)} static OBJ assets; {len(unresolved)} unresolved")
    write_json(out/"scene_report.json",totals)
    return totals

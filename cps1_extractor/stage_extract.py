"""SF2HF World 921209 native stage block extraction, offline.

ROM addresses verified against 68000 program:
 A5612/A566A/A56C2: per-stage map pointer tables
 A59C6/A5A0E: Scroll 2/3 block copies
 A5D42/A5E50: Scroll 1 nested 32x32 metatile expansion
 168E/16AA/16C6: original stage palette copies
 FBNeo cps_config.cpp: S9263B graphics mapping
 FBNeo cps_scr.cpp/cpsrd.cpp: tile address and flip semantics
"""
import hashlib
import json
import struct
from pathlib import Path
from export_png import encode_png

NAMES = ("Ryu","E_Honda","Blanka","Guile","Ken","Chun_Li",
         "Zangief","Dhalsim","M_Bison","Sagat","Balrog","Vega")
EXPECTED = "d99f69104ca85116b6c05d412cbdd2a20f0ef3e4c981520dd3e4ff082e396608"
TABLES = {1:0xad090,2:0xad0e0,3:0xad130}
PAL = {1:0x100000,2:0x105000,3:0x10a000}
SIZE = {1:8,2:16,3:32}

def word(data, addr):
    return struct.unpack_from(">H",data,addr)[0]

def entries(p,layer,block):
    if layer==1:
        for mx in range(8):
            for my in range(8):
                mid=word(p,0x116800+block*128+(mx*8+my)*2)
                for tx in range(4):
                    for ty in range(4):
                        offset=0x110000+mid*48+(tx*4+ty)*3
                        yield mx*4+tx,my*4+ty,word(p,offset),p[offset+2]
    else:
        side=256//SIZE[layer]
        base={2:0x120000,3:0x118000}[layer]+block*side*side*4
        for x in range(side):
            for y in range(side):
                tile,attr=struct.unpack_from(">HH",p,base+(x*side+y)*4)
                yield x,y,tile,attr

def tile_rgba(g,layer,tile,attr,palette):
    size=SIZE[layer]
    shift={1:0,2:1,3:3}[layer]
    code=tile<<shift
    lo,hi={1:(0x4000,0x4fff),2:(0x5000,0x7fff),3:(0x2000,0x3fff)}[layer]
    if not lo<=code<=hi:
        return bytes(size*size*4)
    offset=(0x10000+(code&0x7fff))*64
    pix=bytearray(size*size*4)
    bank=(attr&31)*16
    for y in range(size):
        sy=size-1-y if attr&64 else y
        for x in range(size):
            sx=size-1-x if attr&32 else x
            # Eight pixels per little-endian 32-bit decoded word, high
            # nibble first. Scroll 1 uses half of each 16-pixel source row.
            k=sy*(16 if layer==1 else size)+(sx^7)
            pen=(g[offset+k//2]>>((k%2)*4))&15
            if pen==0: continue
            # ROM colors are pre-fade RGB444. The native palette writer
            # adds F000 for full brightness; decoded pen is inverted.
            rgb=palette[bank+(pen^15)]
            i=(y*size+x)*4
            pix[i:i+4]=bytes((((rgb>>8)&15)*17,((rgb>>4)&15)*17,(rgb&15)*17,255))
    return bytes(pix)

def extract_stages(p,g,out,stage_ids=None):
    stage_ids=tuple(range(len(NAMES))) if stage_ids is None else tuple(stage_ids)
    if hashlib.sha256(p).hexdigest()!=EXPECTED:
        raise ValueError("Stage addresses are verified only for SF2HF World 921209")
    out=Path(out)
    out.mkdir(parents=True,exist_ok=True)
    index=[]
    for stage in stage_ids:
        name=NAMES[stage]
        folder=out/f"{stage:02d}_{name}"
        folder.mkdir(exist_ok=True)
        meta={"stage_id":stage,"name":name,"layout":"ROM block atlas, not camera composite","layers":[]}
        for layer in (1,2,3):
            ptr=struct.unpack_from(">I",p,TABLES[layer]+stage*4)[0]
            blocks=struct.unpack_from(">8H",p,ptr)
            palette=struct.unpack_from(">512H",p,PAL[layer]+stage*0x400)
            atlas=bytearray(1024*512*4)
            size=SIZE[layer]
            data=[]
            cache={}
            for bi,block in enumerate(blocks):
                for x,y,tile,attr in entries(p,layer,block):
                    px=(bi%4)*256+x*size
                    py=(bi//4)*256+y*size
                    data.append([px//size,py//size,tile,attr])
                    key=(tile,attr&0x7f)
                    if key not in cache:
                        cache[key]=tile_rgba(g,layer,tile,attr,palette)
                    raw=cache[key]
                    for yy in range(size):
                        start=((py+yy)*1024+px)*4
                        atlas[start:start+size*4]=raw[yy*size*4:(yy+1)*size*4]
            image=f"scroll{layer}.png"
            (folder/image).write_bytes(encode_png(atlas,1024,512))
            (folder/f"scroll{layer}.json").write_text(json.dumps({
                "tile_size":size,"block_pointer":hex(ptr),"blocks":list(blocks),
                "palette_words":list(palette),"entries":data,
                "entry_format":["x_tile","y_tile","code","attributes"]
            },separators=(",",":")),encoding="utf-8")
            meta["layers"].append({"layer":layer,"file":image,"width":1024,"height":512,
                                   "block_pointer":hex(ptr),"tile_count":len(data)})
        (folder/"stage.json").write_text(json.dumps(meta,indent=2),encoding="utf-8")
        index.append({"name":name,"path":folder.name,"id":stage})
        print(f"Stage {stage:02d}: {name} — 3 native scroll atlases")
    index_path=out/"index.json"
    previous=json.loads(index_path.read_text(encoding="utf-8")) if index_path.exists() else []
    merged={item["id"]:item for item in previous}
    merged.update({item["id"]:item for item in index})
    index_path.write_text(json.dumps([merged[i] for i in sorted(merged)],indent=2),encoding="utf-8")
    from stage_actors import extract_actors
    extract_actors(p,g,out,stage_ids)
    print(f"{len(stage_ids)} selected stage maps, {3*len(stage_ids)} scroll PNGs and actor registries.")

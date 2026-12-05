"""Local MSHVSF effect catalog. No game rebuild, no dependencies or ROM uploads."""
import argparse, base64, collections, hashlib, io, json, struct, webbrowser, zipfile, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent
PAGES = {0x1ec, 0x1ed, 0x1ee, 0x1ef, 0x1f0}
NAMES = ("frames.tsv", "sprites.tsv", "tiles.bin", "palettes.bin")
CATEGORIES = [
    ("uncategorized", "Uncategorized / unkept"), ("light", "Light"),
    ("medium", "Medium"), ("heavy", "Heavy"), ("guard", "Guard"),
    ("special_punch", "Special melee — punch"), ("special_kick", "Special melee — kick"),
    ("special_melee", "Special melee (legacy — reclassify)"), ("hyper_melee", "Hyper melee"),
    ("hc_charge", "HC charge"), ("shin_like", "Shin-Shoryuken / unique"),
    ("other_keep", "Other keep")
]

def union(a,b):
    return min(a[0],b[0]),min(a[1],b[1]),max(a[2],b[2]),max(a[3],b[3])

def near(a,b,pad):
    return a[0]<b[2]+pad and b[0]<a[2]+pad and a[1]<b[3]+pad and b[1]<a[3]+pad

def center(b):
    return (b[0]+b[2])/2,(b[1]+b[3])/2

def area(b):
    return max(0,b[2]-b[0])*max(0,b[3]-b[1])

def iou(a,b):
    i=area((max(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),min(a[3],b[3])))
    return i/max(1,area(a)+area(b)-i)

def groups(rows):
    out=[]
    for r in rows:
        _,x,y,tile,attr,pri,pal,w,h=r
        b=(x,y,x+16*w,y+16*h)
        merged=[r]
        # Transitive spatial grouping of all recorded pieces, with a short gap.
        j=0
        while j<len(out):
            if near(b,out[j][0],24):
                old,rr=out.pop(j)
                b=union(b,old); merged.extend(rr); j=0
            else: j+=1
        out.append((b,merged))
    return out

def score(a,b):
    ab,ar=a; bb,br=b
    ac,bc=center(ab),center(bb)
    d=((ac[0]-bc[0])**2+(ac[1]-bc[1])**2)**.5
    if d>64 or (not near(ab,bb,24) and d>32): return None
    return 3*len({r[3]>>8 for r in ar}&{r[3]>>8 for r in br}) + 2*len({r[6] for r in ar}&{r[6] for r in br}) + 5*iou(ab,bb)-d/50

def track(by_sample):
    active=[]; done=[]
    for s,rows in sorted(by_sample.items()):
        fresh=groups(rows)
        expired=[t for t in active if s-t[-1][0]>1]
        done.extend(expired)
        active=[t for t in active if s-t[-1][0]<=1]
        pairs=[]
        for i,t in enumerate(active):
            for j,g in enumerate(fresh):
                v=score(t[-1][1],g)
                if v is not None: pairs.append((v,i,j))
        used_i=set(); used_j=set()
        for _,i,j in sorted(pairs,reverse=True):
            if i in used_i or j in used_j: continue
            active[i].append((s,fresh[j])); used_i.add(i); used_j.add(j)
        active.extend([[(s,g)] for j,g in enumerate(fresh) if j not in used_j])
    return done+active

def tile_id(base,dx,dy):
    return (base&~15)+(dy<<4)+((base+dx)&15)

def png(w,h,rgba):
    def chunk(kind,data):
        return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
    scan=b"".join(b"\0"+rgba[y*w*4:(y+1)*w*4] for y in range(h))
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(scan,6))+chunk(b"IEND",b"")

def decode(packed):
    return bytes((packed[y*8+(x//8)*4+3-(x%8)//2]>>(4 if x%2==0 else 0))&15 for y in range(16) for x in range(16))

def render_frame(rows,bounds,tiles,palette):
    x0,y0,x1,y1=bounds; w=x1-x0; h=y1-y0
    image=bytearray(w*h*4); missing=set()
    # Draw low priority first, reverse OAM order within a priority.
    for index,x,y,tile,attr,pri,pal,tw,th in sorted(rows,key=lambda r:(r[5],-r[0])):
        fx=bool(attr&0x20); fy=bool(attr&0x40)
        colors=[struct.unpack_from("<I",palette,(pal*16+p)*4)[0] for p in range(16)]
        colors=[bytes(((c>>16)&255,(c>>8)&255,c&255,255)) for c in colors]
        for dy in range(th):
            for dx in range(tw):
                ident=tile_id(tile,dx,dy); pens=tiles.get(ident)
                if pens is None:
                    missing.add(ident); continue
                ox=x-x0+(tw-1-dx if fx else dx)*16
                oy=y-y0+(th-1-dy if fy else dy)*16
                for iy in range(16):
                    for ix in range(16):
                        pen=pens[(15-iy if fy else iy)*16+(15-ix if fx else ix)]
                        if pen:
                            off=((oy+iy)*w+ox+ix)*4
                            image[off:off+4]=colors[pen]
    return png(w,h,image),missing

def latest():
    paths=[p for p in (ROOT/"captures"/"mshvsf").glob("shot_*")
           if p.is_dir() and all((p/n).is_file() for n in NAMES)
           and (p/"STATUS.txt").is_file()
           and (p/"STATUS.txt").read_text(errors="replace").startswith("COMPLETE")]
    if not paths: raise SystemExit("No completed local MSHVSF capture. Pass its folder or ZIP to REVIEW_FX.bat.")
    return max(paths,key=lambda p:(p/"STATUS.txt").stat().st_mtime)

def catalog(source,out):
    archive=zipfile.ZipFile(source) if source.is_file() else None
    try:
        if archive:
            members={}
            for n in NAMES:
                hits=[p for p in archive.namelist() if p.rsplit("/",1)[-1]==n]
                if len(hits)!=1: raise ValueError("Expected exactly one "+n+" in ZIP")
                members[n]=hits[0]
        def op(n):
            return archive.open(members[n]) if archive else (source/n).open("rb")
        with op("frames.tsv") as f:
            next(f); frame_info={}
            for line in f:
                r=line.split(b"\t")
                if r[2]!=b"mshvsf": raise ValueError("Capture is not MSHVSF")
                frame_info[int(r[0])]=(int(r[1]),int(r[4]))
        print("Scanning",len(frame_info),"captured frames...",flush=True)
        by_sample=collections.defaultdict(list)
        with op("sprites.tsv") as f:
            next(f)
            for line in f:
                fields=line.split(b"\t")
                if int(fields[4])>>8 not in PAGES: continue
                s,*r=map(int,fields)
                by_sample[s].append(tuple(r))
        tracks=track(by_sample)
        # Keep every distinct observed sequence of tile layouts and palette slots,
        # including one-frame and rare candidates. Translation is normalized.
        families={}
        for t in tracks:
            if not t: continue
            b=t[0][1][0]
            for _,(bb,_) in t[1:]: b=union(b,bb)
            if b[2]-b[0]>768 or b[3]-b[1]>512: continue
            sig=[]
            for _,(bb,rows) in t:
                sig.append(tuple(sorted((x-bb[0],y-bb[1],tile,attr,pri,pal,w,h)
                    for _,x,y,tile,attr,pri,pal,w,h in rows)))
            # Preserve temporal sequence (including frame holds) and colors by slot.
            key=tuple(sig)
            if key in families:
                families[key][2]+=1
            else: families[key]=[t,b,1]
        selected=sorted(families.values(),key=lambda q:(-q[2],q[0][0][0]))
        needed=set()
        for t,_,_ in selected:
            for _,(_,rows) in t:
                for _,x,y,tile,attr,pri,pal,w,h in rows:
                    needed.update(tile_id(tile,dx,dy) for dy in range(h) for dx in range(w))
        tiles={}
        with op("tiles.bin") as f:
            while packet:=f.read(132):
                if len(packet)!=132: raise ValueError("Truncated tiles.bin")
                ident=struct.unpack_from("<I",packet)[0]
                if ident in needed: tiles[ident]=decode(packet[4:])
        with op("palettes.bin") as f: palettes=f.read()
        stride=2052
        if len(palettes)%stride: raise ValueError("Truncated palettes.bin")
        items=[]
        print("Rendering",len(selected),"candidate sequences...",flush=True)
        for i,(t,b,count) in enumerate(selected,1):
            x0,y0,x1,y1=b
            frames=[]; missing=set(); pages=set(); pals=set(); evidence=[]
            for s,(bb,rows) in t:
                if frame_info[s][1]!=4: raise ValueError("Expected 32-bit effective palette")
                if struct.unpack_from("<I",palettes,s*stride)[0]!=s: raise ValueError("Palette sample mismatch")
                pal=palettes[s*stride+4:(s+1)*stride]
                data,absent=render_frame(rows,b,tiles,pal)
                frames.append("data:image/png;base64,"+base64.b64encode(data).decode("ascii"))
                missing.update(absent); pages.update(r[3]>>8 for r in rows); pals.update(r[6] for r in rows)
                evidence.append({"sample":s,"emulated_frame":frame_info[s][0],"objects":rows})
            ident="fx_%04d"%i
            items.append({"id":ident,"start":t[0][0],"end":t[-1][0],"size":[x1-x0,y1-y0],
                "bounds":b,"pages":[hex(p) for p in sorted(pages)],"palettes":sorted(pals),
                "occurrences":count,"frames":frames,"missing_tiles":sorted(missing),"evidence":evidence})
        dataset=hashlib.sha256(json.dumps([(x["id"],x["start"],x["end"]) for x in items]).encode()).hexdigest()[:16]
        manifest={"source":source.name,"dataset":dataset,"categories":CATEGORIES,"items":items}
        out.parent.mkdir(parents=True,exist_ok=True)
        out.write_text((ROOT/"fx_review.html").read_text(encoding="utf-8").replace("__CATALOG__",json.dumps(manifest,separators=(",",":"))),encoding="utf-8")
        print("Catalog:",out,"|",len(items),"candidates. All initially unkept.",flush=True)
    finally:
        if archive: archive.close()

def main():
    p=argparse.ArgumentParser()
    p.add_argument("capture",nargs="?",type=Path)
    p.add_argument("--no-open",action="store_true")
    a=p.parse_args()
    source=(a.capture or latest()).resolve()
    dest=ROOT/"runtime"/"fx_review"/"index.html"
    catalog(source,dest)
    if not a.no_open: webbrowser.open(dest.resolve().as_uri())

if __name__=="__main__": main()

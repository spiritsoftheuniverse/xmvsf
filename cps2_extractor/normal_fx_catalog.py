"""Curated wide hit-spark sequences from capture 20261205-031941.
No page filtering: preserve the complete recorded OAM spans, including shared fill.
"""
import argparse, base64, hashlib, json, struct, webbrowser, zipfile
from pathlib import Path
from fx_catalog import ROOT, NAMES, CATEGORIES, decode, render_frame, tile_id

# Sample, first OAM index, last OAM index, inclusive.
SEQUENCES = {
    "spark_A": [(491,194,205),(492,194,213),(493,194,213),(494,194,199),(495,194,201),(496,194,194)],
    "spark_B": [(201,187,214),(202,187,196),(203,187,196),(204,187,193),(205,187,192),(206,187,190)],
    "spark_C": [(272,186,213),(273,186,233),(274,186,192),(275,186,200),(276,186,191),(277,186,187)],
    # Complete six-stage matches of the accepted tile-layout families,
    # using actual captured palette 6 or 8, not synthesized recolors.
    "spark_A_palette6": [(12032,244,255),(12033,241,260),(12034,246,265),(12035,246,251),(12036,245,252),(12037,232,232)],
    "spark_B_palette6": [(13890,217,244),(13891,217,226),(13892,217,226),(13893,217,223),(13894,217,222),(13895,210,213)],
    "spark_C_palette6": [(5679,217,244),(5680,217,264),(5681,218,224),(5682,218,232),(5683,217,222),(5684,217,218)],
    "spark_C_blue": [(19069,204,231),(19070,204,251),(19071,208,214),(19072,203,217),(19073,201,206),(19074,199,200)],
    # Stock deduction at sample 1081. Shared charge effect begins at 1085.
    # Keep exact OAM spans, including cross-page interior tiles and palette holds.
    "hc_charge_blue": [
        (1085,39,44),
        (1086,39,44),
        (1087,39,48),
        (1088,39,48),
        (1089,39,50),
        (1090,39,58),
        (1091,39,58),
        (1092,39,61),
        (1093,39,61),
        (1094,39,61),
        (1095,39,61),
        (1096,39,59),
        (1097,39,59),
        (1098,39,59),
        (1099,39,59),
        (1100,39,54),
        (1101,39,54),
        (1102,73,81),
        (1103,79,81),
        (1104,83,85),
        (1105,75,76),
        (1106,85,86),
    ],
    # Second simultaneous HC layer: ice-like shards and alternating oval flash.
    "hc_charge_oval": [
        (1102,39,72),
        (1103,39,78),
        (1104,39,82),
        (1105,39,74),
        (1106,39,84),
        (1107,39,74),
        (1108,39,74),
        (1109,39,268),
        (1110,39,230),
        (1111,39,230),
        (1112,39,196),
        (1113,39,210),
        (1114,39,132),
        (1115,39,82),
        (1116,39,88),
        (1117,39,50),
        (1118,39,54),
        (1119,39,44),
        (1120,39,42),
    ]
}
EXPECTED = {
    "frames.tsv":"65e69adc68703ca7e5983e7651c2039eb157f31fac04b7551906386bf4423797",
    "sprites.tsv":"2c043adf1d98cb1375b08dd519e9ece9116fc6b71c177f1c38542d9836ed1753",
    "tiles.bin":"a3a1f5e269fda7485402d081f9154e5166b8b9005ccbc56d233b33485a8e4684",
    "palettes.bin":"9e380464adb085ee0bf758bce0881aea4040ba3af8f8bca0b66744b7bb4caab4",
}
def digest(f):
    h=hashlib.sha256()
    while block:=f.read(1024*1024): h.update(block)
    return h.hexdigest()

def choose():
    for p in sorted((ROOT/"captures"/"mshvsf").glob("shot_*"),reverse=True):
        if (p/"frames.tsv").is_file():
            with (p/"frames.tsv").open("rb") as f:
                if digest(f)==EXPECTED["frames.tsv"]: return p
    raise SystemExit("Original capture not found. Pass analysis-20261205-031941.zip or its extracted folder to REVIEW_FX.bat.")

def catalog(source,out):
    archive=zipfile.ZipFile(source) if source.is_file() else None
    try:
        if archive:
            members={}
            for n in NAMES:
                hits=[p for p in archive.namelist() if p.rsplit("/",1)[-1]==n]
                if len(hits)!=1: raise ValueError("Expected exactly one "+n+" in ZIP")
                members[n]=hits[0]
        def op(n): return archive.open(members[n]) if archive else (source/n).open("rb")
        print("Verifying the original capture...",flush=True)
        for n,expected in EXPECTED.items():
            with op(n) as f:
                if digest(f)!=expected: raise ValueError("Wrong capture or modified "+n+"; use analysis-20261205-031941.zip")
        spans={}
        for seq in SEQUENCES.values():
            for s,a,b in seq:
                spans.setdefault(s,[]).append((a,b))
        rows={s:[] for s in spans}
        with op("frames.tsv") as f:
            next(f); frame_info={}
            for line in f:
                r=line.split(b"\t"); s=int(r[0])
                if s in spans:
                    if r[2]!=b"mshvsf" or int(r[4])!=4: raise ValueError("Unexpected driver/pixel format")
                    frame_info[s]=int(r[1])
        with op("sprites.tsv") as f:
            next(f)
            for line in f:
                s,sep,rest=line.partition(b"\t"); s=int(s)
                if s>max(spans): break
                if s not in spans: continue
                r=tuple(map(int,rest.split(b"\t")))
                if any(a<=r[0]<=b for a,b in spans[s]): rows[s].append(r)
        needed=set()
        for s,ranges in spans.items():
            expected=sorted({i for a,b in ranges for i in range(a,b+1)})
            if sorted(r[0] for r in rows[s])!=expected: raise ValueError("Incomplete OAM sample "+str(s))
            for _,x,y,tile,attr,pri,pal,w,h in rows[s]:
                needed.update(tile_id(tile,dx,dy) for dy in range(h) for dx in range(w))
        tiles={}
        with op("tiles.bin") as f:
            while packet:=f.read(132):
                if len(packet)!=132: raise ValueError("Truncated tiles.bin")
                ident=struct.unpack_from("<I",packet)[0]
                if ident in needed: tiles[ident]=decode(packet[4:])
        if needed-set(tiles): raise ValueError("Missing native tile IDs: "+str(sorted(needed-set(tiles))))
        if set(tiles[0x1b3c8])!={8}: raise ValueError("Expected original solid pen-8 fill tile")
        with op("palettes.bin") as f: palettes=f.read()
        items=[]
        out.parent.mkdir(parents=True,exist_ok=True)
        for name,seq in SEQUENCES.items():
            allrows=[r for s,a,z in seq for r in rows[s] if a<=r[0]<=z]
            b=(min(r[1] for r in allrows),min(r[2] for r in allrows),
               max(r[1]+16*r[7] for r in allrows),max(r[2]+16*r[8] for r in allrows))
            frames=[]; evidence=[]; pages=set(); pals=set()
            folder=out.parent/name; folder.mkdir(exist_ok=True)
            for i,(s,a,z) in enumerate(seq):
                selected_rows=[r for r in rows[s] if a<=r[0]<=z]
                if struct.unpack_from("<I",palettes,s*2052)[0]!=s: raise ValueError("Palette sample mismatch")
                data,missing=render_frame(selected_rows,b,tiles,palettes[s*2052+4:(s+1)*2052])
                if missing: raise ValueError("Missing tiles "+str(missing))
                (folder/("%02d.png"%i)).write_bytes(data)
                frames.append("data:image/png;base64,"+base64.b64encode(data).decode("ascii"))
                evidence.append({"sample":s,"emulated_frame":frame_info[s],"objects":selected_rows})
                pages.update(r[3]>>8 for r in selected_rows); pals.update(r[6] for r in selected_rows)
            items.append({"id":name,"start":seq[0][0],"end":seq[-1][0],"size":[b[2]-b[0],b[3]-b[1]],
                "bounds":b,"pages":[hex(p) for p in sorted(pages)],"palettes":sorted(pals),
                "occurrences":15 if name=="hc_charge_blue" else 1,"frames":frames,"missing_tiles":[],"evidence":evidence})
        manifest={"source":"analysis-20261205-031941.zip","dataset":"normal-hits-complete-v1","categories":CATEGORIES,"items":items}
        (out.parent/"normal_fx.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
        out.write_text((ROOT/"fx_review.html").read_text(encoding="utf-8").replace("__CATALOG__",json.dumps(manifest,separators=(",",":"))),encoding="utf-8")
        print(f"{len(items)} complete native sequences, {sum(len(i['frames']) for i in items)} PNGs, zero missing tiles: {out}",flush=True)
    finally:
        if archive: archive.close()

def main():
    p=argparse.ArgumentParser()
    p.add_argument("capture",nargs="?",type=Path)
    p.add_argument("--no-open",action="store_true")
    a=p.parse_args()
    dest=ROOT/"runtime"/"normal_fx_review"/"index.html"
    catalog((a.capture or choose()).resolve(),dest)
    if not a.no_open: webbrowser.open(dest.resolve().as_uri())

if __name__=="__main__": main()

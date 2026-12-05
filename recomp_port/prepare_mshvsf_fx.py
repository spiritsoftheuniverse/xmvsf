"""Prepare native-scale kept PNGs for SDL3. Standard library only."""
import base64
import json
import os
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "cps2_extractor/data/mshvsf_kept_fx.json"
DEST = ROOT / "recomp/work/xmvsf/mshvsf_fx"
REQUIRED = {
    "spark_A": "light", "spark_B": "medium", "spark_C": "heavy",
    "spark_C_blue": "special_punch", "ken_tatsu_blue": "special_kick",
    "hc_hit_blue": "hyper_melee", "hc_charge_blue": "hc_charge",
    "hc_charge_oval": "hc_charge", "shin_bubble": "shin_like",
}

def prepare(source=SOURCE, dest=DEST):
    dest.mkdir(parents=True, exist_ok=True)
    manifest = dest / "clips.txt"
    manifest.unlink(missing_ok=True)
    items = json.loads(source.read_text(encoding="utf-8"))["items"]
    by_id = {i["id"]: i for i in items}
    if len(by_id) != len(items):
        raise ValueError("Duplicate catalog ID")
    lines = []
    for ident, category in REQUIRED.items():
        item = by_id[ident]
        if item["category"] != category or item["missing_tiles"]:
            raise ValueError("Unapproved or incomplete effect: " + ident)
        w,h = item["size"]
        if not (0<w<=1024 and 0<h<=1024 and 0<len(item["frames"])<=120):
            raise ValueError("Invalid dimensions or frame count: " + ident)
        # Native first-frame solid-fill pieces identify the impact center.
        # Charge and Shin bubble use their canvas center for initial calibration.
        fill = [r for r in item["evidence"][0]["objects"] if r[3]==0x1b3c8]
        ax,ay = w//2,h//2
        # Blue opening flash: measured bright-core centroid (226.34,95.85)
        # in source frame 1085. Oval: opposing original tiles share
        # center (-3,81) relative to original canvas bounds (-211,-79).
        if ident == "hc_charge_blue": ax,ay = 226,96
        elif ident == "hc_charge_oval": ax,ay = 208,160
        if fill and category not in ("hc_charge","shin_like"):
            l=min(r[1] for r in fill); r=max(r[1]+16*r[7] for r in fill)
            t=min(r[2] for r in fill); b=max(r[2]+16*r[8] for r in fill)
            ax=(l+r)//2-item["bounds"][0]; ay=(t+b)//2-item["bounds"][1]
        folder=dest/ident
        folder.mkdir(exist_ok=True)
        for n,url in enumerate(item["frames"]):
            prefix="data:image/png;base64,"
            if not url.startswith(prefix): raise ValueError("Expected PNG")
            data=base64.b64decode(url[len(prefix):],validate=True)
            if data[:16]!=b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" or struct.unpack_from(">II",data,16)!=(w,h):
                raise ValueError("PNG dimensions disagree: "+ident)
            (folder/("%d.png"%n)).write_bytes(data)
        lines.append(f"{ident} {w} {h} {ax} {ay} {len(item['frames'])}")
    temp=dest/"clips.tmp"
    temp.write_text("\n".join(lines)+"\n",encoding="ascii")
    os.replace(temp,manifest)
    print(f"MSHVSF FX: {len(lines)} kept clips prepared at native scale")

if __name__=="__main__":
    prepare()

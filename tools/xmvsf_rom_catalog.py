#!/usr/bin/env python3
"""Read-only XMVSF ROM catalog. ROM bytes and keys never enter the handoff ZIP."""
from __future__ import annotations
import argparse
import collections
import csv
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
RECOMP = ROOT / "recomp"
sys.path.insert(0, str(RECOMP / "tools"))
import m68k
import recomp as translator

ROLES = ("program", "graphics", "sound_program", "samples", "key")
LEGACY_CAPACITY = [50,60,60,60,60,60,50,60,60,60,60,60,60,60,60,50,60,60]
OFFSETS = {0x52: "character word", 0x53: "character low byte",
           0xB9: "remaining stun (legacy raw B8)", 0x135: "dizzy state (legacy raw 134)",
           0x210: "health", 0x224: "partner pointer"}
RAM = [0xFF4000,0xFF4400,0xFF4800,0xFF4C00,0xFF5000,0xFF5104]
RAM += [base + off for base in RAM[:4] for off in OFFSETS]

def config():
    result = {}
    for line in (RECOMP / "games/xmvsf/game.cfg").read_text(encoding="utf-8").splitlines():
        key, sep, value = line.partition("=")
        if sep and key.strip() in (*ROLES, "rom_name", "code_end"):
            result[key.strip()] = value.strip()
    return result

def hash_stream(stream):
    sha = hashlib.sha256()
    crc = size = 0
    for block in iter(lambda: stream.read(1024*1024), b""):
        sha.update(block)
        crc = zlib.crc32(block, crc)
        size += len(block)
    return {"size":size, "sha256":sha.hexdigest(), "crc32":f"{crc:08x}"}

def scan_files(folder):
    rows = []
    for path in sorted(folder.iterdir(), key=lambda p:p.name.lower()):
        if not path.is_file():
            continue
        with path.open("rb") as stream:
            item = {"file":path.name, **hash_stream(stream)}
        item["members"] = []
        if zipfile.is_zipfile(path):
            try:
                with zipfile.ZipFile(path) as z:
                    for info in z.infolist():
                        if info.is_dir():
                            continue
                        try:
                            with z.open(info) as stream:
                                member = {"name":info.filename, **hash_stream(stream)}
                            member["directory_crc_matches"] = member["crc32"] == f"{info.CRC:08x}"
                            item["members"].append(member)
                        except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
                            item["members"].append({"name":info.filename,"error":str(exc)})
            except (OSError,zipfile.BadZipFile) as exc:
                item["archive_error"] = str(exc)
        rows.append(item)
        print("ROM", path.name, item["size"], item["crc32"], flush=True)
    return rows

def expected_files(cfg, inventory):
    loose = {i["file"].lower():i for i in inventory}
    matches = []
    for role in ROLES:
        for entry in cfg[role].split():
            name, crc = entry.split(":")
            item = loose.get(name.lower())
            archive = [{"archive":i["file"],"member":m["name"]}
                       for i in inventory for m in i["members"] if m.get("crc32")==crc]
            matches.append({"role":role,"file":name,"expected_crc32":crc,
                            "loose_crc32":item.get("crc32") if item else None,
                            "loose_verified":bool(item and item["crc32"]==crc),
                            "archive_matches":archive})
    return matches

def find_all(blob, signature, alignment=2):
    start = 0
    while True:
        at = blob.find(signature,start)
        if at < 0:
            return
        if at % alignment == 0:
            yield at
        start = at+1

def write_tsv(path, columns, rows):
    with path.open("w",encoding="utf-8",newline="") as f:
        w=csv.writer(f,delimiter="\t",lineterminator="\n")
        w.writerow(columns)
        w.writerows(rows)

def instruction_row(pc, insn, origin):
    return (f"{pc:06X}",insn.length,insn.flow,
            "" if insn.target is None else f"{insn.target:06X}",origin,insn.text)

def catalog_code(ops, data, cfg, out):
    limit = min(int(cfg["code_end"],16),len(ops))
    reset = int.from_bytes(data[4:8],"big")
    entries = {reset}
    entries_file = RECOMP / "work/xmvsf/entries.txt"
    if entries_file.is_file():
        for line in entries_file.read_text(encoding="utf-8").splitlines():
            line=line.split("#",1)[0].strip()
            if re.fullmatch(r"[0-9a-fA-F]+",line):
                entries.add(int(line,16))
    # Exception vectors and observed execution entries are distinct from
    # speculative word-aligned matches. Never mark a raw match as executed.
    for at in range(8,min(0x100,len(data)-3),4):
        v=int.from_bytes(data[at:at+4],"big")
        if 0x100<=v<limit and v%2==0:
            entries.add(v)
    seeds=sorted(v for v in entries if 0<=v<limit and v%2==0)
    print("Decoding from",len(seeds),"reset/vector/recorded entries",flush=True)
    insns, starts, calls=translator.discover(ops,seeds,limit)
    fields=("pc","length","flow","target","provenance","instruction")
    write_tsv(out/"instructions-local.tsv",fields,
              (instruction_row(pc,insns[pc],"reachable_candidate") for pc in sorted(insns)))
    write_tsv(out/"control-flow-local.tsv",("pc","target","flow"),
              ((f"{pc:06X}",f"{i.target:06X}",i.flow) for pc,i in sorted(insns.items()) if i.target is not None))
    write_tsv(out/"entry-points.tsv",("pc","kind"),
              [(f"{pc:06X}","seed") for pc in seeds]+[(f"{pc:06X}","call_target") for pc in sorted(calls)])
    # Identify an exact capacity signature in the data view, not decrypted opcodes.
    signature=b"".join(v.to_bytes(2,"big") for v in LEGACY_CAPACITY)
    tables=list(find_all(data,signature))
    table_rows=[]
    for at in sorted(set(tables+[0x8BC9A])):
        if at+38<=len(data):
            vals=[int.from_bytes(data[at+n:at+n+2],"big") for n in range(0,38,2)]
            table_rows.append({"address":f"{at:06X}","first_18":vals[:18],
                               "next_word_not_assumed_capacity":vals[18],
                               "legacy_signature_match":vals[:18]==LEGACY_CAPACITY})
    # Look for references by decoded operand, with an independent aligned
    # extension-word sweep to catch code not in the entry/branch discovery.
    def reasons(text):
        result=[]
        for off,label in OFFSETS.items():
            if re.search(r"0x0*"+f"{off:X}"+r"\(a[0-6](?:,|\))",text,re.I):
                result.append(label)
        for address in RAM:
            if re.search(r"\$0*"+f"{address:X}"+r"(?![0-9a-f])",text,re.I):
                result.append(f"RAM {address:06X}")
        for address in tables+[0x8BC9A]:
            if re.search(r"\$0*"+f"{address:X}"+r"(?![0-9a-f])",text,re.I):
                result.append(f"capacity-table {address:06X}")
        return sorted(set(result))
    hits={}
    for pc,i in insns.items():
        why=reasons(i.text)
        if why:
            hits[pc]=(i,"reachable_candidate",why)
    words={v.to_bytes(2,"big") for v in OFFSETS}
    longs={v.to_bytes(4,"big") for v in RAM+tables+[0x8BC9A]}
    candidate_pcs=set()
    for sig in words|longs:
        for at in find_all(ops[:limit],sig):
            for back in (2,4,6,8,10):
                if at>=back:
                    candidate_pcs.add(at-back)
    for pc in sorted(candidate_pcs-set(insns)):
        i=m68k.decode(ops,pc)
        why=reasons(i.text)
        if why:
            hits[pc]=(i,"aligned_decode_unproven",why)
    write_tsv(out/"stun-xrefs.tsv",fields+("match",),
              (instruction_row(pc,i,origin)+("; ".join(why),) for pc,(i,origin,why) in sorted(hits.items())))
    # Nearby discovered instructions, not a linear decode from a random byte.
    focus=set()
    for pc,(i,origin,why) in hits.items():
        if any("stun" in x or "dizzy" in x or "capacity" in x for x in why):
            focus.add(pc)
    context=set()
    for pc in focus:
        context.update(range(max(0,pc-40),min(limit,pc+64),2))
    write_tsv(out/"stun-context.tsv",fields,
              (instruction_row(pc,insns[pc],"reachable_candidate") for pc in sorted(context & insns.keys())))
    # General cross-references stay on disk; indexes are searchable by operand/address.
    write_tsv(out/"ram-references-local.tsv",("pc","operand","instruction"),
              ((f"{pc:06X}",m.group(0),i.text) for pc,i in sorted(insns.items())
               for m in re.finditer(r"\$(?:FF|00FF)[0-9A-F]{4}(?![0-9A-F])",i.text,re.I)))
    return {"code_limit":f"{limit:06X}","seed_count":len(seeds),"decoded_instructions":len(insns),
            "block_starts":len(starts),"call_targets":len(calls),
            "stun_reference_candidates":len(hits),"focused_references":len(focus),
            "capacity_table_candidates":table_rows,
            "warning":"Static decoded candidates are not proof of execution, field ownership or write semantics."}

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--rom",type=Path,default=RECOMP/"rom/xmvsf")
    ap.add_argument("--exe",type=Path,default=RECOMP/"build/xmvsf/xmvsf.exe")
    args=ap.parse_args()
    rom=args.rom.resolve()
    cfg=config()
    stamp=time.strftime("%Y%m%d-%H%M%S")+"-"+str(time.time_ns()%1000000000)
    out=ROOT/"test"/"rom_catalog"/("XMVSF-"+stamp)
    out.mkdir(parents=True,exist_ok=False)
    report={"schema":"xmvsf_rom_catalog_v1","set":cfg["rom_name"],
            "legacy_source":"XM8733: USA 961023 offset 8BC9A; raw FBNeo word-swapped bytes",
            "status":"incomplete"}
    try:
        inventory=scan_files(rom)
        report["inventory"]=inventory
        report["expected"]=expected_files(cfg,inventory)
        if not all(x["loose_verified"] or x["archive_matches"] for x in report["expected"]):
            raise RuntimeError("One or more configured parent ROM files are missing or CRC-mismatched; see inventory")
        env=os.environ.copy()
        env["PATH"]=r"C:\msys64\ucrt64\bin;C:\msys64\usr\bin;"+env.get("PATH","")
        with tempfile.TemporaryDirectory(prefix="xmvsf-catalog-") as tmp:
            tmp=Path(tmp)
            dump=tmp/"program.bin"
            exe=args.exe.resolve()
            if not exe.is_file():
                raise RuntimeError("Recomp executable missing: run RECOMP_BUILD.bat first")
            cmd=[str(exe),"--rom",str(rom),"--headless","--mute",
                 "--eeprom",str(tmp/"eeprom.bin"),"--settings",str(tmp/"settings.ini"),
                 "--dump-program",str(dump)]
            print("Reading actual ROM through recomp's CPS2 decryptor",flush=True)
            run=subprocess.run(cmd,cwd=RECOMP,env=env,capture_output=True,timeout=240)
            (out/"loader.log").write_bytes(run.stdout+run.stderr)
            if run.returncode or not dump.is_file() or not Path(str(dump)+".data").is_file():
                raise RuntimeError(f"Native ROM dump failed ({run.returncode}); see loader.log")
            ops=dump.read_bytes()
            data=Path(str(dump)+".data").read_bytes()
            # Validate that the loader selected the exact configured parent,
            # not another revision. Compare every swapped program file.
            program_files=[entry.split(":")[0] for entry in cfg["program"].split()]
            expected_data=bytearray()
            for name in program_files:
                if not (rom/name).is_file():
                    raise RuntimeError("Parent program loose files required for exact byte comparison: "+name)
                raw=(rom/name).read_bytes()
                if len(raw)%2:
                    raise RuntimeError("Odd-sized program file: "+name)
                expected_data.extend(bytearray(zip_swap(raw)))
            if data!=expected_data or len(ops)!=len(data):
                raise RuntimeError("Dump data is not the exact word-swapped parent ROM")
            report["data_sha256"]=hashlib.sha256(data).hexdigest()
            report["opcode_sha256"]=hashlib.sha256(ops).hexdigest()
            report["program_bytes"]=len(data)
            report["parent_data_exact_match"]=True
            report.update(catalog_code(ops,data,cfg,out))
            report["status"]="complete"
    except Exception as exc:
        report["error"]=str(exc)
        print("CATALOG ERROR:",exc,file=sys.stderr)
    finally:
        (out/"catalog.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
        bundle=out.with_suffix(".zip")
        with zipfile.ZipFile(bundle,"w",compression=zipfile.ZIP_DEFLATED) as z:
            for p in sorted(out.iterdir()):
                if p.is_file() and not p.name.endswith("-local.tsv"):
                    z.write(p,p.name)
        print("CATALOG",report["status"],"\nLocal research:",out,"\nHandoff ZIP:",bundle,flush=True)
    return 0 if report["status"]=="complete" else 1

def zip_swap(raw):
    swapped=bytearray(len(raw))
    swapped[0::2]=raw[1::2]
    swapped[1::2]=raw[0::2]
    return swapped

if __name__=="__main__":
    raise SystemExit(main())

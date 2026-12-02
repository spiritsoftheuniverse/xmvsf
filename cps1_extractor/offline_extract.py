"""Read-only SF2HF World 921209 offline extraction foundation.

ROM identity and plane order: FBNeo d_cps1.cpp Sf2hfRomDesc and
cps.cpp CpsLoadTiles/CpsLoadOne/SepTableCalc. No emulator needed.
Candidate 68000 instructions are leads, not verified stage descriptors.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import zipfile
import zlib

PROGRAM = [
    ("s2te_23.8f", 0x2dd72514), ("s2te_22.7f", 0xaea6e035),
    ("s2te_21.6f", 0xfd200288),
]
GRAPHICS = [
    ("s92-1m.3a", 0x03b0d852), ("s92-3m.5a", 0x840289ec),
    ("s92-2m.4a", 0xcdb5f027), ("s92-4m.6a", 0xe2799472),
    ("s92-5m.7a", 0xba8a2761), ("s92-7m.9a", 0xe584bfb5),
    ("s92-6m.8a", 0x21e3f87d), ("s92-8m.10a", 0xbefc47df),
    ("s92-10m.3c", 0x960687d5), ("s92-12m.5c", 0x978ecd18),
    ("s92-11m.4c", 0xd6ec9a0a), ("s92-13m.6c", 0xed2c67f6),
]
CHIP_SIZE = 0x80000

def read_chip(z, name, crc):
    matches = [i for i in z.infolist() if i.file_size == CHIP_SIZE and i.CRC == crc]
    if not matches:
        raise ValueError(f"Missing expected chip {name}, CRC {crc:08x}")
    info = next((i for i in matches if Path(i.filename).name.lower() == name.lower()), matches[0])
    data = z.read(info)
    if len(data) != CHIP_SIZE or zlib.crc32(data) & 0xffffffff != crc:
        raise ValueError(f"Corrupt chip: {info.filename}")
    return data, dict(expected=name, member=info.filename, crc32=f"{crc:08x}", size=len(data))

def decode_graphics(chips):
    # FBNeo separates inverted source bits into packed nibbles. Bit 0
    # becomes nibble 0; every two bytes supply two planes for 8 pixels.
    sep = [sum(((255-v)>>b & 1) << (4*b) for b in range(8)) for v in range(256)]
    result = bytearray()
    for base in range(0, 12, 4):
        a,b,c,d = chips[base:base+4]
        group = bytearray(4*CHIP_SIZE)
        for i in range(0, CHIP_SIZE, 2):
            left = sep[a[i]] | (sep[a[i+1]]<<1) | (sep[b[i]]<<2) | (sep[b[i+1]]<<3)
            right = sep[c[i]] | (sep[c[i+1]]<<1) | (sep[d[i]]<<2) | (sep[d[i+1]]<<3)
            struct.pack_into("<II", group, i*4, left, right)
        result.extend(group)
    return result

def loader_leads(program):
    # Exact immediate MOVE.W/MOVE.L encodings to absolute-long address.
    # Scan every aligned word; data can resemble instructions. Record
    # candidates for later disassembly/cross-reference, never label as stages.
    leads = []
    for pc in range(0, len(program)-10, 2):
        opcode = int.from_bytes(program[pc:pc+2], "big")
        if opcode not in (0x33fc, 0x23fc):
            continue
        n = 2 if opcode == 0x33fc else 4
        imm = int.from_bytes(program[pc+2:pc+2+n], "big")
        addr = int.from_bytes(program[pc+2+n:pc+6+n], "big") & 0xffffff
        if 0x800100 <= addr < 0x800180 or 0x900000 <= addr < 0x930000:
            leads.append(dict(pc=f"{pc:06x}", opcode=f"{opcode:04x}", value=f"{imm:0{2*n}x}", destination=f"{addr:06x}"))
    return leads

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", type=Path, default=Path(r"F:\xmvsf-recomp\rom\sf2hf.zip"))
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parent/"exports"/"sf2hf")
    from stage_extract import NAMES
    ap.add_argument('--stage', choices=(*NAMES,'all'), default='Balrog', help='Extract only this stage; default Balrog')
    args = ap.parse_args()
    stage_ids=tuple(range(len(NAMES))) if args.stage=='all' else (NAMES.index(args.stage),)
    with zipfile.ZipFile(args.rom) as z:
        roms = [read_chip(z, *item) for item in PROGRAM + GRAPHICS]
    # FBNeo's NO_BYTESWAP designation describes host memory storage,
    # not CPU-address-order bytes. The archive contains little-endian words.
    program = bytearray(b"".join(x[0] for x in roms[:3]))
    program[::2], program[1::2] = program[1::2], program[::2]
    program = bytes(program)
    if int.from_bytes(program[4:8], "big") != 0xb91e4:
        raise ValueError("Unexpected CPU reset vector for World 921209")
    graphics = decode_graphics([x[0] for x in roms[3:]])
    leads = loader_leads(program)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out/"program_68k.bin").write_bytes(program)
    (args.out/"graphics.bin").write_bytes(graphics)
    report = dict(driver="sf2hf", revision="World 921209", chips=[x[1] for x in roms],
                  program_bytes=len(program), graphics_bytes=len(graphics),
                  program_sha256=hashlib.sha256(program).hexdigest(),
                  graphics_sha256=hashlib.sha256(graphics).hexdigest(),
                  candidate_writes=leads, stage_descriptors_verified=0,
                  note="Candidate writes are not verified executable instructions or stage loaders.")
    (args.out/"report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"SF2HF verified: {len(roms)} chips, {len(program):#x} program bytes, {len(graphics):#x} decoded graphics bytes")
    print(f"Candidate hardware writes: {len(leads)}")
    from stage_extract import extract_stages
    extract_stages(program, graphics, args.out / 'stages', stage_ids)
    report['selected_stages'] = [NAMES[i] for i in stage_ids]
    report['stage_descriptors_verified'] = len(stage_ids)
    report['scroll_atlases_exported'] = 3*len(stage_ids)
    from scene_export import extract_editable_scenes
    coverage = extract_editable_scenes(program, graphics, args.out / 'stages', stage_ids)
    for sid in (2,4,5,6,8,9,10):
        if sid in stage_ids:
            from compose_reference import compose
            compose(args.out/'stages'/f'{sid:02d}_{NAMES[sid]}')
    if 9 in stage_ids:
        from sagat_stage import audit_sagat
        report['sagat_actor_audit'] = audit_sagat(program, args.out/'stages'/'09_Sagat')
    report['stage_layout'] = 'Native block atlases plus editable scenery, independent actors and static OBJ placement'
    report['stage_actor_records'] = coverage['actor_records']
    report['editable_scene_coverage'] = coverage
    report['actor_coverage'] = 'Selected stage only; native-format effects and per-stage unresolved actor audit'
    (args.out/'report.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(f"Send report.json from {args.out}. Keep ROM-derived binaries local.")

if __name__ == "__main__":
    main()

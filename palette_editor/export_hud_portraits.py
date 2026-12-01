#!/usr/bin/env python3
"""Extract native XMVSF health-HUD faces, not the character-select portraits.

No emulator, Pillow, or ROM modification required. Reads CRC-checked local ROMs.
The portrait atlas is 19 groups of three 16x32 OBJ columns, packed across
16-column tile rows. The second tile in each column is at tile + 0x10.
Names are assigned from replay-proven IDs, a validated program table,
visual atlas inspection or explicit mappings. The extra Bison face is not exported; provenance is saved in the manifest.
"""
import argparse
import json
import re
import struct
import zlib
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
NAMES = ("Wolverine", "Cyclops", "Storm", "Rogue", "Gambit", "Sabretooth",
         "Juggernaut", "Magneto", "Apocalypse", "Ryu", "Ken", "Chun-Li",
         "Dhalsim", "Zangief", "M. Bison", "Akuma", "Charlie", "Cammy",
         "Chun-Li (Alpha)")
# Actual native OAM + fighter record evidence from the four F9 captures.
KNOWN = {0: 0, 2: 2, 3: 5, 4: 6, 6: 4, 7: 3}  # replay-proven
# Remaining playable faces identified from the extracted indexed atlas
# and checked against their original body palette colors. Group 8 has
# the same cap silhouette as Bison; Apocalypse's slot is inferred by
# elimination, not independently verified by a native OAM capture.
VISUAL = {1: 1, 5: 7, 9: 9, 10: 10, 11: 18, 12: 14,
          13: 15, 14: 16, 15: 17, 16: 12, 17: 13, 18: 11}
# Bison's lower-row portrait uses the light visor/metal pens where the
# cap's dark band needs the lower native shades. Keep the source indices.
BISON_PEN_MAP = (0,1,2,3,4,5,7,8,8,9,10,11,12,13,14,15)
# Portrait-only primary red ramp, quantized to CPS2 4-bit channels.
# Preserve all five distinct steps; leave custom fighter palettes alone.
BISON_PRIMARY_RED = (0xE53, 0xD22, 0xB11, 0x811, 0x500)
FIRST = 0x15BB0
GFX = (("xvs.13m", 0xF6684EFD), ("xvs.15m", 0x29109221),
       ("xvs.17m", 0x92DB3474), ("xvs.19m", 0x3733473C),
       ("xvs.14m", 0xBCAC2E41), ("xvs.16m", 0xEA04A272),
       ("xvs.18m", 0xB0DEF86A), ("xvs.20m", 0x4B40FF9F))


def columns(group):
    return [FIRST + ((3*group+i)//16)*32 + (3*group+i)%16 for i in range(3)]


def read_set(path):
    if path.is_dir():
        paths = {p.name.lower(): p for p in path.iterdir() if p.is_file()}
        def read(name):
            return paths[name.lower()].read_bytes()
    else:
        with ZipFile(path) as archive:
            files = {Path(n).name.lower(): n for n in archive.namelist() if not n.endswith("/")}
            contents = {name: archive.read(n) for name, n in files.items()
                        if re.match(r"^xvs.*$", name)}
        def read(name):
            return contents[name.lower()]
    def checked(name, crc):
        data = read(name)
        if zlib.crc32(data) != crc:
            raise ValueError(f"{name}: unexpected CRC {zlib.crc32(data):08X}")
        return data
    graphics = [checked(name, crc) for name, crc in GFX]
    if any(len(g) != 0x400000 for g in graphics):
        raise ValueError("Unexpected graphics ROM size")
    raw05 = checked("xvs.05a", 0x7DB6025D)
    # Data ROM word order as machine/romset.cpp exposes it.
    def swap(raw):
        data = bytearray(len(raw))
        data[0::2], data[1::2] = raw[1::2], raw[0::2]
        return bytes(data)
    # Scan all available, matching program ROMs for a character-index table.
    programs = []
    for name, crc, base in (
        ("xvse.03f", 0xDB06413F, 0), ("xvse.04f", 0xEF015AEF, 0x80000),
        ("xvs.05a", 0x7DB6025D, 0x100000), ("xvs.06a", 0xE8E2C75C, 0x180000),
        ("xvs.07", 0x08F0ABED, 0x200000), ("xvs.08", 0x81929675, 0x280000),
        ("xvs.09", 0x9641F36B, 0x300000)):
        try:
            raw = checked(name, crc)
        except KeyError:
            continue
        programs.append((base, swap(raw)))
    return graphics, swap(raw05), programs


def decode_tile(graphics, tile):
    # Reproduce the four 16-bit lane join and the recomp's 2 MiB
    # Unshuffle without allocating or decoding the entire 32 MiB atlas.
    out = bytearray()
    for pos in range(tile*128, tile*128+128, 8):
        bank, offset = divmod(pos, 0x200000)
        word = offset//8
        original = (word*2) % (0x200000//8) + word//(0x200000//16)
        joined = bank*0x200000 + original*8
        group, rel = divmod(joined, 0x1000000)
        lane_offset = rel//4
        planes = b"".join(graphics[group*4+n][lane_offset:lane_offset+2]
                          for n in range(4))
        if len(planes) != 8:
            raise ValueError(f"Tile {tile:06X} outside graphics")
        # Unpack from video.cpp: four one-bit planes, left bit first.
        for half in (0, 4):
            out.extend(sum(((planes[half+b] >> shift)&1)<<b for b in range(4))
                       for shift in range(7, -1, -1))
    return out


def portrait(graphics, group):
    pixels = bytearray(48*32)
    for col, tile in enumerate(columns(group)):
        for ty in (0, 1):
            data = decode_tile(graphics, tile+ty*16)
            for y in range(16):
                at = (ty*16+y)*48+col*16
                pixels[at:at+16] = data[y*16:(y+1)*16]
    return pixels


def native_palette(program, who, bank):
    address = struct.unpack_from(">I", program, 0x145A8+who*4)[0]
    offset = address-0x100000+bank*0x60
    if not 0 <= offset <= len(program)-32:
        raise ValueError(f"Palette pointer outside xvs.05a for {NAMES[who]}")
    words = struct.unpack_from(">16H", program, offset)
    # Board's health HUD uses the fighter's first palette row.
    # Full brightness RGB for editing, identical to Palette Studio colors.
    palette = [tuple(((word >> shift)&15)*17 for shift in (8,4,0)) for word in words]
    if who == 14:
        palette = [palette[i] for i in BISON_PEN_MAP]
        if bank == 0:
            for pen, rgb in enumerate(BISON_PRIMARY_RED, 1):
                palette[pen] = tuple(((rgb >> shift)&15)*17 for shift in (8,4,0))
    return palette


def find_mapping(programs):
    # Find native ID ordered portrait tables, possibly embedded in
    # larger records, using all six capture-confirmed anchors. Do not
    # accept a guess based on a lone tile value or a partial permutation.
    low = {columns(g)[0]&0xffff: g for g in range(19)}
    hits = {}
    needle = struct.pack(">H", columns(0)[0]&0xffff)
    for base, data in programs:
        start = 0
        while True:
            at = data.find(needle, start)
            if at < 0:
                break
            start = at+1
            if at&1:
                continue
            for stride in range(2, 65, 2):
                if at+18*stride+2 > len(data):
                    break
                if any(struct.unpack_from(">H", data, at+who*stride)[0] !=
                       columns(group)[0]&0xffff for who, group in KNOWN.items()):
                    continue
                seq = tuple(low.get(struct.unpack_from(">H", data, at+i*stride)[0], -1)
                            for i in range(19))
                if set(seq) == set(range(19)):
                    hits.setdefault(seq, []).append({"address":f"0x{base+at:06X}", "stride":stride})
    if len(hits) == 1:
        seq, locations = next(iter(hits.items()))
        return dict(enumerate(seq)), locations
    return dict(KNOWN), []


def chunk(kind, data):
    return struct.pack(">I", len(data))+kind+data+struct.pack(">I", zlib.crc32(kind+data))


def write_png(path, pixels, palette, width=48, height=32):
    # Indexed PNG preserves all 16 original pens; CPS2 pen 15 transparent.
    raw = b"".join(b"\0"+bytes(pixels[y*width:(y+1)*width]) for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+
        chunk(b"IHDR", struct.pack(">2I5B", width,height,8,3,0,0,0))+
        chunk(b"PLTE", bytes(c for rgb in palette for c in rgb))+
        chunk(b"tRNS", b"\xff"*15+b"\0")+
        chunk(b"IDAT", zlib.compress(raw,9))+chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, default=ROOT/"recomp"/"rom"/"xmvsf",
                        help="extracted ROM folder or xmvsf.zip")
    parser.add_argument("--out", type=Path, default=ROOT/"_art"/"combathud"/"portraits")
    parser.add_argument("--both", action="store_true", help="legacy option; only primary portraits are exported")
    parser.add_argument("--map", type=Path, help="JSON object of decimal ROM indices -> atlas groups")
    args = parser.parse_args()
    graphics, program, programs = read_set(args.rom)
    mapping, tables = find_mapping(programs)
    provenance = {i: "program-table" if tables else "native-OAM" for i in mapping}
    if not tables:
        mapping.update(VISUAL)
        provenance.update({i: "visual-atlas" for i in VISUAL})
    # Group 8 is an extra Bison face, not a playable character.
    mapping.pop(8, None)
    provenance.pop(8, None)
    if args.map:
        supplied = {int(k):int(v) for k,v in json.loads(args.map.read_text()).items()}
        if any(not 0<=k<19 or not 0<=v<19 for k,v in supplied.items()):
            raise ValueError("Map indices and groups must be 0..18")
        if any(mapping[k]!=v for k,v in supplied.items() if k in KNOWN or tables):
            raise ValueError("Map conflicts with known portrait ownership")
        mapping.update(supplied)
        provenance.update({i: 'explicit-map' for i in supplied})
    if len(set(mapping.values())) != len(mapping):
        raise ValueError("Multiple characters map to one atlas group")
    inverse = {g:i for i,g in mapping.items()}
    args.out.mkdir(parents=True, exist_ok=True)
    neutral = [(i*17,)*3 for i in range(16)]
    entries = []
    for group in range(19):
        if group == 8:
            continue
        pixels = portrait(graphics, group)
        who = inverse.get(group)
        if who is None:
            stem = f"atlas_{group:02d}_unidentified"
            write_png(args.out/(stem+".png"), pixels, neutral)
        else:
            slug = re.sub(r"[^a-z0-9]+","_",NAMES[who].lower()).strip("_")
            stem = f"{who*2:02X}_{slug}"
            write_png(args.out/(stem+".png"),pixels,native_palette(program,who,0))
            old_k = args.out/(stem+"_K.png")
            if old_k.is_file():
                old_k.unlink()
        entries.append({"group":group,"character":NAMES[who] if who is not None else None,
                        "rom_id":f"0x{who*2:02X}" if who is not None else None,
                        "identity_source":provenance.get(who),
                        "tiles":[f"0x{t:05X}" for t in columns(group)],
                        "decoded_offsets":[f"0x{t*128:06X}" for t in columns(group)],
                        "file":stem+".png"})
    # Optional inspection atlas: six columns, all source pixels intact.
    # RGBA contact sheet would lose indexed data; the individual files are
    # the authoritative editable exports.
    sheet = bytearray([15])*(48*5*32*4)
    for group in range(19):
        pix = portrait(graphics,group)
        for y in range(32):
            at = (group//5*32+y)*240+group%5*48
            sheet[at:at+48]=pix[y*48:(y+1)*48]
    write_png(args.out/"atlas_indexed.png",sheet,neutral,240,128)
    # Per-character palettes require an RGBA sheet; individual PNGs stay indexed.
    rgba = bytearray(240*128*4)
    for group in range(19):
        if group == 8:
            continue
        who = inverse.get(group)
        palette = native_palette(program,who,0) if who is not None else neutral
        pix = portrait(graphics,group)
        for y in range(32):
            for x in range(48):
                pen = pix[y*48+x]
                at = ((group//5*32+y)*240+group%5*48+x)*4
                rgba[at:at+4] = bytes((*palette[pen],0 if pen==15 else 255))
    raw = b"".join(b"\0"+rgba[y*240*4:(y+1)*240*4] for y in range(128))
    (args.out/"atlas_color.png").write_bytes(b"\x89PNG\r\n\x1a\n"+
        chunk(b"IHDR",struct.pack(">2I5B",240,128,8,6,0,0,0))+
        chunk(b"IDAT",zlib.compress(raw,9))+chunk(b"IEND",b""))
    # Remove only obsolete extractor-generated unidentified previews.
    for group in inverse:
        old = args.out/f"atlas_{group:02d}_unidentified.png"
        if old.is_file():
            old.unlink()
    for name in ("10_apocalypse.png", "10_apocalypse_K.png", "atlas_08_unidentified.png"):
        old = args.out/name
        if old.is_file():
            old.unlink()
    manifest = {"source":"CPS2 original health HUD", "size":[48,32],
                "excluded_groups":[8],"bison_pen_map":BISON_PEN_MAP,
                "bison_primary_red":[f"0x{v:03X}" for v in BISON_PRIMARY_RED],
                "program_tables":tables,"known_count":len(mapping),
                "portraits":entries}
    (args.out/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
    print(f"Exported 18 primary indexed portraits; {len(mapping)} identified by character.")
    print(f"Output: {args.out}")
    if len(mapping)!=18:
        print("Unidentified images retain original indices with neutral preview colors.")
        print("Use --map to supply remaining character-index -> atlas-group pairs.")


if __name__ == "__main__":
    main()

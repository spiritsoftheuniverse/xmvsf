"""Validate the local parent ZIP against the exact imported FBNeo driver table."""
from pathlib import Path
import re
import sys
import zipfile

def main():
    game, archive = sys.argv[1:]
    names = {"mshvsf": "Mshvsf", "xmvsf": "Xmvsf"}
    source = Path(__file__).resolve().parent.parent / "cps1_extractor" / "FBNeo/src/burn/drv/capcom/d_cps2.cpp"
    text = source.read_text(encoding="utf-8", errors="replace")
    table = re.search(r"static struct BurnRomInfo\s+" + names[game] + r"RomDesc\[\]\s*=\s*\{(.*?)\};", text, re.S)
    if not table:
        raise ValueError("Expected driver ROM table not found")
    required = re.findall(r'\{\s*"([^"]+)"\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*(0x[0-9a-fA-F]+)', table.group(1))
    if not required or not any(name.endswith(".key") for name, _, _ in required):
        raise ValueError("ROM table is incomplete")
    with zipfile.ZipFile(archive) as z:
        by_crc = {(item.file_size, item.CRC) for item in z.infolist()}
        missing = [(name, size, crc) for name, size, crc in required
                   if (int(size, 16), int(crc, 16)) not in by_crc]
        if missing:
            for name, size, crc in missing:
                print(f"Missing or incorrect: {name} size={size} CRC={crc}")
            raise ValueError(f"{len(missing)} of {len(required)} ROMs do not match this donor")
        corrupt = z.testzip()
        if corrupt:
            raise ValueError(f"Corrupted ZIP member: {corrupt}")
    print(f"ROM verification PASS: {len(required)} files including encryption key.", flush=True)

if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, zipfile.BadZipFile) as exc:
        print(f"ROM verification failed: {exc}", file=sys.stderr)
        sys.exit(1)

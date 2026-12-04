"""Stream native FBNeo evidence without PNGs or external packages."""
import gzip
from pathlib import Path
import sys

FIELDS = (
    ("work_ram", 0x10000), ("object_ram", 0x10000),
    ("video_ram", 0x30000), ("registers", 0x100),
    ("fregs", 0x10), ("latched_registers", 0x100),
    ("latched_fregs", 0x10), ("saved_palette", 0x2000),
    ("inputs", 19),
)
SIZE = sum(n for _, n in FIELDS)

def frames(path):
    prev = 0
    with gzip.open(path, "rb") as f:
        while True:
            block = f.read(SIZE)
            if not block:
                return
            if len(block) != SIZE:
                raise ValueError("truncated native snapshot")
            prev ^= int.from_bytes(block, "little")
            raw = prev.to_bytes(SIZE, "little")
            offset = 0
            fields = {}
            for name, size in FIELDS:
                fields[name] = raw[offset:offset+size]
                offset += size
            yield fields

if __name__ == "__main__":
    path = Path(sys.argv[1])
    if path.is_dir():
        path /= "native_state.gz"
    print(f"Validated {sum(1 for _ in frames(path))} snapshots, {SIZE} bytes each")

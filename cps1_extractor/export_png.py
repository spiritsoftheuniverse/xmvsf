"""Convert complete CPS1 native captures to PNG without third-party packages."""
from pathlib import Path
import json
import struct
import zlib

root = Path(__file__).resolve().parent / "captures"
names = ("native", "background", "scroll1", "scroll2", "scroll3", "objects")

def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)

def encode_png(data, w, h):
    if len(data) != w * h * 4:
        raise ValueError(f"Expected {w*h*4} RGBA bytes, got {len(data)}")
    stride = 4 * w
    pixels = b"".join(b"\0" + data[y*stride:(y+1)*stride] for y in range(h))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(pixels, 6))
            + chunk(b"IEND", b""))

def main():
    count = 0
    for folder in sorted(root.glob("shot_*")):
        status = folder / "STATUS.txt"
        if not status.is_file() or status.read_text().strip() != "COMPLETE":
            continue
        meta = json.loads((folder / "frame.json").read_text())
        w, h = meta["width"], meta["height"]
        for name in names:
            data = (folder / f"{name}.rgba").read_bytes()
            (folder / f"{name}.png").write_bytes(encode_png(data, w, h))
        print(f"{folder.name}: {w}x{h} frame {meta['frame']} — six PNGs")
        count += 1
    if not count:
        raise SystemExit("No completed captures. Launch SF2HF and run CAPTURE.bat.")
if __name__ == "__main__":
    main()

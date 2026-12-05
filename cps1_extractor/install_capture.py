from pathlib import Path
import re
import shutil

root = Path(__file__).resolve().parent
target = root / "FBNeo/src/burn/drv/capcom/cps_draw.cpp"
header = root / "cps1_capture.h"
if not target.is_file():
    raise SystemExit("FBNeo donor missing. Run COPY_FBNEO.ps1 first.")
text = target.read_bytes().decode("utf-8", errors="surrogateescape")
marker = '#include "cps1_capture.h"'
call = '    cps1_extract::capture(); // CPS1_EXTRACT'
if marker not in text:
    pattern = r'(?m)^INT32\s+CpsDraw\s*\(\s*(?:void)?\s*\)\s*\{'
    matches = list(re.finditer(pattern, text))
    if len(matches) != 1 or 'Cps1Layers()' not in text:
        raise SystemExit("Unsupported donor cps_draw.cpp; no source changed.")
    m = matches[0]
    text = text[:m.start()] + marker + '\n\n' + text[m.start():]
    # Call after the complete native draw, before returning to the frontend.
    start = text.index(marker)
    m = re.search(pattern, text[start:])
    body = start + m.end()
    draw = re.search(r'\bDoDraw\s*\(\s*CpsRecalcPal\s*\)\s*;', text[body:])
    if not draw:
        raise SystemExit("Native DoDraw call not found; no source changed.")
    end = body + draw.end()
    text = text[:end] + '\n' + call + text[end:]
    target.write_bytes(text.encode("utf-8", errors="surrogateescape"))
elif call not in text:
    raise SystemExit("Incomplete existing hook; inspect donor.")
installed = target.with_name(header.name)
# Preserve incremental compilation when the installed header is unchanged.
if not installed.is_file() or installed.read_bytes() != header.read_bytes():
    shutil.copyfile(header, installed)
print("CPS1 capture installed in isolated donor.")

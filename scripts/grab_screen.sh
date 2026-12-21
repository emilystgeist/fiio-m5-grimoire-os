#!/usr/bin/env bash
set -e
NAME="${1:-screen}"
OUT="screenshots/${NAME}.png"

adb shell "dd if=/dev/fb0 bs=115200 count=2 of=/tmp/fb.raw 2>/dev/null; cat /sys/class/graphics/fb0/pan 2>/dev/null" > /tmp/m5_pan.txt
adb pull /tmp/fb.raw /tmp/m5_fb.raw >/dev/null
YOFF=$(tr -d '\r\n' < /tmp/m5_pan.txt | cut -d',' -f2)

python3 - "$OUT" "${YOFF:-0}" << 'PY'
import sys, struct
from PIL import Image

out_path = sys.argv[1]
yoff = int(sys.argv[2]) if sys.argv[2].isdigit() else 0

with open("/tmp/m5_fb.raw", "rb") as f:
    data = f.read()

offset = 115200 if (yoff >= 240 and len(data) >= 230400) else 0
page = data[offset:offset + 115200]

img = Image.new("RGB", (240, 240))
px = img.load()
for y in range(240):
    for x in range(240):
        idx = (y * 240 + x) * 2
        val = struct.unpack_from("<H", page, idx)[0]
        r = ((val >> 11) & 0x1F) * 255 // 31
        g = ((val >> 5)  & 0x3F) * 255 // 63
        b = (val & 0x1F)         * 255 // 31
        px[x, y] = (r, g, b)

img.save(out_path)
print(f"Saved {out_path} ({len(data)} bytes, yoffset={yoff})")
PY

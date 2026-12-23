"""The largest picture (PNG) of a Windows icon: python tools/icon_png.py ICON.ico OUT.png (the window and menu icon on Linux)."""
import struct
import sys

data = open(sys.argv[1], 'rb').read()
count = struct.unpack('<HHH', data[:6])[2]
best = max((struct.unpack('<BBBBHHII', data[6 + 16 * i:22 + 16 * i]) for i in range(count)), key=lambda e: e[0] or 256)
png = data[best[7]:best[7] + best[6]]
assert png[:4] == b'\x89PNG', 'the largest icon frame is not a PNG'
open(sys.argv[2], 'wb').write(png)

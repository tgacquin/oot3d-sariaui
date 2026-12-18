# SPDX-License-Identifier: GPL-2.0-or-later
"""Build the title credits from the standard HD curves into the HD text library."""
import io
import json
import struct
from pathlib import Path

from PIL import Image, ImageDraw

from generate import points
from outlines import PATHS

# CityHash64 of the 256x64 IA8 sheet in zelda_mag/Model/copy_nintendo.cmb (USA and EUR).
KEY = 'e05602e40f00dec3'
LIBRARY = Path(__file__).resolve().parents[3] / 'src/oot3d/hd_text/artwork.bin'
# Match the neighboring o. The ascender takes 15 of the 48 units between
# stroke centers in Nintendo, leaving 33 for the bowl (6.4 in outline units).
TITLE_B = ['M .9 3 L .9 12.19', *PATHS['o']]
TITLE_D = ['M 7.2 3 L 7.2 12.19', *PATHS['o']]
# A broader turn on the title's 9. Both curves meet horizontally at the
# baseline, with matching curvature and a longer rise on the right.
TITLE_NINE = [
    'M 1.04 11.23 C 1.53 12.14057 2.43 12.47557 3.47 12.47557 '
    'C 5.55 12.47557 6.3 11.13557 6.3 7.5 C 6.3 5 5.2 3.9 3.4 3.9 '
    'C 1.8 3.9 .7 4.9 .7 6.6 C .7 9.7 4.8 9.7 6.2 7.3',
]
TITLE_PATHS = {**PATHS, 'b': TITLE_B, 'd': TITLE_D, '9': TITLE_NINE}
# Inclusive ink bounds from the approved 3456-wide layout, spaces implicit.
LINES = [
    ('©1998-2011Nintendo', [
        (1459,1521,1686,1748), (1555,1570,1692,1741), (1580,1618,1689,1743),
        (1626,1664,1689,1743), (1670,1709,1689,1743), (1730,1751,1715,1719),
        (1775,1810,1689,1741), (1818,1854,1689,1743), (1864,1879,1691,1741),
        (1904,1919,1691,1741), (1956,1992,1691,1741), (2003,2009,1689,1741),
        (2018,2049,1704,1741), (2054,2071,1695,1742), (2076,2108,1704,1743),
        (2116,2147,1704,1741), (2152,2187,1689,1743), (2192,2228,1704,1743),
    ]),
    ('CodevelopedbyGREZZO', [
        (1445,1485,1784,1837), (1492,1527,1799,1837), (1532,1567,1784,1837),
        (1572,1606,1798,1838), (1609,1639,1799,1835), (1644,1676,1799,1837),
        (1684,1690,1786,1835), (1696,1730,1798,1837), (1739,1770,1798,1849),
        (1775,1809,1798,1837), (1814,1848,1784,1837), (1880,1911,1784,1836),
        (1914,1944,1800,1849), (1974,2016,1783,1837), (2026,2063,1785,1835),
        (2072,2106,1785,1835), (2112,2147,1785,1835), (2152,2187,1785,1836),
        (2196,2241,1783,1837),
    ]),
]


def render():
    # Work in texture space so the native title model still owns layout and fading.
    aa = 8
    width, height = 256 * 4, 64 * 4
    alpha = Image.new('L', (width * aa, height * aa))
    pen = ImageDraw.Draw(alpha)
    sx, sy = 4 * aa / 3.629, 4 * aa / 3.635
    for text, boxes in LINES:
        assert len(text) == len(boxes)
        for char, (left, right, top, bottom) in zip(text, boxes):
            paths = [points(p) for p in TITLE_PATHS[char]]
            xs, ys = zip(*(point for path in paths for point in path))
            x0, y0 = min(xs), min(ys)
            dx = (right - left - 6) / (max(xs) - x0 or 1)
            dy = (bottom - top - 6) / (max(ys) - y0 or 1)
            stroke = round({'©': 4.55, '-': 5}.get(char, 6.15) * sx)
            radius = (stroke - 1) / 2
            for path in paths:
                line = [((left + 3.5 + (x - x0) * dx - 1382.88) * sx,
                         (top + 3.5 + (y - y0) * dy - 1658.27) * sy) for x, y in path]
                pen.line(line, fill=168, width=stroke)
                for x, y in line:
                    pen.ellipse((x-radius, y-radius, x+radius, y+radius), fill=168)
    image = Image.new('RGBA', (width, height), (254, 255, 252))
    image.putalpha(alpha.resize(image.size, Image.Resampling.BOX))
    stream = io.BytesIO()
    image.save(stream, format='PNG')
    return stream.getvalue()


def main():
    data = LIBRARY.read_bytes()
    start = 4 + struct.unpack_from('<I', data)[0]
    table = json.loads(data[4:start])
    sprites = data[start:]
    png = render()
    if KEY in table:
        _, _, offset, length = table[KEY][3][0]['ink']
        if sprites[offset:offset+length] == png:
            return
        # Moving the updated sheet to the end must preserve later sprite offsets.
        sprites = sprites[:offset] + sprites[offset+length:]
        for _, _, _, layers in table.values():
            for layer in layers:
                for name in ('ink', 'face', 'background'):
                    if name in layer and layer[name][2] >= offset + length:
                        layer[name][2] -= length
    sprite = [0, 0, len(sprites), len(png)]
    table[KEY] = [256, 64, 5, [dict(type='standard', clear=[[0, 0, 256, 64]],
                                  ink=sprite, face=sprite)]]
    header = json.dumps(table, separators=(',', ':')).encode()
    LIBRARY.write_bytes(struct.pack('<I', len(header)) + header + sprites + png)


if __name__ == '__main__':
    main()

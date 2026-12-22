#!/usr/bin/env python3
"""Draws web/favicon.ico and web/apple-touch-icon.png from web/favicon.svg (Safari needs these:
it does not show SVG favicons). No extra packages needed.

  python3 tools/make_icons.py

Only simple SVGs are understood: a viewBox plus <rect> elements with x, y, width, height, rx and
fill="rgb(r,g,b)" - which is all favicon.svg uses. Run tools/embed_html.py afterwards.
"""
import re
import struct
import sys
import zlib
from pathlib import Path

WEB = Path(__file__).resolve().parent.parent / "web"
SAMPLES = 4          # anti-aliasing: SAMPLES x SAMPLES points per pixel


def parse_svg(text):
    text = re.sub(r"<metadata>.*?</metadata>", "", text, flags=re.S)
    vb = re.search(r'viewBox=[\'"]\s*0 0 (\d+(?:\.\d+)?) (\d+(?:\.\d+)?)', text)
    if not vb or vb.group(1) != vb.group(2):
        sys.exit("favicon.svg needs a square viewBox starting at 0 0")
    rects = []
    for m in re.finditer(r"<rect\b([^>]*?)/?>", text):
        a = dict(re.findall(r'([\w:-]+)=[\'"]([^\'"]*)[\'"]', m.group(1)))
        fill = re.fullmatch(r"rgb\((\d+),(\d+),(\d+)\)", a.get("fill", ""))
        if not fill:
            sys.exit(f"unsupported fill in favicon.svg: {a.get('fill')!r} (use rgb(r,g,b))")
        rects.append((float(a.get("x", 0)), float(a.get("y", 0)), float(a["width"]), float(a["height"]),
                      float(a.get("rx", 0)), tuple(int(v) for v in fill.groups())))
    if not rects:
        sys.exit("no <rect> elements found in favicon.svg")
    return float(vb.group(1)), rects


def inside(r, px, py):
    x, y, w, h, rx, _ = r
    if not (x <= px < x + w and y <= py < y + h):
        return False
    cx = min(max(px, x + rx), x + w - rx)          # nearest point of the inner rectangle
    cy = min(max(py, y + rx), y + h - rx)
    return (px - cx) ** 2 + (py - cy) ** 2 <= rx * rx


def render(size, view, rects, square_background=False):
    """Returns RGBA bytes (straight alpha)."""
    if square_background:                            # for apple-touch-icon: iOS rounds the corners itself
        x, y, w, h, _, c = rects[0]
        rects = [(x, y, w, h, 0.0, c)] + rects[1:]
    scale = view / size
    out = bytearray()
    n = SAMPLES * SAMPLES
    for py in range(size):
        for px in range(size):
            covered = 0
            rs = gs = bs = 0
            for sy in range(SAMPLES):
                for sx in range(SAMPLES):
                    x = (px + (sx + .5) / SAMPLES) * scale
                    y = (py + (sy + .5) / SAMPLES) * scale
                    for r in reversed(rects):
                        if inside(r, x, y):
                            rs += r[5][0]; gs += r[5][1]; bs += r[5][2]
                            covered += 1
                            break
            if covered:
                out += bytes((rs // covered, gs // covered, bs // covered, covered * 255 // n))
            else:
                out += bytes((0, 0, 0, 0))
    return bytes(out)


def png(size, rgba):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + rgba[y * size * 4:(y + 1) * size * 4] for y in range(size))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def ico(images):
    """images: list of (size, rgba). Classic BMP-format entries, which every browser reads."""
    entries, blobs, offset = b"", b"", 6 + 16 * len(images)
    for size, rgba in images:
        rows = [rgba[y * size * 4:(y + 1) * size * 4] for y in range(size)]
        bgra = b"".join(b"".join(bytes((p[2], p[1], p[0], p[3])) for p in (row[i:i + 4] for i in range(0, len(row), 4))) for row in reversed(rows))
        mask = bytes(((size + 31) // 32) * 4 * size)            # all zero: transparency comes from the alpha channel
        header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(bgra) + len(mask), 0, 0, 0, 0)
        blob = header + bgra + mask
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(blob), offset)
        blobs += blob
        offset += len(blob)
    return struct.pack("<HHH", 0, 1, len(images)) + entries + blobs


def main():
    svg = (WEB / "favicon.svg").read_text(encoding="utf-8")
    view, rects = parse_svg(svg)
    (WEB / "favicon.ico").write_bytes(ico([(s, render(s, view, rects)) for s in (16, 32)]))
    (WEB / "apple-touch-icon.png").write_bytes(png(180, render(180, view, rects, square_background=True)))
    print("wrote web/favicon.ico (16 and 32 px) and web/apple-touch-icon.png (180 px)")


if __name__ == "__main__":
    main()

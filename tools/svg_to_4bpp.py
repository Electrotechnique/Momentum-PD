"""Converts a single colour SVG logo into a C header for ILI9341_t3n's writeRect4BPP(): 16 grey
levels on black, antialiased. Python 3 only, no packages.

Reads the filled <path> elements (absolute M, L, H, V, C, Q, Z, nonzero fill), ignores a
background <rect>, trims to the shapes and scales them to fit max_w x max_h pixels. Every
shape is drawn in the one colour (white): pick it on the display with the palette.

    python tools/svg_to_4bpp.py logo.svg src/PDLogo.h PD_LOGO 280 60 [preview.png]
"""
import re
import struct
import sys
import zlib

SS = 4  # Samples a pixel each way, for antialiasing


def tokens(d):
    return re.findall(r"[MLHVCQZmlhvcqz]|-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", d)


def flatten(d):
    """The path as closed polygons (lists of (x, y))."""
    polys, poly = [], []
    t = tokens(d)
    i, cmd = 0, None
    x = y = sx = sy = 0.0

    def num():
        nonlocal i
        v = float(t[i])
        i += 1
        return v

    while i < len(t):
        if re.match(r"[A-Za-z]", t[i]):
            cmd = t[i]
            i += 1
            if cmd.islower():
                sys.exit(f"Relative path command {cmd!r}: export the SVG with absolute coordinates")
        if cmd == "M":
            if poly:
                polys.append(poly)
            x, y = num(), num()
            sx, sy = x, y
            poly = [(x, y)]
            cmd = "L"  # Further pairs are lines
        elif cmd == "L":
            x, y = num(), num()
            poly.append((x, y))
        elif cmd == "H":
            x = num()
            poly.append((x, y))
        elif cmd == "V":
            y = num()
            poly.append((x, y))
        elif cmd == "C":
            x1, y1, x2, y2, x3, y3 = (num() for _ in range(6))
            for k in range(1, 17):
                s = k / 16
                a, b, c, e = (1 - s) ** 3, 3 * (1 - s) ** 2 * s, 3 * (1 - s) * s * s, s ** 3
                poly.append((a * x + b * x1 + c * x2 + e * x3, a * y + b * y1 + c * y2 + e * y3))
            x, y = x3, y3
        elif cmd == "Q":
            x1, y1, x2, y2 = (num() for _ in range(4))
            for k in range(1, 13):
                s = k / 12
                a, b, c = (1 - s) ** 2, 2 * (1 - s) * s, s * s
                poly.append((a * x + b * x1 + c * x2, a * y + b * y1 + c * y2))
            x, y = x2, y2
        elif cmd in "Zz":
            if poly:
                polys.append(poly)
            poly = []
            x, y = sx, sy
        else:
            sys.exit(f"Path command {cmd!r} isn't handled")
    if poly:
        polys.append(poly)
    return polys


def render(polys, w, h, scale, ox, oy):
    """Coverage 0-1 of each pixel, nonzero fill, SS x SS samples a pixel."""
    edges = []
    for p in polys:
        for (x0, y0), (x1, y1) in zip(p, p[1:] + p[:1]):
            if y0 != y1:
                edges.append(((x0 - ox) * scale * SS, (y0 - oy) * scale * SS, (x1 - ox) * scale * SS, (y1 - oy) * scale * SS))
    cover = [[0] * w for _ in range(h)]
    for sy in range(h * SS):
        yc = sy + 0.5
        xs = []
        for x0, y0, x1, y1 in edges:
            if (y0 <= yc < y1) or (y1 <= yc < y0):
                xs.append((x0 + (yc - y0) * (x1 - x0) / (y1 - y0), 1 if y1 > y0 else -1))
        xs.sort()
        wind = 0
        for k, (xe, dirn) in enumerate(xs):
            wind += dirn
            if wind != 0 and k + 1 < len(xs):
                a, b = xe, xs[k + 1][0]
                for sx in range(max(0, int(a + 0.5)), min(w * SS, int(b + 0.5))):
                    cover[sy // SS][sx // SS] += 1
    return [[c / (SS * SS) for c in row] for row in cover]


def write_png(path, grey):
    h, w = len(grey), len(grey[0])
    raw = b"".join(b"\x00" + bytes(int(v * 17) for v in row) for row in grey)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main(svg, header, name, max_w, max_h, preview=None):
    text = open(svg, encoding="utf-8").read()
    text = re.sub(r"<metadata.*?</metadata>", "", text, flags=re.S)  # Not drawn
    polys = []
    for d in re.findall(r'<path\b[^>]*\bd="([^"]*)"', text):
        polys += flatten(d)
    if not polys:
        sys.exit("No <path> shapes found")
    xs = [x for p in polys for x, _ in p]
    ys = [y for p in polys for _, y in p]
    x0, y0, x1, y1 = min(xs), min(ys), max(xs), max(ys)
    scale = min(int(max_w) / (x1 - x0), int(max_h) / (y1 - y0))
    w, h = int((x1 - x0) * scale + 0.999), int((y1 - y0) * scale + 0.999)
    cover = render(polys, w, h, scale, x0, y0)
    grey = [[min(15, round(c * 15)) for c in row] for row in cover]
    if preview:
        write_png(preview, grey)

    rows = []
    for row in grey:
        r = row + [0] * (w % 2)  # Rows are padded to whole bytes
        rows.append(bytes((r[i] << 4) | r[i + 1] for i in range(0, len(r), 2)))
    palette = []
    for i in range(16):
        v = i * 17
        palette.append(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3))  # RGB565, black to white
    src = svg.replace(chr(92), "/").split("/")[-1]
    with open(header, "w", newline="\r\n") as f:
        f.write(f"// {name}: generated from {src} by tools/svg_to_4bpp.py, don't edit\n")
        f.write(f"// {w} x {h}, 4 bits per pixel (16 grey levels), for tft.writeRect4BPP()\n")
        f.write("#pragma once\n\n")
        f.write(f"#define {name}_W {w}\n#define {name}_H {h}\n\n")
        f.write(f"const uint16_t {name}_PALETTE[16] PROGMEM = {{\n  ")
        f.write(", ".join(f"0x{c:04X}" for c in palette))
        f.write("};\n\n")
        f.write(f"const uint8_t {name}_PIXELS[{len(rows) * len(rows[0])}] PROGMEM = {{\n")
        for r in rows:
            f.write("  " + ", ".join(f"0x{b:02X}" for b in r) + ",\n")
        f.write("};\n")
    print(f"{header}: {w} x {h}, {len(rows) * len(rows[0])} bytes")


if __name__ == "__main__":
    if len(sys.argv) not in (6, 7):
        sys.exit(__doc__)
    main(*sys.argv[1:])

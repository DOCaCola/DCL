"""Deterministic designer application icon: a form window with a selected control.

Writes a multi-size ICO (16, 20, 24, 32, 40, 48, 64 and 256 px). The three
smallest sizes use hand-placed pixel geometry so every edge lands on a pixel;
the larger sizes scale one layout and are antialiased by supersampling.
"""
from pathlib import Path
import argparse
import struct
import zlib

ACCENT = (0, 122, 204)
FRAME = (104, 104, 104)
BODY = (246, 246, 246)
WHITE = (255, 255, 255)
CONTROL_BORDER = (150, 150, 150)
LABEL = (190, 190, 190)

SIZES = (16, 20, 24, 32, 40, 48, 64, 256)


def scaled(value, unit):
    return int(value * unit + 0.5)


def layout(size):
    """Integer pixel geometry of the icon at one size.

    Rectangles are (left, top, right, bottom) with exclusive right/bottom edges.
    """
    if size == 16:
        return {"window": (0, 1, 16, 15), "border": 1, "radius": 0, "title": 3,
                "marks": [(11, 3, 14, 4)], "close": None, "label": None,
                "control": (4, 7, 12, 12), "control_border": 1, "grip": 2, "middle_grips": False}
    if size == 20:
        return {"window": (0, 2, 20, 18), "border": 1, "radius": 0, "title": 4,
                "marks": [(14, 4, 18, 5)], "close": None, "label": None,
                "control": (5, 9, 15, 15), "control_border": 1, "grip": 2, "middle_grips": False}
    if size == 24:
        return {"window": (0, 2, 24, 22), "border": 1, "radius": 0, "title": 5,
                "marks": [(16, 5, 21, 6)], "close": None, "label": (4, 10, 10, 11),
                "control": (6, 13, 18, 19), "control_border": 1, "grip": 2, "middle_grips": True}
    unit = size / 32
    border = max(1, scaled(1 / 40, size))
    title = scaled(6, unit)
    top = scaled(2, unit)
    mark = max(1, scaled(1, unit))
    title_middle = top + border + title // 2
    close = None
    marks = [(scaled(21, unit), title_middle - mark // 2, scaled(24, unit), title_middle - mark // 2 + mark)]
    if size >= 48:
        reach = scaled(1.5, unit)
        center = scaled(27.5, unit)
        close = (center - reach, title_middle - reach, center + reach, title_middle + reach, mark)
    return {"window": (0, top, size, size - top), "border": border,
            "radius": scaled(2, unit) if size >= 48 else 0, "title": title,
            "marks": marks, "close": close,
            "label": (scaled(5, unit), scaled(11, unit), scaled(13, unit), scaled(12.5, unit)),
            "control": (scaled(8, unit), scaled(16, unit), scaled(24, unit), scaled(25, unit)),
            "control_border": border, "grip": max(3, scaled(2.5, unit)), "middle_grips": True}


def inside_rect(rect, x, y):
    left, top, right, bottom = rect
    return left <= x < right and top <= y < bottom


def inside_rounded(rect, radius, x, y):
    if not inside_rect(rect, x, y):
        return False
    if radius <= 0:
        return True
    left, top, right, bottom = rect
    cx = min(max(x, left + radius), right - radius)
    cy = min(max(y, top + radius), bottom - radius)
    return (x - cx) ** 2 + (y - cy) ** 2 <= radius * radius


def near_segment(ax, ay, bx, by, width, x, y):
    dx = bx - ax
    dy = by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
    return (x - ax - t * dx) ** 2 + (y - ay - t * dy) ** 2 <= (width / 2) ** 2


def grips(spec):
    left, top, right, bottom = spec["control"]
    size = spec["grip"]
    xs = [left, right - 1]
    ys = [top, bottom - 1]
    centers = [(x, y) for x in xs for y in ys]
    if spec["middle_grips"]:
        centers += [((left + right - 1) / 2, top), ((left + right - 1) / 2, bottom - 1)]
        centers += [(left, (top + bottom - 1) / 2), (right - 1, (top + bottom - 1) / 2)]
    boxes = []
    for cx, cy in centers:
        x0 = int(cx + 0.5 - size / 2 + 0.5)
        y0 = int(cy + 0.5 - size / 2 + 0.5)
        boxes.append((x0, y0, x0 + size, y0 + size))
    return boxes


def sample(spec, boxes, x, y):
    """The color at one subpixel sample, or None outside the icon."""
    left, top, right, bottom = spec["window"]
    border = spec["border"]
    radius = spec["radius"]
    if not inside_rounded(spec["window"], radius, x, y):
        return None
    inner = (left + border, top + border, right - border, bottom - border)
    if not inside_rounded(inner, max(0, radius - border), x, y):
        return FRAME
    color = ACCENT if y < top + border + spec["title"] else BODY
    for mark in spec["marks"]:
        if inside_rect(mark, x, y):
            color = WHITE
    if spec["close"]:
        x0, y0, x1, y1, width = spec["close"]
        if near_segment(x0, y0, x1, y1, width, x, y) or near_segment(x0, y1, x1, y0, width, x, y):
            color = WHITE
    if spec["label"] and inside_rect(spec["label"], x, y):
        color = LABEL
    control = spec["control"]
    if inside_rect(control, x, y):
        thickness = spec["control_border"]
        face = (control[0] + thickness, control[1] + thickness, control[2] - thickness, control[3] - thickness)
        color = WHITE if inside_rect(face, x, y) else CONTROL_BORDER
    for box in boxes:
        if inside_rect(box, x, y):
            color = ACCENT
    return color


def render(size):
    """Rows of (r, g, b, a) pixels, top row first."""
    spec = layout(size)
    boxes = grips(spec)
    samples = 4
    rows = []
    for py in range(size):
        row = []
        for px in range(size):
            colors = []
            for sy in range(samples):
                for sx in range(samples):
                    color = sample(spec, boxes, px + (sx + 0.5) / samples, py + (sy + 0.5) / samples)
                    if color is not None:
                        colors.append(color)
            if not colors:
                row.append((0, 0, 0, 0))
                continue
            alpha = (len(colors) * 255 + samples * samples // 2) // (samples * samples)
            r, g, b = ((sum(c[i] for c in colors) + len(colors) // 2) // len(colors) for i in range(3))
            row.append((r, g, b, alpha))
        rows.append(row)
    return rows


def dib(rows):
    size = len(rows)
    pixels = bytearray()
    masks = bytearray()
    mask_stride = ((size + 31) // 32) * 4
    for row in reversed(rows):
        mask = bytearray(mask_stride)
        for px, (r, g, b, a) in enumerate(row):
            pixels.extend((b, g, r, a))
            if a == 0:
                mask[px // 8] |= 1 << (7 - px % 8)
        masks.extend(mask)
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, len(pixels), 0, 0, 0, 0)
    return header + pixels + masks


def png(rows):
    height = len(rows)
    width = len(rows[0])
    scan = bytearray()
    for row in rows:
        scan.append(0)
        for pixel in row:
            scan.extend(pixel)

    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body) & 0xffffffff)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes(scan), 9)) + chunk(b"IEND", b""))


def icon(images):
    """An ICO file; the 256 px image is stored as PNG, the others as DIBs."""
    blobs = [png(rows) if size == 256 else dib(rows) for size, rows in images]
    offset = 6 + 16 * len(blobs)
    entries = []
    for (size, _), blob in zip(images, blobs):
        extent = 0 if size == 256 else size
        entries.append(struct.pack("<BBBBHHII", extent, extent, 0, 0, 1, 32, len(blob), offset))
        offset += len(blob)
    return struct.pack("<HHH", 0, 1, len(blobs)) + b"".join(entries) + b"".join(blobs)


def strip(images):
    """A review sheet: every size at 1:1 on a light background, left to right."""
    gap = 12
    height = 256 + 2 * gap
    width = sum(size for size, _ in images) + gap * (len(images) + 1)
    sheet = [[(250, 250, 250, 255)] * width for _ in range(height)]
    x = gap
    for size, rows in images:
        y = height - gap - size
        for row_index, row in enumerate(rows):
            for column, (r, g, b, a) in enumerate(row):
                base = sheet[y + row_index][x + column]
                mixed = tuple((value * a + back * (255 - a) + 127) // 255 for value, back in zip((r, g, b), base[:3]))
                sheet[y + row_index][x + column] = mixed + (255,)
        x += size + gap
    return png(sheet)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parents[1] / "designer/app/resources/designer.ico")
    parser.add_argument("--strip", type=Path, help="Also write a PNG strip of all sizes for review")
    args = parser.parse_args()
    images = [(size, render(size)) for size in SIZES]
    args.output.write_bytes(icon(images))
    if args.strip:
        args.strip.write_bytes(strip(images))


if __name__ == "__main__":
    main()

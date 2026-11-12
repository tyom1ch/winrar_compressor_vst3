"""Builds Assets/*.png from Assets/source/ (the reference mockup and the WinRAR icon).

Usage:  python -I tools/extract_assets.py
Design coordinates == mockup pixel coordinates (1608 x 978).
Icons are cut from the mockup and their flat background is removed by a
flood fill from the crop border (only background connected to the edge is
cleared, so light details inside the icon survive), with soft edges.
"""
import os
import sys
from collections import deque
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Assets", "source")
OUT = os.path.join(ROOT, "Assets")

# name: (x0, y0, x1, y1, mode) — mode "key" removes the background, "rect" keeps the crop.
CROPS = {
    "tb_open":     (58, 118, 152, 206, "key"),
    "tb_compress": (218, 118, 312, 206, "key"),
    "tb_test":     (366, 118, 460, 206, "key"),
    "tb_view":     (516, 118, 614, 206, "key"),
    "tb_delete":   (672, 118, 768, 206, "key"),
    "tb_find":     (842, 118, 938, 206, "key"),
    "tb_wizard":   (992, 118, 1090, 206, "key"),
    "tb_info":     (1136, 118, 1232, 206, "key"),
    "tb_bypass":   (1300, 118, 1452, 206, "key"),
    "logo":        (38, 278, 422, 374, "key"),
    "banner":      (25, 381, 415, 493, "rect"),
    "about_banner": (1196, 302, 1577, 407, "rect"),
    "about_icon":  (1194, 420, 1272, 496, "key"),
}


def dist2(a, b):
    return sum((int(a[i]) - int(b[i])) ** 2 for i in range(3))


def key_out(img, tol=26, soft=22):
    """Flood fill background from the border; returns RGBA with soft alpha."""
    w, h = img.size
    px = img.load()
    border = [px[x, 0] for x in range(w)] + [px[x, h - 1] for x in range(w)] + \
             [px[0, y] for y in range(h)] + [px[w - 1, y] for y in range(h)]
    # Background = median border colour.
    bg = tuple(sorted(c[i] for c in border)[len(border) // 2] for i in range(3))
    t2 = tol * tol
    alpha = [[255] * w for _ in range(h)]
    seen = [[False] * w for _ in range(h)]
    q = deque()
    for x in range(w):
        q.append((x, 0)); q.append((x, h - 1))
    for y in range(h):
        q.append((0, y)); q.append((w - 1, y))
    while q:
        x, y = q.popleft()
        if x < 0 or y < 0 or x >= w or y >= h or seen[y][x]:
            continue
        seen[y][x] = True
        d = dist2(px[x, y], bg)
        if d <= t2:
            alpha[y][x] = 0
            q.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    # Soften: pixels next to cleared background get alpha by colour distance.
    out = Image.new("RGBA", (w, h))
    op = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y][:3]
            a = alpha[y][x]
            if a == 255:
                near = any(0 <= x + dx < w and 0 <= y + dy < h and alpha[y + dy][x + dx] == 0
                           for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                if near:
                    d = dist2((r, g, b), bg) ** 0.5
                    a = int(max(0.0, min(1.0, (d - tol * 0.5) / (tol * 0.5 + soft))) * 255)
            op[x, y] = (r, g, b, a)
    return trim(out)


def trim(img):
    box = img.getchannel("A").getbbox()
    return img.crop(box) if box else img


def main():
    mock = Image.open(os.path.join(SRC, "mockup.png")).convert("RGB")
    for name, (x0, y0, x1, y1, mode) in CROPS.items():
        c = mock.crop((x0, y0, x1, y1))
        res = key_out(c) if mode == "key" else c.convert("RGBA")
        res.save(os.path.join(OUT, name + ".png"))
        print(name, res.size)
    # Small archive icons (title bar, preset list, combo) are downscaled from the
    # mockup's own belted-books icon so every icon matches the reference.
    books = Image.open(os.path.join(OUT, "about_icon.png")).convert("RGBA")
    for s in (32, 48):
        books.resize((s, s), Image.LANCZOS).save(os.path.join(OUT, "icon%d.png" % s))
    print("icons ok")


if __name__ == "__main__":
    sys.exit(main())

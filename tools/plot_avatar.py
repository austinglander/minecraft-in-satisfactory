"""Draws an avatar dump from fake_satisfactory.py (dump_avatar) as three views: side, front, top.

    python tools/plot_avatar.py %TEMP%/avatar_rolling.json out.png

Triangles are filled flat, far ones first; the skin (textures > 0) in blue, the atlas (the board) in brown.
"""
import json
import sys
from PIL import Image, ImageDraw

tris = json.load(open(sys.argv[1]))
W = 300
views = [("side (x right, y up)", 0, 1, 2), ("front (z right, y up)", 2, 1, 0), ("top (x right, z down)", 0, 2, 1)]
img = Image.new("RGB", (W * 3, W + 20), (255, 255, 255))
draw = ImageDraw.Draw(img)
if tris:
    xs = [t[0] for t in tris]; ys = [t[1] for t in tris]; zs = [t[2] for t in tris]
    cx, cy, cz = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2
    span = max(max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs), 0.5) * 1.15
    centre = (cx, cy, cz)
    for k, (label, a, b, depth) in enumerate(views):
        draw.text((k * W + 4, W + 4), label, fill=(0, 0, 0))
        faces = [tris[i:i + 3] for i in range(0, len(tris) - 2, 3)]
        faces.sort(key=lambda f: sum(p[depth] for p in f) * (1 if depth != 1 else -1))
        for f in faces:
            pts = []
            for p in f:
                u = (p[a] - centre[a]) / span * W + W / 2
                v = (p[b] - centre[b]) / span * W
                v = W / 2 - v if b == 1 else W / 2 + v
                pts.append((k * W + u, v))
            # Flat shading: light from the viewer and above.
            (ax_, ay_, az_), (bx_, by_, bz_), (cx_, cy_, cz_) = [p[:3] for p in f]
            n = ((by_ - ay_) * (cz_ - az_) - (bz_ - az_) * (cy_ - ay_), (bz_ - az_) * (cx_ - ax_) - (bx_ - ax_) * (cz_ - az_),
                 (bx_ - ax_) * (cy_ - ay_) - (by_ - ay_) * (cx_ - ax_))
            ln = (n[0] ** 2 + n[1] ** 2 + n[2] ** 2) ** 0.5 or 1
            light = [0.0, 0.6, 0.0]
            light[depth] += 0.8 if depth != 1 else 0.0
            shade = 0.35 + 0.65 * abs(sum(n[i] * light[i] for i in range(3)) / ln)
            base = (90, 130, 230) if f[0][3] else (170, 115, 60)
            colour = tuple(min(255, int(c * shade)) for c in base)
            draw.polygon(pts, fill=colour)
        # the feet / ground line
        gy = W / 2 - (0 - cy) / span * W
        if b == 1:
            draw.line([(k * W, gy), (k * W + W, gy)], fill=(200, 0, 0))
img.save(sys.argv[2])
print("wrote", sys.argv[2], len(tris) // 3, "triangles")

#!/usr/bin/env python3
"""Génère src/core/relief_data.inc depuis la police SVG Relief SingleLine (SIL OFL 1.1).

Chaque glyphe devient une liste de traits, chaque trait une polyligne échantillonnée
tous les ~14 unités de fonte (comme la maquette). Coordonnées en unités de fonte,
y vers le haut, ligne de base à 0, hauteur de capitale 680.

Usage : python3 tools/gen_relief.py third_party/relief/ReliefSingleLineSVG-Regular.svg src/core/relief_data.inc
"""
import math
import re
import sys
import xml.etree.ElementTree as ET

STEP = 14.0
WANTED = set(range(32, 127)) | set(range(160, 256)) | {338, 339, 8216, 8217, 8220, 8221, 8211, 8212, 8230, 8364}

TOKEN = re.compile(r"[MmLlHhVvCcSsQqTtZz]|-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")


def flatten(d):
    """Découpe un attribut d en sous-chemins, chacun en polyligne dense."""
    toks = TOKEN.findall(d)
    i = 0
    paths, cur = [], []
    x = y = sx = sy = 0.0
    last_c = None  # dernier point de contrôle (pour S/T)
    cmd = None

    def num():
        nonlocal i
        v = float(toks[i])
        i += 1
        return v

    def cubic(p0, p1, p2, p3, n=24):
        for k in range(1, n + 1):
            t = k / n
            u = 1 - t
            cur.append((u**3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t**3 * p3[0],
                        u**3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t**3 * p3[1]))

    def quad(p0, p1, p2, n=16):
        for k in range(1, n + 1):
            t = k / n
            u = 1 - t
            cur.append((u * u * p0[0] + 2 * u * t * p1[0] + t * t * p2[0], u * u * p0[1] + 2 * u * t * p1[1] + t * t * p2[1]))

    while i < len(toks):
        if re.match(r"[A-Za-z]", toks[i]):
            cmd = toks[i]
            i += 1
        rel = cmd.islower()
        c = cmd.upper()
        if c == "M":
            if len(cur) > 1:
                paths.append(cur)
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            sx, sy = x, y
            cur = [(x, y)]
            cmd = "l" if rel else "L"
            last_c = None
        elif c == "L":
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
            last_c = None
        elif c == "H":
            nx = num()
            x = x + nx if rel else nx
            cur.append((x, y))
            last_c = None
        elif c == "V":
            ny = num()
            y = y + ny if rel else ny
            cur.append((x, y))
            last_c = None
        elif c == "C":
            v = [num() for _ in range(6)]
            if rel:
                v = [v[0] + x, v[1] + y, v[2] + x, v[3] + y, v[4] + x, v[5] + y]
            cubic((x, y), (v[0], v[1]), (v[2], v[3]), (v[4], v[5]))
            last_c = (v[2], v[3])
            x, y = v[4], v[5]
        elif c == "S":
            v = [num() for _ in range(4)]
            if rel:
                v = [v[0] + x, v[1] + y, v[2] + x, v[3] + y]
            c1 = (2 * x - last_c[0], 2 * y - last_c[1]) if last_c else (x, y)
            cubic((x, y), c1, (v[0], v[1]), (v[2], v[3]))
            last_c = (v[0], v[1])
            x, y = v[2], v[3]
        elif c == "Q":
            v = [num() for _ in range(4)]
            if rel:
                v = [v[0] + x, v[1] + y, v[2] + x, v[3] + y]
            quad((x, y), (v[0], v[1]), (v[2], v[3]))
            last_c = (v[0], v[1])
            x, y = v[2], v[3]
        elif c == "T":
            v = [num() for _ in range(2)]
            if rel:
                v = [v[0] + x, v[1] + y]
            c1 = (2 * x - last_c[0], 2 * y - last_c[1]) if last_c else (x, y)
            quad((x, y), c1, (v[0], v[1]))
            last_c = c1
            x, y = v[0], v[1]
        elif c == "Z":
            cur.append((sx, sy))
            x, y = sx, sy
            last_c = None
        else:
            raise ValueError("commande SVG non gérée : " + cmd)
    if len(cur) > 1:
        paths.append(cur)
    return paths


def resample(pts):
    """Rééchantillonne une polyligne à pas constant (~STEP), extrémités conservées."""
    cum = [0.0]
    for a, b in zip(pts, pts[1:]):
        cum.append(cum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    total = cum[-1]
    if total <= 0:
        return []
    n = max(1, math.ceil(total / STEP))
    out, j = [], 0
    for k in range(n + 1):
        s = total * k / n
        while j < len(cum) - 2 and cum[j + 1] < s:
            j += 1
        seg = cum[j + 1] - cum[j]
        t = 0 if seg <= 0 else (s - cum[j]) / seg
        a, b = pts[j], pts[j + 1]
        out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    return out


def main(svg_path, out_path):
    ns = {"s": "http://www.w3.org/2000/svg"}
    root = ET.parse(svg_path).getroot()
    font = root.find(".//s:font", ns)
    default_adv = float(font.get("horiz-adv-x", "280"))
    glyphs = {}
    for g in font.findall("s:glyph", ns):
        u = g.get("unicode")
        if not u or len(u) != 1 or ord(u) not in WANTED:
            continue
        adv = float(g.get("horiz-adv-x", default_adv))
        strokes = [s for s in (resample(p) for p in flatten(g.get("d", ""))) if len(s) >= 2]
        glyphs[ord(u)] = (adv, strokes)

    pts, strokes, recs = [], [], []
    for cp in sorted(glyphs):
        adv, st = glyphs[cp]
        first_stroke = len(strokes)
        for s in st:
            strokes.append((len(pts), len(s)))
            pts.extend(s)
        recs.append((cp, adv, first_stroke, len(st)))

    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Généré par tools/gen_relief.py depuis Relief SingleLine (isdaT), SIL Open Font License 1.1.\n")
        f.write("// Ne pas modifier à la main.\n")
        f.write("// Unités de fonte : y vers le haut, ligne de base 0, capitale 680, x-height 545, descendante -200.\n\n")
        f.write(f"static const float kReliefPoints[{len(pts) * 2}] = {{\n")
        for k in range(0, len(pts), 8):
            f.write("  " + ",".join(f"{x:.1f}f,{y:.1f}f" for x, y in pts[k:k + 8]) + ",\n")
        f.write("};\n\n")
        f.write(f"static const ReliefStroke kReliefStrokes[{len(strokes)}] = {{\n")
        for k in range(0, len(strokes), 8):
            f.write("  " + ",".join(f"{{{o},{n}}}" for o, n in strokes[k:k + 8]) + ",\n")
        f.write("};\n\n")
        f.write(f"static const ReliefGlyph kReliefGlyphs[{len(recs)}] = {{\n")
        for cp, adv, fs, ns_ in recs:
            f.write(f"  {{{cp},{adv:.1f}f,{fs},{ns_}}},\n")
        f.write("};\n")
    print(f"{len(recs)} glyphes, {len(strokes)} traits, {len(pts)} points -> {out_path}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

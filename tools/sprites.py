#!/usr/bin/env python3
"""sprites.py — turns green-screen drawings (sheets or single images) into the plugin's mascot frames.

    python tools/sprites.py <out-dir> --prefix hype [--height 400] [--icon N] [--contact planche.jpg] \
        <image>[@<cols>x<rows>][:<i,j,...>] [<image>...]
    python tools/sprites.py assemble <sheet.png> [--cols 4] [--cell 768] <image>[!] [<image>[!] ...]

"assemble" lays single green-screen images (one pose each) out as one sheet, row by row; a trailing "!" mirrors
that image (the model sometimes draws the character facing the other way). The sheet is then the one source the
frames are cut from, with this script or tools/asset_prep.

For every cell (row by row, in the order given):
  1. chroma key of the green background: alpha from the green's dominance over red and blue (the character
     has no green), so the pockets between an arm and the body go too;
  2. despill: the half-transparent outline pixels lose the green tint (g brought down to max(r, b));
  3. specks removed: only the connected pieces big enough next to the largest are kept (a stray blot in a
     corner, the neighbour's elbow crossing the cell border);
  4. recentring on the feet: anchor = bottom of the character, horizontally the middle of its lowest band
     (so the feet stay planted when the plugin switches frames);
  5. one scale per sheet (the character keeps its size from pose to pose: a crouch is shorter), every sheet
     brought to the FIRST sheet's size (median height of its cells), then one canvas around all the anchors,
     resized to --height pixels high: every PNG has the same size and transparent background.

Output: <out-dir>/<prefix>_0.png, _1.png ... ; --icon N also writes <out-dir>/app_icon.png (512 x 512, frame N
fitted with a margin, transparent); --contact writes a numbered review sheet (frames on a dark grey).

Python with PIL + numpy + scipy (the venv monster-assets/vendor/trellis-mac/.venv has them). Same job as the
C++ tool tools/asset_prep (--key-flat --flood-key --despill --scale-to-first), without a build.
"""
import argparse
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

KEY_LO, KEY_HI = 30.0, 90.0  # green dominance (g - max(r, b)): below LO opaque, above HI transparent
# --key magenta (Spotlight's Lumi, drawn on #ff00ff): magenta dominance min(r, b) - g, with higher limits
# because the character has purple shoes (dominance ~60 there, kept opaque)
KEY_MODE = "green"
MAGENTA_LO, MAGENTA_HI = 110.0, 180.0
INSET = 4                     # pixels trimmed off each cell's border (the grid's seams)
SPECK_FRACTION = 0.015        # a piece smaller than this fraction of the largest one goes


def parse_source(spec):
    m = re.fullmatch(r"(.+?)(?:@(\d+)x(\d+))?(?::([\d,]+))?", spec)
    if not m:
        sys.exit(f"source illisible : {spec}")
    path, cols, rows, cells = m.groups()
    cols, rows = int(cols or 1), int(rows or 1)
    cells = [int(c) for c in cells.split(",")] if cells else list(range(cols * rows))
    return Path(path), cols, rows, cells


def key_green(rgb, specks=True):
    """RGB uint8 array -> RGBA float array (0..1), keyed and despilled."""
    f = rgb.astype(np.float32)
    r, g, b = f[..., 0], f[..., 1], f[..., 2]
    if KEY_MODE == "magenta":
        dom = np.minimum(r, b) - g
        alpha = 1.0 - np.clip((dom - MAGENTA_LO) / (MAGENTA_HI - MAGENTA_LO), 0.0, 1.0)
        # despill only on the outline (half-transparent, or next to the background): the shoes stay purple
        edge = (alpha < 0.999) | ndimage.binary_dilation(alpha < 0.5, iterations=2)
        excess = np.where(edge, np.clip(dom, 0.0, None), 0.0)
        out = np.dstack([r - excess, g, b - excess, alpha * 255.0]) / 255.0
    else:
        dom = g - np.maximum(r, b)
        alpha = 1.0 - np.clip((dom - KEY_LO) / (KEY_HI - KEY_LO), 0.0, 1.0)
        # despill wherever green still dominates (edges, the faint halo)
        g2 = np.where(dom > 0, np.maximum(r, b), g)
        out = np.dstack([r, g2, b, alpha * 255.0]) / 255.0
    # pieces: keep what is big enough next to the largest
    solid = alpha > 0.5
    lab, n = ndimage.label(solid)
    if specks and n > 1:
        sizes = ndimage.sum(solid, lab, range(1, n + 1))
        keep = np.zeros(n + 1, bool)
        keep[1:] = sizes >= SPECK_FRACTION * sizes.max()
        grown = ndimage.binary_dilation(keep[lab], iterations=2)  # the soft rim around kept pieces stays
        out[..., 3] *= grown
    return out


def bbox(alpha):
    ys, xs = np.nonzero(alpha > 0.1)
    if len(ys) == 0:
        return None
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


def feet_anchor(alpha, box):
    """Bottom of the character; horizontally the middle of its lowest 12 % (the feet, or the seat)."""
    x0, y0, x1, y1 = box
    band = alpha[max(y0, y1 - max(4, (y1 - y0) * 12 // 100)):y1, x0:x1] > 0.5
    xs = np.nonzero(band.any(axis=0))[0]
    ax = x0 + (xs.min() + xs.max() + 1) / 2.0 if len(xs) else (x0 + x1) / 2.0
    return ax, float(y1)


RIM_WIDTH = 0  # set by --strip-white-rim: the width (source pixels) of a white sticker border to remove


def strip_white_rim(rgba, width):
    """Removes a white "sticker" border around the character (the suite's mascots have their black outline
    straight on the background): the light, unsaturated pixels within `width` of the transparent area that are
    reachable from it without crossing a dark pixel go. The whites inside the black outline (gloves, eyes,
    soles) are walled off by it and stay. The grey pixels where the band met the outline are un-mixed: black,
    their alpha from their darkness (a soft edge)."""
    if width <= 0:
        return rgba
    a = rgba[..., 3]
    rgb = rgba[..., :3]
    luma = rgb @ np.array([0.299, 0.587, 0.114], np.float32)
    sat = rgb.max(axis=2) - rgb.min(axis=2)
    outside = a < 0.5
    dist = ndimage.distance_transform_edt(~outside)
    light = (luma > 0.5) & (sat < 0.3) & ~outside
    cand = light & (dist <= width)
    lab, n = ndimage.label(cand)
    if n == 0:
        return rgba
    touching = np.unique(lab[ndimage.binary_dilation(outside, iterations=1) & cand])
    rim = np.isin(lab, touching[touching > 0])
    # the band goes on into the narrow gaps (between the legs, an arm and the body): the light pixels
    # connected to it, however deep (still walled off from the gloves by their outline)
    lab2, n2 = ndimage.label(light)
    if n2:
        ids = np.unique(lab2[rim])
        rim = np.isin(lab2, ids[ids > 0])
    out = rgba.copy()
    out[..., 3] = np.where(rim, 0.0, a)
    # the grey ring between the band and the outline: black, alpha = darkness
    ring = ndimage.binary_dilation(rim, iterations=2) & ~rim & (out[..., 3] > 0) & (sat < 0.3)
    k = np.clip((0.85 - luma) / 0.75, 0.0, 1.0)
    out[..., 3] = np.where(ring, out[..., 3] * k, out[..., 3])
    ink = np.array([0.07, 0.04, 0.10], np.float32)
    for c in range(3):
        out[..., c] = np.where(ring, ink[c], out[..., c])
    return out


def load_cells(path, cols, rows, cells):
    """Cuts by silhouette, not by the grid: the whole sheet is keyed at once, every connected piece goes to the
    cell holding its centre, so a character that overlaps the grid lines (a raised arm, a jump) stays whole and
    a neighbour's elbow does not come with it. A cell left empty falls back on the plain grid cut."""
    img = np.asarray(Image.open(path).convert("RGB"))
    h, w = img.shape[:2]
    full = strip_white_rim(key_green(img, specks=False), RIM_WIDTH)
    solid = full[..., 3] > 0.5
    lab, n = ndimage.label(solid)
    sizes = ndimage.sum(solid, lab, range(1, n + 1)) if n else np.zeros(0)
    owner = np.full(n + 1, -1)
    big = sizes.max() if n else 0
    for i, (cy, cx) in enumerate(ndimage.center_of_mass(solid, lab, range(1, n + 1)) if n else [], start=1):
        if sizes[i - 1] >= SPECK_FRACTION * big * 0.25:
            owner[i] = min(rows - 1, int(cy * rows / h)) * cols + min(cols - 1, int(cx * cols / w))
    out = []
    for c in cells:
        mask = ndimage.binary_dilation(owner[lab] == c, iterations=2)  # the soft rim around the pieces
        if mask.any():
            rgba = full.copy()
            rgba[..., 3] *= mask
            # pieces far smaller than the cell's largest go (specks)
            cell_lab, m = ndimage.label(rgba[..., 3] > 0.5)
            if m > 1:
                cs = ndimage.sum(np.ones_like(cell_lab), cell_lab, range(1, m + 1))
                keep = np.zeros(m + 1, bool)
                keep[1:] = cs >= SPECK_FRACTION * cs.max()
                rgba[..., 3] *= ndimage.binary_dilation(keep[cell_lab], iterations=2)
        else:
            cx, cy = c % cols, c // cols
            xa, xb = round(cx * w / cols) + INSET, round((cx + 1) * w / cols) - INSET
            ya, yb = round(cy * h / rows) + INSET, round((cy + 1) * h / rows) - INSET
            rgba = strip_white_rim(key_green(img[ya:yb, xa:xb]), RIM_WIDTH)
        box = bbox(rgba[..., 3])
        if box is None:
            sys.exit(f"{path} case {c} : vide après détourage")
        out.append((rgba, box))
    return out


def hue_area(rgba, h0, h1):
    """Number of opaque, saturated pixels whose hue lies in [h0, h1] degrees."""
    c = rgba[..., :3]
    mx, mn = c.max(axis=2), c.min(axis=2)
    d = np.where(mx - mn == 0, 1e-6, mx - mn)
    r, g, b = c[..., 0], c[..., 1], c[..., 2]
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60.0
    sat = (mx - mn) / np.maximum(mx, 1e-6)
    m = (rgba[..., 3] > 0.5) & (sat > 0.45) & (mx > 0.5) & (h >= h0) & (h <= h1)
    return float(m.sum())


def to_image(rgba):
    return Image.fromarray(np.clip(rgba * 255.0 + 0.5, 0, 255).astype(np.uint8), "RGBA")


def assemble(argv):
    ap = argparse.ArgumentParser(prog="sprites.py assemble")
    ap.add_argument("sheet")
    ap.add_argument("images", nargs="+")
    ap.add_argument("--cols", type=int, default=4)
    ap.add_argument("--cell", type=int, default=768)
    a = ap.parse_args(argv)
    rows = (len(a.images) + a.cols - 1) // a.cols
    sheet = Image.new("RGB", (a.cols * a.cell, rows * a.cell), (0, 255, 0))
    for i, spec in enumerate(a.images):
        flip = spec.endswith("!")
        im = Image.open(spec.rstrip("!")).convert("RGB").resize((a.cell, a.cell), Image.LANCZOS)
        if flip:
            im = im.transpose(Image.FLIP_LEFT_RIGHT)
        sheet.paste(im, ((i % a.cols) * a.cell, (i // a.cols) * a.cell))
    sheet.save(a.sheet)
    print(f"planche {a.sheet} {sheet.width}x{sheet.height}")


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "assemble":
        return assemble(sys.argv[2:])
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out_dir")
    ap.add_argument("sources", nargs="+")
    ap.add_argument("--prefix", default="mascot")
    ap.add_argument("--key", choices=["green", "magenta"], default="green", help="background colour of the drawings")
    ap.add_argument("--height", type=int, default=400)
    ap.add_argument("--icon", type=int, default=None, help="frame index used for app_icon.png (512 x 512)")
    ap.add_argument("--contact", default=None, help="numbered review sheet (.jpg/.png)")
    ap.add_argument("--scale-by-hue", default=None, metavar="H0,H1",
                    help="one scale PER FRAME from the area of the pixels of that hue (degrees, saturated): a rigid "
                         "body part (Hype's yellow megaphone: 40,65) keeps one size whatever the pose")
    ap.add_argument("--strip-white-rim", type=float, default=0.0, metavar="PX",
                    help="remove a white sticker border up to PX source pixels wide around the character")
    a = ap.parse_args()
    global RIM_WIDTH, KEY_MODE
    RIM_WIDTH = a.strip_white_rim
    KEY_MODE = a.key

    frames = []  # (rgba, box, scale)
    ref = None
    for spec in a.sources:
        path, cols, rows, cells = parse_source(spec)
        loaded = load_cells(path, cols, rows, cells)
        med = float(np.median([b[3] - b[1] for _, b in loaded]))
        ref = ref or med
        frames += [(rgba, box, ref / med) for rgba, box in loaded]
    if a.scale_by_hue:
        h0, h1 = (float(v) for v in a.scale_by_hue.split(","))
        areas = [hue_area(rgba, h0, h1) for rgba, _, _ in frames]
        ref_area = float(np.median(areas))
        # each frame brought to the median frame's body size
        frames = [(rgba, box, float(np.sqrt(ref_area / max(area, 1.0)))) for (rgba, box, _), area in zip(frames, areas)]
        for i, area in enumerate(areas):
            print(f"case {i} : surface {area:.0f} px, échelle {frames[i][2]:.3f}")

    # canvas around the anchors (in the reference scale)
    left = right = up = 0.0
    for rgba, box, s in frames:
        ax, ay = feet_anchor(rgba[..., 3], box)
        left, right = max(left, (ax - box[0]) * s), max(right, (box[2] - ax) * s)
        up = max(up, (ay - box[1]) * s)
    half = max(left, right) * 1.02 + 4
    pad_top, pad_bottom = 6.0, 6.0
    canvas_h = up + pad_top + pad_bottom
    k = a.height / canvas_h
    W, H = int(round(2 * half * k)), a.height

    out = Path(a.out_dir)
    out.mkdir(parents=True, exist_ok=True)
    written = []
    for i, (rgba, box, s) in enumerate(frames):
        ax, ay = feet_anchor(rgba[..., 3], box)
        x0, y0, x1, y1 = box
        piece = to_image(rgba[y0:y1, x0:x1])
        sc = s * k
        pw, ph = max(1, round(piece.width * sc)), max(1, round(piece.height * sc))
        piece = piece.resize((pw, ph), Image.LANCZOS)
        frame = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        px = round(W / 2 - (ax - x0) * sc)
        py = round(H - pad_bottom * k - ph)
        frame.alpha_composite(piece, (px, py))
        f = out / f"{a.prefix}_{i}.png"
        frame.save(f, optimize=True)
        written.append(frame)
        print(f"écrit {f.name} {W}x{H}")

    if a.icon is not None:
        fr = written[a.icon]
        piece = fr.crop(fr.getchannel("A").getbbox())
        s = min(440 / piece.height, 440 / piece.width)
        piece = piece.resize((round(piece.width * s), round(piece.height * s)), Image.LANCZOS)
        icon = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
        icon.alpha_composite(piece, ((512 - piece.width) // 2, (512 - piece.height) // 2))
        icon.save(out / "app_icon.png", optimize=True)
        print("écrit app_icon.png 512x512")

    if a.contact:
        per_row, cw, ch = 4, W // 2, H // 2
        n_rows = (len(written) + per_row - 1) // per_row
        sheet = Image.new("RGB", (per_row * cw, n_rows * (ch + 20)), (54, 54, 60))
        d = ImageDraw.Draw(sheet)
        for i, fr in enumerate(written):
            x, y = (i % per_row) * cw, (i // per_row) * (ch + 20)
            sheet.paste(fr.resize((cw, ch), Image.LANCZOS), (x, y + 20), fr.resize((cw, ch), Image.LANCZOS))
            d.text((x + cw // 2 - 6, y + 4), str(i), fill=(255, 255, 255))
        sheet.save(a.contact, quality=90)
        print(f"planche {a.contact}")


if __name__ == "__main__":
    main()

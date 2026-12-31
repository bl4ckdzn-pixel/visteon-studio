#!/usr/bin/env python3
"""Generate a UI23 (Passat B8) skin as per-texture PNGs for the real hmi.

Offline/emulator only. Never writes to the head unit. Reads a list-textures TSV
(name<TAB>format<TAB>w<TAB>h) and, for each texture it can style, renders UI23
art into detail/, compact/ and simple/ tiers (native-resource-redesign picks the
first that RLE-fits the slot's byte budget). Only structural surfaces are skinned
by default — backgrounds, cards, glows, dividers/bars — which carry the B8 look;
icons and text are left stock so a safe render is preserved (mass icon
replacement blanked the hmi in earlier tests). Run:

  ui23_skin_gen.py <tex.tsv> <out-dir> [--icons]

--icons additionally tints icon/glyph slots toward the B8 palette (riskier;
validate in QEMU and bisect).
"""
import os, sys
from PIL import Image, ImageDraw

# UI23 / Passat B8 palette
GRAPHITE_TOP = (26, 31, 37)      # #1a1f25
GRAPHITE_BOT = (8, 10, 13)       # #080a0d
CARD_TOP = (32, 38, 45)
CARD_BOT = (18, 22, 27)
GLOW_BLUE = (43, 108, 255)       # #2b6cff underglow
ACCENT_RED = (216, 30, 44)       # #d81e2c B8 red
NEAR_BLACK = (6, 7, 9)


def classify(name, w, h):
    n = name.lower()
    area = w * h
    # never touch safety / vehicle-critical / text / digits
    forbidden = ("safe", "error", "warning", "alert", "climate", "car_", "driving",
                 "park", "diag", "eol", "battery", "signal", "singnal", "disconnect",
                 "disabled", "disable", "_d_", "misscall", "analog", "gauge", "tacho",
                 "speed", "compass", "turn", "lane", "num", "digit", "clock_", "text",
                 "label", "char", "font")
    if any(k in n for k in forbidden):
        return None
    # Glow/spot/shadow slots are composited OVER elements and often cover a whole
    # tile or bar; replacing them floods the UI with color. Leave them stock.
    if any(k in n for k in ("_glow", "_spot", "_shadow")):
        return None
    # A divider/bar is only a thin strip. A big element whose name happens to
    # contain "_bar"/"_line" (status bar, preset bar) is NOT a divider — filling
    # it with the accent color floods it. Require a genuinely thin dimension.
    if (any(k in n for k in ("_divider", "_line", "separator", "progressbar"))
            or n.endswith("_ln") or n.endswith("_sp") or "_bar" in n) \
            and min(w, h) <= 10:
        return "line"
    if ("btn" in n or "tile" in n or "preset" in n or "popup" in n) and \
            ("_bg" in n or n.endswith("_bg") or "background" in n):
        return "card"
    if "_bg" in n or n.endswith("_bg") or "background" in n or "_window" in n:
        return "bg"
    if area >= 20000:   # large unnamed surface -> treat as background
        return "bg"
    return None  # icons, small decorations, text -> leave stock


def icon_slot(name, w, h):
    n = name.lower()
    forbidden = ("safe", "error", "warning", "alert", "climate", "car_", "driving",
                 "park", "diag", "eol", "battery", "signal", "disconnect", "disable",
                 "analog", "gauge", "tacho", "speed", "compass", "turn", "lane",
                 "num", "digit", "clock_", "text", "label", "font")
    if any(k in n for k in forbidden):
        return False
    return ("_icon" in n or "img_btn" in n or "image_btn" in n or "_arrow" in n or
            "_symbol" in n)


def vgrad(w, h, top, bot):
    img = Image.new("RGBA", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        r = int(top[0] + (bot[0] - top[0]) * t)
        g = int(top[1] + (bot[1] - top[1]) * t)
        b = int(top[2] + (bot[2] - top[2]) * t)
        for x in range(w):
            px[x, y] = (r, g, b, 255)
    return img


def add_underglow(img, color=GLOW_BLUE, frac=0.18, peak=55, maxpx=12):
    # Thin, faint blue line hugging the bottom edge. Height is capped in pixels
    # so short slots (status bars, small tiles) get only a hairline, never a
    # full blue fill.
    w, h = img.size
    px = img.load()
    gh = max(1, min(int(h * frac), maxpx))
    for i in range(gh):
        y = h - 1 - i
        a = (1 - i / gh) ** 2
        for x in range(w):
            cx = abs((x / w) - 0.5) * 2
            aa = a * (1 - cx * 0.6)
            if aa <= 0:
                continue
            r, g, b, _ = px[x, y]
            px[x, y] = (
                min(255, int(r + (color[0] - r) * aa * peak / 255)),
                min(255, int(g + (color[1] - g) * aa * peak / 255)),
                min(255, int(b + (color[2] - b) * aa * peak / 255)),
                255,
            )
    return img


def render(role, w, h, tier):
    if role == "bg":
        img = vgrad(w, h, GRAPHITE_TOP, GRAPHITE_BOT) if tier != "simple" \
            else Image.new("RGBA", (w, h), NEAR_BLACK + (255,))
        if tier == "detail" and h >= 60:
            add_underglow(img, frac=0.14, peak=45)
        return img
    if role == "card":
        if tier == "simple":
            return Image.new("RGBA", (w, h), CARD_BOT + (255,))
        img = vgrad(w, h, CARD_TOP, CARD_BOT)
        if tier == "detail" and h >= 40:
            add_underglow(img, frac=0.16, peak=60)
        return img
    if role == "glow":
        # Real glow/spot slots: keep faint so they read as a soft accent, never a
        # solid blue block. Low alpha, soft radial.
        img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)
        if tier == "simple":
            d.rectangle([0, 0, w, h], fill=GLOW_BLUE + (40,))
            return img
        cx, cy = w / 2, h / 2
        px = img.load()
        mr = max(1, (min(w, h) / 2))
        peak = 90 if tier == "detail" else 60
        for y in range(h):
            for x in range(w):
                dd = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 / mr
                a = max(0, 1 - dd)
                a = a * a * peak
                if a > 0:
                    px[x, y] = (GLOW_BLUE[0], GLOW_BLUE[1], GLOW_BLUE[2], int(a))
        return img
    if role == "line":
        img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(img)
        col = ACCENT_RED if (h <= 6 or w <= 6) else GLOW_BLUE
        d.rectangle([0, 0, w, h], fill=col + (255,))
        return img
    return None


def render_icon_tint(w, h, tier):
    # flat B8 chrome fill as a conservative icon surface (used only with --icons)
    if tier == "simple":
        return Image.new("RGBA", (w, h), (170, 176, 184, 255))
    return vgrad(w, h, (200, 206, 214), (150, 158, 168))


def main():
    if len(sys.argv) < 3:
        print("uso: ui23_skin_gen.py <tex.tsv> <out-dir> [--icons]"); sys.exit(1)
    tsv, out = sys.argv[1], sys.argv[2]
    do_icons = "--icons" in sys.argv[3:]
    for tier in ("detail", "compact", "simple"):
        os.makedirs(os.path.join(out, tier), exist_ok=True)
    counts = {}
    n_written = 0
    for line in open(tsv):
        line = line.rstrip("\n")
        if not line:
            continue
        parts = line.split("\t")
        if len(parts) < 4:
            continue
        name, _fmt, w, h = parts[0], parts[1], int(parts[2]), int(parts[3])
        if w <= 0 or h <= 0:
            continue
        role = classify(name, w, h)
        if role is None and do_icons and icon_slot(name, w, h):
            role = "icon"
        if role is None:
            continue
        counts[role] = counts.get(role, 0) + 1
        for tier in ("detail", "compact", "simple"):
            img = render_icon_tint(w, h, tier) if role == "icon" else render(role, w, h, tier)
            if img is None:
                continue
            img.save(os.path.join(out, tier, name + ".png"))
        n_written += 1
    print("slots styled:", n_written, counts)


if __name__ == "__main__":
    main()

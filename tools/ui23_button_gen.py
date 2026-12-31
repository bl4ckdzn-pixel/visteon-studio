#!/usr/bin/env python3
"""Recreate hmi button textures as UI23-styled bitmaps.

Each hmi button ships as a finished bitmap (icon + label + background fused),
drawn by the compiled hmi at a fixed position. To make the functional hmi wear
the UI23 look we regenerate those bitmaps: a graphite UI23 card, the real UI23
icon/wordmark (extracted from arm.raw), and — where the stock button carries a
text label — that label re-rendered in the real VWThesis MQB font.

This keeps the hmi program (and all functions) intact; only the pixels change.
It is NOT pixel-identical to the UI23 program's own layout, which only the
jetta23 binary can produce.

Writes <out>/{detail,compact,simple}/<slot>.png for every slot it styles, to be
fed to `vstudio native-resource-redesign`, which picks the tier that fits each
slot's RLE budget.

Usage: ui23_button_gen.py <tex.tsv> <icons-dir> <font.ttf> <out-dir>
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

tex_tsv, icons_dir, font_path, out_dir = sys.argv[1:5]
ICONS = Path(icons_dir)
OUT = Path(out_dir)

# UI23 palette (from the jetta23 generator).
GRAPHITE_TOP = (26, 31, 37)
GRAPHITE_BOT = (8, 10, 13)
CARD_TOP = (34, 40, 47)
CARD_BOT = (18, 22, 28)
GLOW_BLUE = (43, 108, 255)
NEAR_BLACK = (6, 7, 9)
WHITE = (236, 240, 245)

# Map a stock button slot (by substring) to its UI23 treatment:
#   icon   : sprite name in ICONS dir, drawn as the button face (or alongside text)
#   label  : text to render in MQB font, or None when the icon is a full wordmark
#   wordmark: icon already contains the brand text -> fill the button, no label
BUTTONS = [
    # App-Connect brand buttons: UI23 ships full wordmarks.
    ("img_app_connect_carplay",     dict(icon="ui_carplay",     wordmark=True)),
    ("img_app_connect_androidauto", dict(icon="ui_androidauto",  wordmark=True)),
    ("img_app_connect_mirrorlink",  dict(icon="ui_mirrorlink",   wordmark=True)),
]

# Full-screen backgrounds: use the real UI23 art, resized to the slot.
BACKGROUNDS = {
    "img_app_connect_view_bg": "ui_spotlight",   # 800x480 graphite spotlight
    "img_app_connect_view_spot": "ui_spotlight",
}


def load_tex():
    rows = {}
    for ln in Path(tex_tsv).read_text().splitlines():
        p = ln.split("\t")
        if len(p) >= 4:
            rows[p[0]] = (int(p[2]), int(p[3]))
    return rows


def vgrad(w, h, top, bot):
    img = Image.new("RGBA", (w, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = (int(top[0] + (bot[0] - top[0]) * t),
             int(top[1] + (bot[1] - top[1]) * t),
             int(top[2] + (bot[2] - top[2]) * t), 255)
        for x in range(w):
            px[x, y] = c
    return img


def fit(im, bw, bh, pad):
    s = min((bw - 2 * pad) / im.width, (bh - 2 * pad) / im.height)
    s = min(s, 4.0)
    return im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))),
                     Image.LANCZOS)


def is_active(slot):
    return "active" in slot or "_glow" in slot


def is_glow(slot):
    return "_glow" in slot


def card(w, h, active, glow):
    if glow:
        img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        px = img.load()
        cx, cy = w / 2, h / 2
        mr = max(1, min(w, h) / 2)
        for y in range(h):
            for x in range(w):
                d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 / mr
                a = max(0, 1 - d)
                a = a * a * 110
                if a > 0:
                    px[x, y] = (GLOW_BLUE[0], GLOW_BLUE[1], GLOW_BLUE[2], int(a))
        return img
    img = vgrad(w, h, CARD_TOP if active else GRAPHITE_TOP,
                CARD_BOT if active else GRAPHITE_BOT)
    d = ImageDraw.Draw(img)
    # thin accent line on the active face
    if active and h > 8:
        d.line([(6, h - 2), (w - 6, h - 2)], fill=GLOW_BLUE + (255,), width=2)
    return img


def render_button(slot, w, h, spec, font):
    glow = is_glow(slot)
    active = is_active(slot)
    img = card(w, h, active, glow)
    if glow:
        return img  # glow layer is just the blue halo
    icon_name = spec.get("icon")
    if icon_name and (ICONS / f"{icon_name}.png").exists():
        ic = Image.open(ICONS / f"{icon_name}.png").convert("RGBA")
        if spec.get("wordmark"):
            ic = fit(ic, w, h, pad=max(4, h // 6))
            x = (w - ic.width) // 2
            y = (h - ic.height) // 2
            img.alpha_composite(ic, (x, y))
        else:
            ic = fit(ic, h, h, pad=max(3, h // 6))
            img.alpha_composite(ic, (max(6, h // 8), (h - ic.height) // 2))
            label = spec.get("label")
            if label:
                d = ImageDraw.Draw(img)
                fs = max(12, int(h * 0.42))
                f = font.font_variant(size=fs)
                tx = max(6, h // 8) + ic.width + 10
                bb = d.textbbox((0, 0), label, font=f)
                ty = (h - (bb[3] - bb[1])) // 2 - bb[1]
                d.text((tx, ty), label, fill=WHITE + (255,), font=f)
    return img


def render_bg(name, w, h):
    art = ICONS / f"{BACKGROUNDS[name]}.png"
    base = vgrad(w, h, GRAPHITE_TOP, GRAPHITE_BOT)
    if art.exists():
        im = Image.open(art).convert("RGBA").resize((w, h), Image.LANCZOS)
        base.alpha_composite(im)
    return base


def main():
    tex = load_tex()
    for tier in ("detail", "compact", "simple"):
        (OUT / tier).mkdir(parents=True, exist_ok=True)
    styled = 0
    font = ImageFont.truetype(font_path, 28)
    for slot, (w, h) in tex.items():
        spec = None
        # 9-slice selection-frame pieces (_bg_lc_n ...) are not button faces.
        if "_bg_" not in slot:
            for sub, s in BUTTONS:
                if slot.startswith(sub):
                    spec = s
                    break
        if spec is not None:
            img = render_button(slot, w, h, spec, font)
        elif slot in BACKGROUNDS:
            img = render_bg(slot, w, h)
        else:
            continue
        for tier in ("detail", "compact", "simple"):
            img.save(OUT / tier / f"{slot}.png")
        styled += 1
    print(f"buttons styled: {styled}")


if __name__ == "__main__":
    main()

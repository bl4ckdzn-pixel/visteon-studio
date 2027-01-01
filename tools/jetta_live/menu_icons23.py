#!/usr/bin/env python3
"""Ícones do menu principal desenhados em vetor, 150x108 RGBA.

Trânsito, TV e Imagens já são traço branco liso e ficam como estão. Os outros
vinham de um recorte com relevo ou caíam entre dois pixels, e na tela da central
parecem borrados. Aqui eles são refeitos com a mesma silhueta e posição, num só
traço, com as retas alinhadas ao pixel. Sem dependências além do
Pillow, e o resultado é sempre o mesmo.

Uso: menu_icons23.py <ui23ref.raw> <lab/ui_assets.h>   troca as células no lugar
"""
import math
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw

W, H = 150, 108
K = 8                    # subamostras por eixo
X0, Y0, U = 29, 17, 4    # origem do desenho no bloco e unidades por pixel
PEN = 12                 # traço, em unidades (3 px). Retas em 4k+2 caem no pixel


class Pen:
    def __init__(self):
        self.mask = Image.new("L", (W * K, H * K), 0)
        self.draw = ImageDraw.Draw(self.mask)

    @staticmethod
    def at(p):
        return ((X0 + p[0] / U) * K, (Y0 + p[1] / U) * K)

    def dot(self, p, r, ink=255):
        x, y = self.at(p)
        r = r * K / U
        self.draw.ellipse((x - r, y - r, x + r, y + r), fill=ink)

    def line(self, points, width=PEN, closed=False, ink=255):
        points = list(points) + ([points[0]] if closed else [])
        for a, b in zip(points, points[1:]):
            n = max(1, int(math.dist(a, b) * K / U / 2))
            for i in range(n + 1):
                t = i / n
                self.dot((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), width / 2, ink)

    def fill(self, points, ink=255):
        self.draw.polygon([self.at(p) for p in points], fill=ink)

    def tile(self):
        alpha = self.mask.resize((W, H), Image.BOX)
        # Cor pré-multiplicada, como o resto do atlas.
        return Image.merge("RGBA", (alpha, alpha, alpha, alpha))


def bezier(p0, p1, p2, p3, n=24):
    out = []
    for i in range(n + 1):
        t = i / n
        a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        out.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0],
                    a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return out


def arc(cx, cy, r, a, b, n=48):
    return [(cx + r * math.cos(math.radians(a + (b - a) * i / n)),
             cy + r * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]


def rounded(x0, y0, x1, y1, r):
    return (arc(x1 - r, y0 + r, r, -90, 0, 12) + arc(x1 - r, y1 - r, r, 0, 90, 12) +
            arc(x0 + r, y1 - r, r, 90, 180, 12) + arc(x0 + r, y0 + r, r, 180, 270, 12))


def radio():
    p = Pen()
    p.line([(46, 106), (314, 106), (314, 258), (46, 258)], closed=True)
    p.line([(86, 106), (178, 44)])
    for y in (146, 170, 194):
        p.line([(82, y), (150, y)])
    p.line(arc(234, 182, 44, 0, 360, 120), closed=True)
    return p


def network():
    p = Pen()
    p.line(arc(182, 158, 112, 0, 360, 180), closed=True)
    p.line([(182 + 54 * math.cos(math.radians(a)), 158 + 112 * math.sin(math.radians(a)))
            for a in range(0, 360, 3)], closed=True)
    p.line([(182, 46), (182, 270)])
    for y in (102, 158, 214):
        half = math.sqrt(112 ** 2 - (y - 158) ** 2)
        p.line([(182 - half, y), (182 + half, y)])
    return p


def media():
    p = Pen()
    p.line(arc(182, 158, 112, 0, 360, 180), closed=True)
    p.line([(150, 106), (230, 158), (150, 210)], closed=True)
    return p


def connect():
    p = Pen()
    p.line(rounded(62, 42, 270, 166, 12), closed=True)
    p.fill([(184, 98), (318, 98), (318, 290), (184, 290)], 0)       # recuo do telefone
    p.line(rounded(202, 118, 298, 270, 14), closed=True)
    p.line([(208, 238), (292, 238)])
    p.line(bezier((112, 130), (112, 96), (132, 86), (160, 86)), 11)  # da tela para o telefone
    p.fill([(156, 64), (190, 86), (156, 108)])
    p.line(bezier((274, 150), (274, 184), (262, 194), (248, 196)), 11)
    p.fill([(252, 176), (222, 196), (252, 216)])
    return p


def phone():
    p = Pen()
    path = [(218, 46)] + bezier((218, 46), (262, 58), (278, 92), (254, 134)) + \
        [(190, 244)] + bezier((190, 244), (170, 278), (124, 276), (98, 242)) + \
        [(130, 194)] + bezier((130, 194), (150, 214), (164, 204), (176, 184)) + \
        [(206, 134)] + bezier((206, 134), (218, 112), (212, 104), (190, 94))
    p.line(path, closed=True)
    return p


def car():
    p = Pen()
    body = [(68, 128)] + bezier((68, 128), (82, 92), (88, 70), (106, 70), 16) + \
        bezier((254, 70), (272, 70), (278, 92), (292, 128), 16) + \
        bezier((292, 128), (304, 142), (302, 152), (302, 168), 12) + [(302, 242), (262, 242), (262, 218),
        (98, 218), (98, 242), (58, 242), (58, 168)] + bezier((58, 168), (58, 152), (56, 142), (68, 128), 12)
    p.line(body, closed=True)
    for s in (-1, 1):
        x = lambda d: 180 + s * d
        p.fill(bezier((x(116), 118), (x(116), 106), (x(140), 104), (x(142), 116), 12) + [(x(138), 128), (x(120), 130)])
        p.fill([(x(98), 148), (x(66), 156), (x(56), 164), (x(66), 174), (x(92), 172)])
        p.line([(x(60), 164), (x(14), 164)], 8)
    p.dot((180, 164), 12)
    return p


def nav():
    p = Pen()
    p.line([(176, 56), (270, 262), (176, 210), (82, 262)], closed=True)
    return p


def gear(p, cx, cy, teeth, root, tip, turn):
    path = []
    for i in range(teeth * 40):
        a = 2 * math.pi * i / (teeth * 40)
        wave = math.tanh(2.2 * math.cos(teeth * a)) / math.tanh(2.2)
        r = (root + tip) / 2 + (tip - root) / 2 * wave
        path.append((cx + r * math.sin(a + turn), cy - r * math.cos(a + turn)))
    p.line(path, closed=True)


def setup():
    p = Pen()
    gear(p, 82, 102, 8, 42, 60, 0)
    p.line(arc(82, 102, 14, 0, 360, 48), closed=True)
    gear(p, 242, 176, 9, 74, 98, 0)
    p.line(arc(242, 176, 30, 0, 360, 72), closed=True)
    return p


def sound():
    p = Pen()
    p.line([(94, 106)] + arc(58, 122, 16, -90, -180, 12) + arc(58, 194, 16, 180, 90, 12) + [(94, 210)])
    p.line([(118, 104), (206, 52), (206, 264), (118, 212)], closed=True)
    p.line(arc(196, 156, 82, -40, 40))
    p.line(arc(196, 156, 118, -46, 46))
    return p


def climate():
    p = Pen()
    cx, cy = 182, 158
    at = lambda r, a: (cx + r * math.sin(a), cy - r * math.cos(a))
    p.line([at(60, i * math.pi / 3) for i in range(6)], closed=True)
    for i in range(6):
        a = i * math.pi / 3
        p.line([at(60, a), at(112, a)])
        for s in (-1, 1):
            tip = at(84, a)
            p.line([tip, (tip[0] + 32 * math.sin(a + s * .85), tip[1] - 32 * math.cos(a + s * .85))])
    return p


ICONS = {"dpArtRadio": radio, "dpArtOnline": network, "dpArtMedia": media, "dpArtConnect": connect, "dpArtPhone": phone, "dpArtCar": car,
         "dpArtNav": nav, "dpArtSetup": setup, "dpArtSound": sound, "dpArtClimate": climate}


def tiles():
    return {name: draw().tile().tobytes() for name, draw in ICONS.items()}


def main():
    pack, header = map(Path, sys.argv[1:])
    text = header.read_text()
    segments = [(4096, 15727236), (20000000, 468 * 223 * 4), (24000000, 2985524), (90948418, 5623552),
                (27000000, W * H * 4)]
    data = bytearray(pack.read_bytes())
    for name, pixels in tiles().items():
        offset, width, height = map(int, re.search(rf"\b{name}=\{{(\d+),(\d+),(\d+)\}}", text).groups())
        if (width, height) != (W, H):
            raise SystemExit(f"{name}: tamanho inesperado")
        start = 0
        for base, size in segments:
            if base <= offset and offset + len(pixels) <= base + size:
                data[start + offset - base:start + offset - base + len(pixels)] = pixels
                break
            start += size
        else:
            raise SystemExit(f"{name}: fora do pacote")
    pack.write_bytes(data)


if __name__ == "__main__":
    main()

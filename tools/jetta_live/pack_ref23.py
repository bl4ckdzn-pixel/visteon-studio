#!/usr/bin/env python3
"""Monta o pacote de arte UI23 de referência (ui23ref.raw) e o laboratório de headers.

Entrada: a pasta 05-Codigo do pacote UI23-Completo (medidas/ + art/) e o
atlas anterior (emulator/b8-lab/ui23/arm.raw), de onde vêm o ícone extra da Climatização, que a
referência não tem, as seis telas de inicialização (a referência traz só os nomes) e os fundos e ícones dos cinco modos de condução: o
proprietário preferiu os antigos, com a paisagem refletida na lateral do carro.
As duas engrenagens vazadas do OEM (media5532.raw anterior) são o único ícone
de Ajustes: rodapés, Modo de condução e bloco do menu.
Saída, numa pasta nova:

  ui23ref.raw     segmentos concatenados, na ordem de SEGMENTS
  media5532.raw   medidas/media.bin (ícones OEM da referência) com as engrenagens vazadas
  font.raw        cópia de medidas/font.raw
  volume5532.raw  cópia da arte OEM de volume (nota e mudo)
  lab/ui_assets.h header da referência + sprite extra dpArtClimate
  lab/pq_dials.h, lab/media22_assets.h  copiados do laboratório atual

O carregador em views23.h (ramo PREVIEW_LEN) lê cada segmento para o mesmo
deslocamento absoluto que o exportador da referência usa (embedded23.h), então
as rotinas b8 desenham pixel a pixel como as telas Tela.png.
Só lê arquivos locais. Não grava nada na central.
"""
import hashlib
import math
import re
import shutil
import sys
from pathlib import Path

# (arquivo em medidas/, deslocamento absoluto no atlas, tamanho)
SEGMENTS = [
    ("art.bin", 4096, 15727236),
    ("inspecao.bin", 20000000, 468 * 223 * 4),
    ("relogio.bin", 24000000, 2985524),
    ("jetta.bin", 90948418, 5623552),
]
EXTRA_OFFSET = 27000000          # livre na referência (relogio termina em 26985524)
START_OFFSET = 28000000          # livre até jetta.bin
START = [f"b8_{kind}{i}" for i in range(6) for kind in ("start", "thumb")]
CLIMATE_W, CLIMATE_H = 150, 108  # mesmo tamanho dos outros ícones do menu
# Fundo e ícone de cada perfil: Eco, Comfort, Normal, Sport, Individual.
DRIVING = [f"{kind}{i}" for i in range(5) for kind in ("dpScene", "dpMode")]
VOLUME = (14520, "7cfa2894825681477bc58a04b6db1866df28a808f456ae72bd65241d53ec1204")
GEARS_AT, GEARS_W, GEARS_H = 216540, 58, 39    # OEM_GEARS em media22_assets.h
OLD_MEDIA = "9670b0ff7cb4aac802bc9d92f6b9def8f87bd8d2a8d2f93d26cad6fb218534d5"
OLD_ATLAS = "7843651c88153b0688bac142e84995b8d76ee5e1879392cd97ec11a9de93a915"


def sprite(header: str, name: str):
    found = re.findall(r"B8Sprite\s+%s\s*=\s*\{(\d+),(\d+),(\d+)\}" % name, header)
    if not found:
        raise SystemExit(f"sprite ausente: {name}")
    return tuple(map(int, found[-1]))


def gears_tile(gears: bytes, width: int, height: int) -> bytes:
    """Amplia as engrenagens para o bloco do menu, mantendo o contorno nítido.

    Interpola a máscara, refaz a borda em 0,5 e usa o mesmo degradê vertical
    (255 a 220) e a mesma altura (23 a 83) dos outros ícones do menu.
    """
    left, top, right, bottom = 7, 3, 50, 34          # área ocupada na arte OEM
    scale = 60 / (bottom - top)
    x0 = 75 - (right - left) * scale / 2

    def mask(x: float, y: float) -> float:
        i, j = math.floor(x), math.floor(y)
        total = 0.0
        for b in (j, j + 1):
            for a in (i, i + 1):
                if 0 <= a < GEARS_W and 0 <= b < GEARS_H:
                    alpha = gears[(b * GEARS_W + a) * 4 + 3]
                    total += alpha * (1 - abs(x - a)) * (1 - abs(y - b))
        return total / 255

    out = bytearray()
    for y in range(height):
        shade = round(255 - 35 * min(max((y - 23) / 60, 0), 1))
        for x in range(width):
            hits = sum(mask((x + (a + .5) / 4 - x0) / scale + left - .5,
                            (y + (b + .5) / 4 - 23) / scale + top - .5) >= .5
                       for b in range(4) for a in range(4))
            alpha = round(hits * 255 / 16)
            out += bytes((shade, shade, shade, alpha) if alpha else (0, 0, 0, 0))
    return bytes(out)


def main() -> None:
    if len(sys.argv) != 6:
        raise SystemExit("uso: pack_ref23.py <05-Codigo> <arm.raw antigo> <lab atual> <volume5532.raw> <saida>")
    code, old_atlas, old_lab, volume, out = map(Path, sys.argv[1:])
    # Outra build do atlas tem as mesmas dimensões com deslocamentos diferentes.
    with open(old_atlas, "rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != OLD_ATLAS:
            raise SystemExit("atlas antigo diferente do esperado")
    old_media = (old_lab / "media5532.raw").read_bytes()
    if hashlib.sha256(old_media).hexdigest() != OLD_MEDIA:
        raise SystemExit("media5532.raw antigo diferente do esperado")
    gears = old_media[GEARS_AT:GEARS_AT + GEARS_W * GEARS_H * 4]
    volume_art = volume.read_bytes()
    if (len(volume_art), hashlib.sha256(volume_art).hexdigest()) != VOLUME:
        raise SystemExit("volume5532.raw diferente do esperado")
    out.mkdir(parents=True, exist_ok=False)
    (out / "lab").mkdir()
    medidas = code / "medidas"

    ref_header = (code / "art" / "ui_assets.h").read_text()
    old_header = (old_lab / "ui_assets.h").read_text()

    # Ícone da Climatização: recorte 150x108 do topo da célula 150x150 antiga,
    # o mesmo enquadramento dos outros ícones do menu da referência.
    offset, width, height = sprite(old_header, "dpArtClimate")
    if (width, height) != (150, 150):
        raise SystemExit("dpArtClimate antigo precisa ter 150x150")
    with open(old_atlas, "rb") as f:
        f.seek(offset)
        cell = f.read(width * height * 4)
        driving = []
        for name in DRIVING:
            source, target = sprite(old_header, name), sprite(ref_header, name)
            if source[1:] != target[1:]:
                raise SystemExit(f"{name}: tamanho diferente da referência")
            f.seek(source[0])
            pixels = f.read(source[1] * source[2] * 4)
            if len(pixels) != source[1] * source[2] * 4:
                raise SystemExit(f"{name}: atlas antigo incompleto")
            driving.append((target[0], pixels))
        # Telas de inicialização: o header da referência as declara vazias.
        b8_header = (code / "art" / "b8_assets.h").read_text()
        old_b8 = (old_lab / "b8_assets.h" if (old_lab / "b8_assets.h").is_file()
                  else old_lab.parent / "b8_assets.h").read_text()
        start = bytearray()
        for name in START:
            offset, width, height = sprite(old_b8, name)
            if (width, height) != ((800, 480) if "start" in name else (410, 246)):
                raise SystemExit(f"{name}: tamanho inesperado")
            f.seek(offset)
            pixels = f.read(width * height * 4)
            if len(pixels) != width * height * 4 or any(a != 255 for a in pixels[3::4]):
                raise SystemExit(f"{name}: imagem inesperada")
            empty = f"B8Sprite {name}={{0}}"
            if b8_header.count(empty) != 1:
                raise SystemExit(f"{name}: a referência já o define")
            b8_header = b8_header.replace(
                empty, f"B8Sprite {name}={{{START_OFFSET + len(start)},{width},{height}}}")
            start += pixels
    climate = cell[: CLIMATE_W * CLIMATE_H * 4]
    offset, width, height = sprite(ref_header, "dpArtGears")
    if (width, height) != (GEARS_W, GEARS_H):
        raise SystemExit("dpArtGears precisa ter o tamanho de OEM_GEARS")
    replaced = driving + [(offset, gears)]
    offset, width, height = sprite(ref_header, "dpArtSetup")
    replaced.append((offset, gears_tile(gears, width, height)))

    with open(out / "ui23ref.raw", "wb") as pack:
        for name, base, size in SEGMENTS:
            data = bytearray((medidas / name).read_bytes())
            if len(data) != size:
                raise SystemExit(f"{name}: tamanho {len(data)} != {size}")
            for target, pixels in replaced:
                at = target - base
                if 0 <= at and at + len(pixels) <= size:
                    data[at:at + len(pixels)] = pixels
            pack.write(data)
        pack.write(climate)
        pack.write(start)

    media = bytearray((medidas / "media.bin").read_bytes())
    media[GEARS_AT:GEARS_AT + len(gears)] = gears
    (out / "media5532.raw").write_bytes(media)
    shutil.copyfile(medidas / "font.raw", out / "font.raw")
    (out / "volume5532.raw").write_bytes(volume_art)
    extra = (
        "\n/* Extra do Visteon Studio (fora da referência): ícone do menu Climatização.\n"
        "   Fica no segmento final de ui23ref.raw, depois de relogio.bin. */\n"
        f"static const B8Sprite dpArtClimate={{{EXTRA_OFFSET},{CLIMATE_W},{CLIMATE_H}}};\n"
        f"#define UI23_REF_EXTRA_OFFSET {EXTRA_OFFSET}\n"
        f"#define UI23_REF_EXTRA_LEN {len(climate)}\n"
        f"#define UI23_REF_START_OFFSET {START_OFFSET}\n"
        f"#define UI23_REF_START_LEN {len(start)}\n"
    )
    (out / "lab" / "ui_assets.h").write_text(ref_header + extra)
    shutil.copyfile(old_lab / "media22_assets.h", out / "lab" / "media22_assets.h")
    # Sprites b8 (inspeção, ícones mini...) com os deslocamentos da referência.
    (out / "lab" / "b8_assets.h").write_text(b8_header)
    # Mostradores PQ da referência, embutidos como no pq_dials.h antigo.
    with open(out / "lab" / "pq_dials.h", "w") as h:
        h.write("/* Gerado por pack_ref23.py a partir de medidas/pq*.bin da referência. */\n")
        for name, side in (("pqDial", 231), ("pqHand", 254), ("pqBlack", 254), ("pqRed", 254)):
            data = (medidas / f"{name}.bin").read_bytes()
            if len(data) != side * side * 4:
                raise SystemExit(f"{name}.bin: tamanho inesperado")
            h.write(f"static const unsigned char {name}[]={{\n")
            for i in range(0, len(data), 32):
                h.write(",".join(map(str, data[i:i + 32])) + ",\n")
            h.write("};\n")
        h.write("static const unsigned char pqForce[254*254*4]={0};\n")
    shutil.copyfile(out / "font.raw", out / "lab" / "font.raw")

    for name in ("ui23ref.raw", "media5532.raw", "font.raw", "volume5532.raw"):
        digest = hashlib.sha256((out / name).read_bytes()).hexdigest()
        print(digest, name)


if __name__ == "__main__":
    main()

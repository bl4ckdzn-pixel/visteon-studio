"""Offline verification of Jetta Painel CSV files. Only emit selected readings."""
import csv
from pathlib import Path
import math
import sys

COLUMNS = [
    ("Velocidade", "km/h"), ("Rotação", "rpm"), ("Temperatura externa", "°C"),
    ("Líquido de arrefecimento", "°C"), ("Carga do motor", "%"),
    ("Pressão do coletor", "kPa"), ("Pressão barométrica", "kPa"),
    ("Pressão do turbo", "bar"),
]

def samples(path):
    if "SIMULADO" in str(path).upper():
        raise ValueError("Selecione uma gravação de diagnóstico fora do modo simulado.")
    last = -1
    frame = {}
    with Path(path).open(encoding="utf-8-sig", newline="") as f:
        rows = csv.DictReader(f, delimiter=";")
        if rows.fieldnames != ["segundos", "sensor", "valor", "unidade"]:
            raise ValueError("Formato desconhecido")
        for row in rows:
            t = float(row["segundos"].replace(",", "."))
            if not math.isfinite(t) or t < 0 or t < last:
                raise ValueError("Tempo inválido")
            if t != last:
                if frame:
                    yield frame
                last, frame = t, {}
            field = row["sensor"], row["unidade"]
            if field not in COLUMNS:
                continue
            value = float(row["valor"].replace(",", "."))
            if not math.isfinite(value) or field in frame:
                raise ValueError("Amostra inválida ou duplicada")
            frame[field] = value
    if frame:
        yield frame

if __name__ == "__main__":
    if not sys.argv[1:]:
        raise SystemExit("Informe uma ou mais gravações CSV do Jetta Painel.")
    for path in sys.argv[1:]:
        for frame in samples(path):
            print(*(frame.get(key, math.nan) for key in COLUMNS))

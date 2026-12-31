# Bench UI23 (jetta23) — demonstração no QEMU

A interface UI23 **exata** (layout, telas e botões iguais ao Passat B8) só existe
rodando o programa `jetta23`, não por skin de textura no hmi. Este bench a executa
no emulador para você **ver e usar** o visual-alvo.

> **Não instalável.** O `jetta23` substitui o `opt/hmi` e **não** sobe
> `vmf`/`pwr_agent`. Numa central real ele bricaria rádio, telefone, CAN e App-Connect
> (reboot loop). É só demonstração em QEMU. Nada é gravado na central.

## Bootar

```bash
export PATH="/opt/homebrew/bin:$PATH"
P=$PWD   # raiz do projeto
FW=$P/emulator/variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar
QEMU_VIP_PORT=4466 "$P/emulator/rcd330-fw/tools/run_rcd330.sh" \
  --fw "$FW" --coding-file "$P/emulator/coding/coding_pq.json" \
  --headless --qmp /tmp/vs_ui23_qmp.sock
```

Depois de ~50 s, destrave o antifurto (só no emulador):

```bash
printf 'SAFECODE 0\n' | nc -w1 127.0.0.1 4466
```

## Navegar / capturar

Os hardkeys do VIP são momentâneos; a navegação é por toque QMP:

```bash
H=$P/tools/emu_ctl.py; SOCK=/tmp/vs_ui23_qmp.sock
python3 "$H" screendump "$SOCK" /tmp/t.ppm   # captura 800x480
python3 "$H" tap "$SOCK" <x> <y>             # toque (0..799, 0..479)
```

Home: 8 tiles grafite + underglow azul (coords dos centros):

| Tile | x,y | Tile | x,y |
|------|-----|------|-----|
| Rádio | 130,105 | App-Connect | 670,105 |
| Mídia | 315,105 | Telefone | 130,295 |
| Car-Net | 490,105 | Veículo | 315,295 |
| Navegação | 490,295 | Trânsito | 670,295 |

Voltar à home: toque no `<` (topo-direito ~755,30) nas telas de lista, ou no
ícone de carro (~40,22) nas telas escuras.

## Telas comprovadas (dez/2026)

Rádio (94,7 MHz FM, 6 presets), Mídia, Car-Net (Serviços online/WLAN/App-Connect),
App-Connect (wordmarks android auto / Apple CarPlay / MirrorLink reais), Telefone,
Veículo (render realista do Jetta TSI preto), Navegação (mapa + rota, "Demonstração
sem GPS"), Trânsito. Página 2 do menu existe (dots no rodapé).

## Arte

Os pixels vêm de `emulator/b8-lab/ui23/arm.raw` (86,7 MB), indexado por
`ui23/ui_assets.h` (sprites RGBA em offsets; wordmarks 205×93, ícones 36×34,
`ui_spotlight` 800×480, composições `html_*` em RLE). Fonte: `ui23/VWThesis MQB
Regular.ttf`. Extração reaproveitável: `tools/ui23_extract.py`.

Parar o emulador: `pkill -f 'qemu-system-arm|qemu-system-rh850'`.

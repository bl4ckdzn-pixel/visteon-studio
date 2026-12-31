# HMI UI23 funcional ligado ao VMF (jetta23-vmf)

A interface UI23 **com função real** não é o `jetta23` (mockup, substitui o
`opt/hmi` e mata `vmf`/`pwr_agent`). O caminho funcional já existe no repo:
`tools/jetta_live/` compila **`jetta23-vmf`**, um **companheiro read-only** que
roda **ao lado** do `opt/hmi` original e lê o barramento VMF, renderizando telas
UI23 numa surface própria (`/tmp/jetta-panel`). Nenhuma função é removida.

## Arquitetura
- `jetta23-vmf`: só recebe VMF (`nw_vmf_connect` + grupos em `vmf23.h`), sem
  display handles, sem input, sem `nw_vmf_send` (verificado em `prepare23.py`).
  Decodifica tuner (grupo 111 → `radio23_decode`, `extra23.h`), áudio (0x3f),
  velocidade (162), portas, temperatura, etc. (`live.h`).
- Renderização em `surface23.c`/`display_arm23.c`; telas em `home23.h`,
  `pages23.h`, `views23.h`; navegação em `routes23.h`
  (SPORT/STATUS/HOME/MENU/MORE/VEHICLE/AUDIO/TUNER/…).
- Variant pronto: `emulator/variants/5532-VMF-UI23-QEMU-APENAS.tar` (opt/hmi +
  opt/vmf + opt/pwr_agent + opt/vstudio/jetta23-vmf).
- `arm23-display` (cmdline `vst.arm23=1`) renderiza no `/dev/fb0` real; o
  `jetta23-vmf` é o leitor VMF puro + surface.

## Comprovado no emulador (dez/2026) — `bench23.py`
`PYTHONPATH=tools:tools/jetta_live:emulator/rcd330-fw/tools python3
tools/jetta_live/bench23.py emulator/variants/5532-VMF-UI23-QEMU-APENAS.tar <result>`

- **Serviços vivos antes e depois**: hmi, vmf, jetta23-vmf, pwr_agent, audio_proc,
  camera, media, vgw, exlap, connect_mgr, carplayd, iap2d. OEM renderiza (oem True).
- **Dados VMF reais decodificados** (3982 msgs, 970 decodificadas): velocidade 52
  km/h, rotação 2370 rpm, bateria 12,6–12,9 V, temp 21–28 °C, volume 10, mudo
  desligado, portas (Passageiro/Traseira esq. Aberta). Valores batem com o
  injetado via VIP.
- **Surfaces UI23 renderizadas** com esses dados: Home, Áudio (Som), Veículo
  (portas + Jetta preto), Sport (Monitor de desempenho). Tudo ao vivo.

## Limite atual — Rádio (freq FM)
A view de tuner (`show_radio23`, page `tuner`) e o decode (grupo 111) existem,
mas o **tuner emulado do QEMU não transmite a frequência no grupo 111** (fica
mudo; VIP `TUNER`/arrows/band sem efeito, sem `EVT TUNER`). Então a freq FM ao
vivo **não é demonstrável no emulador**. No hardware real o grupo 111
alimentaria a tela — mas o projeto **não grava na central**. O `page tuner`
também não trocou a view neste run (fallback Sport); a troca de view do daemon
precisa de ajuste (arquivo `view` / rota).

## Próximos
1. Alimentar um grupo 111 sintético no bench só para demonstrar a tela de Rádio.
2. Corrigir a troca de view (`page tuner`) do daemon.
3. Expandir/polir as views UI23 e amarrar mais sinais VMF.

## Sinais VMF e views do binário pré-compilado (dez/2026)
O `jetta23-vmf` pré-compilado decodifica do barramento VMF e escreve em
`/tmp/jetta-panel/status` (JSON): connected, accessory, ignition, power, portas
(driver/passenger/rl/rr/trunk/hood), handbrake, lights, night, reverse,
wheel/wheelEvents, **ops1-8 (ParkPilot)**, mute/mute1-3, volumeRaw, volts100
(bateria), temp10, kmh100, rpm4, seconds. Views prontas (routes23.h): sport,
status, home, menu, more, vehicle, audio, tuner, trip. 7 comprovadas com dados
reais: Home, Estado do veículo, Veículo, Sport, Áudio, Menu, Menu 2.

NÃO decodifica CAR_CLIM/RANGE/TRIP/TPMS/SVC (clima, autonomia, trip, pressão de
pneus, revisão): o VIP aceita os comandos mas o `live.h` do binário não tem
esses grupos.

### Limite do rebuild (bloqueado)
Amarrar sinais novos (ex.: clima/autonomia) ou polir as views exige recompilar
`jetta23-vmf`, e isso está **bloqueado**: `main.c` inclui `b8/DiscoverBase.h` +
`pages23.h`, que usam 22 sprites `dpArt*` definidos só no lab **UI23.1**
(`B8_BYTES 107446686`), ausente do repo. O lab local
(`emulator/b8-lab/ui23`, 90948418) usa nomes `ui_*`, sem `dpArt*`; `zig cc`
falha com `use of undeclared identifier dpArtConnect`. `build_jetta_display.py`
apenas valida o lab, não o gera. Portanto: usar os binários pré-compilados; só
reconstruir após obter/regerar o lab UI23.1.

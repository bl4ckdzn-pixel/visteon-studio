# Homebrew Launcher — como funciona e porte para a 5516

Análise de engenharia reversa do Homebrew Launcher do repositório
`ergosteur/rcd330-noname-mods` (licença MIT), com a avaliação de porte para a nossa
central Visteon MIB2 STD+ PQ, PN 6RF035187C, HW 557, firmware **5516**. Base de referência
do repositório: **5532** (as medições de hardware foram feitas em builds 5.9.9.x sobre
a 5532). Tudo aqui é para desenvolvimento offline e emulação; nada é gravado na central
física nesta etapa.

Fonte primária lida: `docs/homebrew-launcher.md`, `docs/running-homebrew-apps.md`,
`re-notes/homebrew-launcher.md`, `re-notes/running-homebrew-apps.md`,
`tools/homebrew/` (`hb_launcher.c`, `hb_tap.c`, `hb_ui.h`, `hb_runsh.c`, `app-template/`).

## 1. Arquitetura — quatro peças

| Peça | Onde roda | Função |
|---|---|---|
| `libhb_tap.so` (`hb_tap.c`) | dentro de `opt/hmi`, via entrada `DT_NEEDED` (`patchelf --add-needed`, igual ao `libmedia_fixes.so`) | intercepta `read()`; detecta o chord de teclas no fluxo de entrada do próprio hmi e avisa o launcher por socket |
| `hb_launcher` (`hb_launcher.c`) | processo próprio, estático (musl), iniciado pelo `opt/launch.sh` | escuta o socket, cronometra o chord, desenha o menu, roda os apps |
| `hb_ui.h` | header do launcher e dos apps nativos | framebuffer, toque (tap/move/drag), texto na fonte da unidade, widgets no estilo stock |
| `hb_envdump.sh` | `/opt/hb_envdump.sh`, iniciado pelo `opt/launch.sh` e pelo menu | escreve um relatório de hardware/software num pendrive USB |

### Por que essa divisão (decisões de projeto importantes)

- **Não encosta no CarPlay / Android Auto.** `start_carplay.sh` e `launch_aa.sh` ficam
  stock. Ambos são clientes monitorados pelo `pwr_agent` (watchdog); um bug ali cairia no
  CarPlay/AA.
- **O launcher não é registrado no `pwr_agent`**, então não é monitorado. Se travar, não
  dispara o keepalive status-3 que silencia o VIP.
- **O tap tem que viver dentro do hmi.** O `VKeyDriver` do hmi (`readKeyDriver`, offset
  `0xaa77c` na decompilação 5624 do rcd330-fw) abre `/dev/event0` e lê registros
  `struct input_event` de 16 bytes (`EV_KEY`, códigos 1..10). Um segundo processo não
  consegue ler as teclas de forma confiável; interceptar o `read()` do próprio hmi
  funciona.
- **Não envia quando ninguém escuta.** Socket datagrama com `MSG_NOSIGNAL | MSG_DONTWAIT`:
  sem launcher o send falha e é ignorado. Um FIFO levantaria `SIGPIPE` no hmi.

O tap segue as regras do crash do HAL shim: frames de pilha pequenos, sem construtor,
`dlsym(RTLD_NEXT, "read")` preguiçoso no primeiro uso. Identifica o fd das teclas por um
registro que parece evento de tecla (type 1, code 1..10) e um `readlink` de
`/proc/self/fd/N`; o fd confirmado é memorizado.

## 2. Instalação (como o patcher injeta) — e por que é quase independente de versão

`rcd330_patcher.py --homebrew` (exige `--full`, tag `HB` no nome do arquivo):

1. adiciona `opt/hb_launcher`, `opt/lib/libhb_tap.so`, `opt/hb_envdump.sh` e arquivos de
   licença em `opt/licenses/`;
2. coloca uma entrada `DT_NEEDED` para `libhb_tap.so` em `opt/hmi` (via `patchelf`);
3. anexa duas linhas ao `opt/launch.sh`:

```
/opt/hb_envdump.sh &
/opt/hb_launcher &
```

**Nada disso é um byte patch em endereço fixo.** Por isso o launcher **não depende da
versão do firmware** do jeito que os patches de media / RDS / band plan dependem (esses
sim são byte patches em offsets específicos da 5532). `patchelf --add-needed` opera em
qualquer ELF de forma genérica. Esta é a descoberta central para o nosso caso.

⚠️ Ressalva: no repositório, **só foi testado sobre a base 5532**. O tap depende do
comportamento do `read()` do hmi sobre `/dev/event0` (registros de 16 bytes, códigos
1..10). É altamente provável que a 5516 (mesma plataforma PQ, mesmo i.MX6) leia igual, mas
isso **precisa ser comprovado no emulador com a 5516 antes de qualquer conclusão**. Não
presumir compatibilidade.

## 3. Chord e teclas

Keypad em `/dev/event0`. Cada tecla emite o triplo evdev: `EV_MSC`/`MSC_SCAN`,
`EV_KEY` (value 1 down / 0 up), `EV_SYN`. Seis teclas, códigos `EV_KEY` 1..6
(confirmado no hardware, build 5.9.9.50):

| Botão | código `EV_KEY` | `MSC_SCAN` |
|---|---|---|
| RADIO | 1 | 2 |
| MEDIA | 2 | 1 |
| PHONE | 3 | 0 |
| APP | 4 | 6 |
| SETUP | 5 | 5 |
| TUNE (press) | 6 | 4 |

A unidade usa a atribuição **PQ** (códigos 1..6) — a mesma do VIP emulado e **a nossa**
(somos PQ). A rotação do dial e o volume **não** aparecem em `/dev/event0`.

- **Chord padrão: PHONE + SETUP (códigos 3 + 5) juntos por 2000 ms** abre o menu.
  Ajustável: `hb_launcher --keys A,B --hold MS --idle S --close-keys LIST|none`.
- O hmi recebe uma cópia de cada tecla; o launcher só escuta. Soltar o chord não fecha;
  teclas de função (RADIO/MEDIA/PHONE/VOICE/APP/SETUP) fecham a sessão ao serem soltas.
- Dial e volume nunca fecham a sessão e não são escondidos do hmi, então o hmi continua
  reagindo a eles por baixo.

## 4. Sessão: tela e toque

- **Tela.** A tela visível é salva; as páginas são desenhadas num canvas RGB e copiadas
  para `/dev/fb0` no formato que o driver reporta, repintando a cada 250 ms.
- **Restaurar a tela stock.** O hmi continua desenhando enquanto a sessão está aberta.
  Truque do alpha-marker: em formatos de 32 bits com alpha, o launcher escreve seus pixels
  com alpha 254; o hmi escreve 255. Antes de cada repintura, qualquer pixel cujo alpha não
  seja o marcador foi escrito pelo hmi e é copiado para a tela salva — assim a restauração
  não fica desatualizada. Sem campo alpha, restaura o snapshot simples (pode ficar velho).
- **Toque.** `EVIOCGRAB` em `/dev/event1` dá a tela de toque exclusivamente ao launcher;
  o hmi não vê toques durante a sessão, e o kernel solta o grab se o launcher morrer.
  Coordenadas passam pela calibração tslib da unidade (`/etc/pointercal`: eixos trocados e
  invertidos).

## 5. App loader — rodar apps próprios

Um "app" é um programa ARM comum numa pasta do pendrive/SD, rodado pelo menu **Apps**, sem
reflash.

### Layout no drive

```
<drive>/homebrew/apps/
    doom/
        app                 o executável (ARM estático)
        app.ini             manifesto opcional
        DOOM1.WAD           dados, lidos pelo app
```

O executável sempre se chama `app`. `app.ini` opcional: `name` (rótulo do menu), `args`,
`env`. O launcher varre `homebrew/apps/*/` de cada drive montado (USB antes de SD) e lista
cada pasta que tenha um arquivo `app`, marcada com o drive.

No lançamento: o binário é **copiado para tmpfs e tornado executável lá** (funciona
independente das flags de mount do drive); o launcher faz `chdir` para a pasta do app no
drive e executa a cópia em tmpfs, então o app acha seus dados por caminho relativo (ou via
`$HB_APPDIR`). Tela e toque são entregues ao app durante a execução e devolvidos depois,
com um relatório em `homebrew/reports/`.

### Dois tipos de app

- **App de UI nativa** — programa C que desenha com `hb_ui.h`. É o ELF ARM `app`.
- **App shell-tool** — script shell rodado pelo shim `hb_runsh` (`hb_runsh.c`); o shim é o
  ELF `app`, o script vai ao lado. Sem C para escrever.

### Volta ao launcher

Chord **PHONE+SETUP por ~0,7 s** — e só nele, não em tecla única, então as teclas do
faceplate ficam livres para o app. App não-grabbing: o launcher manda `SIGINT` ao process
group. App grabbing (ex. DOOM, `EVIOCGRAB` em `/dev/event0`): o app precisa vigiar o chord
e sair limpo.

### Build dos apps

| Requisito | Detalhe |
|---|---|
| ABI | estático, ARMv7 soft-float, musl (`-target arm-linux-musleabi -mcpu=cortex_a9 -mfloat-abi=soft -static`) |
| Toolchain | zig |
| Template | `tools/homebrew/app-template/` (esqueleto `hello.c` com o contrato de saída `SIGINT`/`SIGTERM` + `touch_close()`/`fb_close()`) |

Musl estático não depende do glibc 2.13 da unidade, então roda independente daquela ABI.

### Iterar no próprio launcher sem reflash

O launcher tem uma flag `--app`: rodado pelo app loader, pula a espera do chord, abre a
sessão na hora e lê `/dev/event0` direto. Uma cópia no drive construída assim é
byte-idêntica ao `/opt/hb_launcher` baked. Um reflash põe o app-loader e o modo `--app` no
launcher baked; depois disso, iterar em qualquer feature do launcher é só copiar o binário
para `homebrew/apps/launcher-dev/app` e rodar pelo menu.

## 6. Integração aos menus nativos — veredito

**Não há integração nos menus MIB2 nativos.** O launcher é um **overlay** aberto por chord,
deliberadamente separado dos processos monitorados pelo `pwr_agent`. Pôr entradas próprias
nos menus nativos do hmi exigiria mexer nos recursos/QML do hmi — byte patches específicos
de versão, frágeis — exatamente o que o repositório evitou de propósito.

Para a nossa central:
- **Caminho viável (overlay por chord):** é o modelo do repositório; não é byte patch de
  endereço fixo, então é o candidato real para a 5516.
- **Integração em menu nativo:** experimental/arriscado e dependente de versão. Não fazer
  sem comprovação; fica como item "experimental" da matriz.

## 7. Porte para a 5516 — classificação

| Item | Classificação | Observação |
|---|---|---|
| Instalação por arquivos + `DT_NEEDED` + append em `launch.sh` | **Adaptação tecnicamente viável** | genérico, não é byte patch; verificar hash do `opt/hmi` 5516 antes/depois |
| Códigos de tecla PQ 1..6 / chord PHONE+SETUP | **Compatibilidade comprovada** (plataforma) | somos PQ; confirmado no hardware 5532, mesma família |
| Tap `read()` sobre `/dev/event0` do hmi 5516 | **A comprovar** | só testado na 5532; validar no emulador com a 5516 |
| App loader (USB/SD, musl estático ARMv7) | **Adaptação tecnicamente viável** | independe do glibc da unidade |
| Byte patches de media/RDS/band | **Incompatível sem rebase** | específicos de offset da 5532; **não** são necessários para o launcher — manter fora |
| Integração em menus nativos | **Experimental** | exige patch de recursos do hmi, dependente de versão |

## 8. Próximos passos propostos (offline/emulador)

1. Compilar `hb_launcher` e `libhb_tap.so` do fonte (zig) a partir de `tools/homebrew/`.
2. Montar um firmware de teste **sobre a 5532** com só `--homebrew` (sem os byte patches
   de media/RDS/band) e rodar no emulador QEMU já integrado ao Visteon Studio, validando
   chord, overlay, toque e um app de exemplo (hello do template).
3. Repetir a montagem **sobre a 5516** e comprovar o tap do `read()` do hmi 5516; comparar
   hash do `opt/hmi` antes/depois do `patchelf`.
4. Só então planejar o módulo "Gerenciamento de aplicativos personalizados" do Visteon
   Studio (seção 8 do brief) com base no que ficou comprovado.

## 9. Resultado do teste no emulador (dez/2026)

Binários compilados com zig 0.17.1 (ARMv7 musl estático; tap como shared glibc 2.13) em
`visteon-studio/emulator/homebrew/build/`. Firmware de teste montado com
`rcd330_patcher.py --homebrew --full` sobre a 5532 → `5532_HB.tar` (patchelf 0.19.3;
`opt/hmi` com DT_NEEDED libhb_tap.so, md5 novo 3d0a6306d24e; AP_VER 7.5.0.4). Bootado no
QEMU (`run_rcd330.sh`, VIP 4455, QMP), SAFECODE 0 para passar o antifurto.

**Comprovado:**
- O firmware patcheado **boota normalmente** e passa o SAFE até os menus reais.
- `hb_launcher` **roda**: log `hb[11.002]: listening, chord keys 3+5 held 2000 ms, idle
  exit 0 s, close keys 0x43e, images: BMP only`.
- `libhb_tap.so` **funciona**: o log mostra `hb[71.029]: key code=3 value=1` e
  `code=5 value=1` — o tap intercepta o `read()` do hmi (5532) e enxerga PHONE(3) e
  SETUP(5). Esta é a peça sensível a versão; está reproduzida no nosso emulador.

**Não comprovado (limitação do emulador, não do firmware):**
- O overlay do launcher **não abriu** pelo chord. O VIP do QEMU emite cada `BTN`
  momentâneo (desce e sobe em ~46 ms), então 3+5 nunca ficam juntos por 2000 ms. O que
  apareceu foi a tela stock **System settings** (efeito de soltar o SETUP) — exatamente o
  que as re-notes do repositório descrevem para o emulador.

**Caminhos para ver o overlay no emulador:**
1. Dar hold de tecla ao VIP (patch no `rcd330_vip.c` do fork + rebuild do QEMU), ou
2. Usar o harness `tools/emu/run_homebrew.sh` com cenário (`capture.sh --ui ui_menu.sh`),
   que dirige o launcher direto, sem depender do chord.

Licença: MIT (ergosteur/rcd330-noname-mods). Documentar componentes reaproveitados e
manter os avisos de licença (`opt/licenses/`: musl, stb, fonte de fallback).

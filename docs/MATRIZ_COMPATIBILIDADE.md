# Matriz de compatibilidade — Visteon 6RF035187C / SW 5516 × rcd330-noname-redux e rcd330-noname-mods

Documento técnico de engenharia reversa conjunta dos dois repositórios públicos, cruzada
com o firmware 5532 que temos localmente e com os relatórios de firmware do repositório
`mods`. Toda afirmação aqui é análise estática de pacotes de atualização e de código-fonte
público; **nada foi testado na central física nem gravado nela**. Datas e hashes vêm dos
relatórios do repositório `mods` (`docs/firmware-reports/`, `re-notes/`), que fizeram a
mesma análise sobre os pacotes 5314/5515/5516/5518/5532/5624/5614/auto210.

## 1. Central-alvo

| Campo | Valor |
|---|---|
| Fabricante / plataforma | Visteon, VW MIB2 STD+ PQ (6.5", i.MX6) |
| Part number | 6RF035187C |
| Hardware | 557 |
| Software instalado | **5516** |
| Bluetooth | C210 (confirmado nos binários) |
| CarPlay / Android Auto | 210.81 / 1.3.0 |
| Resolução | 800 × 480 |
| Veículo | Jetta TSI 2014 preto (barramento PQ) |

O pacote 5516 (`std_plus_pss-6.5inch_5516_pq.tar`, MD5 `70c1001f…`, SHA-256 `7f47150c…`)
é a geração "2017" (kernel `3.0.35-5.1.10`, controlador de rádio 5.5.6.1, BT C210), em um
**repack comunitário**: fontes trocadas por Saira, `opt/sysupdate` substituído pelo binário
de 2016, **todas as telas de inicialização removidas** e `opt/stdplus.ini` editado. Ou seja,
a central provavelmente **não tem imagens de Startscreen** de fábrica — relevante para o
módulo de inicialização.

## 2. Os dois repositórios

| Repo | Licença | Alvo declarado | Conteúdo principal |
|---|---|---|---|
| `DinTonic/rcd330-noname-redux` | **GPL-3.0** | Noname `6RD035187B`, SW **5614** VW PQ ROW | CarPlay sem fio (tradutor Wi-Fi via RTL8821CU): `src/wcpd`, `src/wcpui`, `src/wcp-*`, `src/plugin`, patches de kernel, **emulador** (`emulator/`), docker |
| `ergosteur/rcd330-noname-mods` | **MIT** | Noname Visteon i.MX6 6.5", base 5532/5624 | Patcher + add-ons: mídia (ffmpeg), tuner NA, album art, **Homebrew Launcher** (`tools/homebrew`), `vmfspy`, relatórios de firmware, `re-notes/` |

Ambos miram o **Noname `6RD035187B`**, não o Visteon `6RF035187C`. A compatibilidade não
se decide pelo part number e sim pelos **binários** de cada componente (abaixo).

## 3. A chave: gerações de núcleo e binários compartilhados

Fonte: `mods/re-notes/firmware-packages.md`. MD5 (prefixo) do `opt/hmi` (aplicação Qt da
interface) e do `vipImage.bin` (firmware do controlador de rádio, RH850/V850) por pacote:

| Pacote | `opt/hmi` | `vipImage.bin` | Geração |
|---|---|---|---|
| 5314 / 5515 | `a89d…` | gen 1 | Gen 1 |
| **5516 (o seu)** | **`8a26…`** | **`6ab4e48a…`** | Gen 2 |
| 5518 | `596e…` | `6ab4e48a…` | Gen 2 |
| **5532 / 5624** | `85ee…` | **`6ab4e48a…`** | Gen 2 |
| auto210 | `8d4b…` | `6ab4e48a…` | Gen 2 |
| **5614 VW PQ ROW** (CarPlayCallSoundFixed) | **`8a26…`** | `5161ab3c…` | Gen 2 |
| DE_5614 VW PQ ROW | `8828…` | `5161ab3c…` | Gen 2 |

Conclusões comprovadas (checksum):

1. **Cada pacote Gen-2 tem seu próprio `opt/hmi`.** O HMI do 5516 (`8a26…`) **não** é igual
   ao do 5532 (`85ee…`). Patch de HMI feito em offsets do 5532/5624 **não cai no mesmo lugar**
   no seu 5516.
2. **O `opt/hmi` do 5516 (`8a26…`) é byte-idêntico ao do 5614 VW PQ ROW (`8a26…`).** Então
   um patch de HMI do `redux` (base 5614 ROW) incide **nos mesmos offsets** do seu HMI. Este
   é o achado central para o CarPlay sem fio e para patches funcionais de HMI.
3. **O `vipImage.bin` do 5516 (`6ab4e48a…`) é byte-idêntico ao do 5532/5624/5518/auto210** —
   e é o alvo de RE do projeto dmaniaa. Trabalho no nível do VIP (tuner, band plan) do `mods`
   (base 5532) **porta direto** pro seu VIP. Já o VIP do 5614 (`5161ab3c…`) é **diferente** do
   seu; patch de VIP do redux não serve.
4. 5624 = 5532 byte a byte, exceto `opt/stdplus.ini` (`firmware-5532-vs-5624.md`). Mudar base
   pra 5624 não traz nada.

Resumo do cruzamento:

| Trabalho | Base do repo | Binário-alvo | Bate no seu 5516? |
|---|---|---|---|
| CarPlay sem fio / patch de HMI | redux (5614 ROW `8a26`) | `opt/hmi` | **Sim, mesmos offsets** (confirmar por diff binário dos dois `opt/hmi`) |
| Tuner / band plan no VIP | mods (5532 `6ab4`) | `vipImage.bin` | **Sim, VIP idêntico** |
| Mídia / album art / launcher no HMI | mods (5532 `85ee`) | `opt/hmi` | **Não direto** — precisa rebasear offsets pro HMI `8a26` |

## 4. Matriz por componente

Legenda: **[Direto]** reaproveitável sem mudança · **[Adaptar]** viável com rebase/porte ·
**[HW]** depende de hardware adicional · **[Exp]** experimental · **[Incomp]** incompatível
ou desconhecido.

### Executável HMI (`opt/hmi`, Qt sobre i.MX6)
- Arquitetura: aplicação Qt única, linka `libvmf_client.so` (barramento interno VMF).
- **[Adaptar/Direto]** O binário do seu 5516 == 5614 ROW. Patches de HMI do redux casam por
  offset; patches de HMI do mods (5532) precisam ser rebaseados. Qualquer patch exige ter o
  **`.tar` 5516 local** para extrair o seu `opt/hmi` exato e validar os offsets (hash `8a26`).

### VIP / renderização de rádio e tuner (`vipImage.bin`, RH850)
- **[Direto]** VIP idêntico 5516↔5532. O band plan e o dispatcher de adaptação RE do
  dmaniaa/mods são offsets literais no seu VIP. Base sólida para tuner NA e afins.

### Renderização gráfica e camadas de overlay
- HMI é Qt; "overlay" prático = app homebrew desenhando por cima, ou patch no HMI.
- **[Adaptar]** O launcher homebrew (mods) roda um app nativo em tela cheia por cima do HMI —
  é o caminho de overlay comprovado, mas depende do launcher (ver abaixo).

### Eventos de toque e botões físicos
- **[Direto]** O emulador do redux/rcd330-fw injeta toque e teclas (`emulator/tools/tap.py`,
  `key.py`); o homebrew expõe entrada (`hb_input.h`, `hb_tap.c`). Mapeamento de toque 800×480
  reaproveitável para testes.

### Comunicação interna entre apps (IPC)
- **[Direto, documentado]** Dois mecanismos: **VMF** (`libvmf_client.so`, `nw_vmf_*`, sockets
  UDP `/tmp/127.0.0.1…`, registro por `vmf_client_id`) para dados do veículo e mídia; e as
  filas `race_msg_queue_*` do `connect_mgr` para notificação de dispositivos USB. Protocolo
  VMF documentado em `mods/re-notes/vmf-wire-protocol.md`.

### Gerenciamento de áudio
- **[Adaptar]** Patches de mídia do mods (FLAC/ALAC/AAC/OGG/WAV via ffmpeg; `--no-pause-mute`)
  são no HMI/pipeline de mídia 5532 → rebasear pro 5516. `AUDIO_CM_BUILD_SOURCE_CONNECT_*` é o
  handshake HMI↔VIP (visto no emulador).

### Drivers USB / Bluetooth / Wi-Fi
- **[HW]** CarPlay sem fio exige o dongle **RTL8821CU** (Wi-Fi 5 GHz + BT). redux traz firmware
  BT do dongle (`src/rtk-btfw`) e o gate de enumeração USB. BT interno é C210 (já no seu).
- **[Adaptar]** Módulos de kernel do dongle: o kernel do seu 5516 é `3.0.35-5.1.10`, mesma
  geração do 5614; módulos compilados contra esse kernel tendem a casar, **a confirmar** por
  `vermagic`/`symvers` (redux tem `tools/symvers`).

### Comunicação CAN / dados do veículo
- **[Direto, read-only]** `opt/vgw` traduz CAN↔VMF via SPI para um gateway **78K0** (Renesas
  8-bit). Registra 3 grupos VMF (143, 141, 124); tabela de 36 entradas carro→unidade em
  `power-state-messages.md`. Um app homebrew (`vmfspy`) **só escuta** o VMF — não envia nada ao
  CAN. **Sinais confirmados**: hora, temperatura externa, marcha-ré, mais a tabela do gateway.
  Consumo/óleo/turbo/arrefecimento **não** estão confirmados como disponíveis nesta central; o
  painel Veículo deve marcar esses como simulados até prova no emulador/`vmfspy`.

### Inicialização dos apps / boot
- **[Adaptar]** Startscreen fica **dentro** do pacote (`opt/gresfiles/Startscreens_*`, .raw
  800×480) — gravável no .tar. O logo de boot do kernel fica em `mtd5`, **fora** do pacote.
  O seu 5516 teve os startscreens removidos no repack; dá pra reintroduzir um Startscreen
  próprio ("BEM-VINDO DE VOLTA, DEMO 01!") como .raw 800×480 — **gerador experimental**, nunca
  gravado sem backup/recuperação validados.

### Formato dos recursos gráficos
- **[Direto]** Texturas OVG do HMI (mesmo formato/dimensão) são trocáveis in-place no .tar;
  Startscreen é .raw 800×480. Ferramentas de leitura em `mods/tools` e no rcd330-fw.

### Estrutura dos pacotes de atualização
- **[Direto]** .tar GNU; membros, links e diretórios mapeados nos relatórios. O patcher do
  mods e o builder do redux mostram como montar um .tar instalável a partir do **seu próprio**
  pacote. Visteon Studio só gera pacote experimental após compat+recuperação validadas.

### Backup e recuperação
- **[Direto, documentar]** `redux/docs/recovery.md` e `clean-restart.md` descrevem recuperação.
  Pré-requisito obrigatório antes de qualquer gravação futura.

## 5. CarPlay sem fio (seção 3) — veredito

- **Viável por binário**: HMI do 5516 == 5614 ROW, então o lado-HMI do redux encaixa.
- **Depende de HW**: dongle RTL8821CU.
- **Risco de linha de SW**: o `redux` produz um **pacote 5614 completo** (`…5614_VW_PQ_ROW_WCPFULL.tar`),
  não um patch de 5516. Instalá-lo troca sua central para componentes 5614 (kernel/VIP 5614 →
  VIP `5161`, diferente do seu). Para **preservar o 5516**, o caminho é portar só o userspace
  WCP (`wcpd`/`wcpui`/`wcp-*`) + o firmware do dongle + o gate de enumeração sobre uma base
  5516 — trabalho real, exige o `.tar` 5516 local. **Não** instalar o WCPFULL do redux como está.
- Siri/áudio/microfone/comandos do volante: tratados pelo stack CarPlay do dongle+HMI; a
  confirmar no emulador antes de qualquer teste físico.

## 6. Emulador real (seção 7) — veredito

- **Emulação real** = rodar os binários reais do firmware em **QEMU**: `qemu-system-arm`
  (i.MX6 + rootfs + `opt/hmi`) e, opcional, `qemu-system-rh850` rodando o `vipImage.bin` real
  (ponte por socket unix). Mídia e tuner funcionam nesse harness (`mods/re-notes/emulator-harness.md`,
  `redux/emulator/`). Toque/tecla/screenshot via `emulator/tools/`.
- **Simulação visual** = o SwiftUI atual do Visteon Studio (mock de telas). Não executa
  firmware.
- No MacBook Apple Silicon: faltam `qemu-system-arm`/`qemu-system-rh850` e o fork `rcd330-fw`
  (submódulo `qemu-rcd330`). Caminho: clonar `rcd330-fw`, compilar o QEMU do fork, rodar o
  **seu** 5516 extraído. Visteon Studio pode orquestrar esse QEMU (iniciar, injetar toque, ler
  framebuffer) — aí vira emulador real, não simulação.

## 7. Novas possibilidades (seção 6) — classificação

| Possibilidade | Classe | Base |
|---|---|---|
| Tuner NA / band plan | Compat. comprovada | VIP `6ab4` idêntico |
| Leitor de dados do veículo (VMF, read-only) | Compat. comprovada | `vmfspy`, grupos 143/141/124 |
| Codecs de mídia (FLAC/ALAC/AAC/OGG/WAV) | Adaptação viável | patch HMI 5532 → rebase 5516 |
| Album art na página de mídia | Adaptação viável | patch HMI 5532 → rebase 5516 |
| Homebrew Launcher (apps próprios) | Adaptação viável | precisa habilitar no HMI 5516 |
| Visualizador de imagens / navegador USB-SD / system info | Adaptação viável | apps homebrew |
| CarPlay sem fio | Adaptação viável + HW | HMI 5614==5516 + RTL8821CU |
| Android Auto sem fio | Experimental | `android-auto-carplay.md`, não comprovado |
| RetroArch / DOOM / gamepad 8BitDo | Experimental + HW | apps homebrew, libretro |
| USB-ethernet remote shell | Experimental | `usb-ethernet-remote-shell.md` |
| Startscreen próprio ("BEM-VINDO DE VOLTA, DEMO 01!") | Adaptação viável | .raw 800×480 no pacote |
| Instalar qualquer coisa do redux 5614 como está | Incompatível (troca a linha de SW) | preservar 5516 |

## 8. Segurança e preservação (seção 9)

- Todo desenvolvimento offline, em cópias. **Nada gravado na central.**
- Não remover verificações de compatibilidade, não tocar antifurto/módulos de segurança do
  veículo.
- **Não presumir** que algo de 5532/5614 roda no 5516: o `opt/hmi` difere entre 5516 e 5532;
  só o VIP e o HMI-vs-5614 são idênticos (acima). Validar hash antes de qualquer patch.
- Gravação futura só com backup + procedimento de recuperação validado (seguir
  `redux/docs/recovery.md`).

## 9. Lacunas a fechar

- Obter/extrair o **`.tar` 5516 local** (hash `70c1001f…`) para extrair o `opt/hmi` `8a26` real
  e confirmar por diff binário contra o `opt/hmi` do 5614 ROW (redux).
- Instalar `qemu-system-arm`/`qemu-system-rh850` + fork `rcd330-fw` para emulação real.
- Confirmar `vermagic`/`symvers` do kernel 5516 para módulos do dongle.
- Medir no emulador quais sinais de veículo o PQ realmente entrega (tabela do gateway).

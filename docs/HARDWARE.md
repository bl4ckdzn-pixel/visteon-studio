# Hardware da MIB2 STD+ PQ — FCC 2AA98-9178 (fotos internas lidas)

Pesquisa de documentação pública. Nenhuma gravação ou modificação física. As
fotos internas do FCC (doc 3444307, Applicant **Visteon Electronics Germany**,
"Internal Photos_VW MIB2 Radio Std PQ", 2017) foram abertas e lidas. Os chips
abaixo foram **lidos nas fotos da placa Visteon**, não medidos na sua unidade.
A sua 6RF035187C HW557 pode ter revisão diferente — não presumir idêntica.

## CONFIRMADO nas fotos do FCC (placa Visteon PWB22697)

| Item | Leitura | Como |
|---|---|---|
| **SoC principal** | **NXP/Freescale i.MX6** (logo swirl Freescale + marcação "MCIMX6…") | BGA central, foto ampliada |
| **RAM** | **Nanya** SDRAM (DDR3), BGA ao lado do SoC | logo "nanYa" legível |
| **Placa** | **PWB22697** (marcação `VPHVLF-1.4A608-FG`; etiqueta `VW-EC AE1006#1`) | silkscreen |
| **Barramento** | silk **CAN1 / CAN2**, região **AMP** | silkscreen |
| **Tela** | AUO **C065VVN01.4** (6,5"), etiqueta S566 | foto do display |
| **Placa frontal** | **conector USB tipo-A**, jack aux 3,5 mm, 2 encoders rotativos | foto frontal |
| **Controlador USB** | integrado ao i.MX6 (sem controlador USB externo visível) | — |
| QFP grande (~100 pinos) | provável MCU de rádio/tuner — logo/part **não lido com certeza** | canto inf-esq |
| **Armazenamento** | **eMMC** (ver "Armazenamento" abaixo) — o BGA não foi isolado nas fotos, mas documentação de RE da plataforma Visteon iMX6 mostra `/dev/mmcblk2` (eMMC via uSDHC) | — |
| **Interfaces de manutenção** | **nenhuma rotulada** (JTAG/UART não marcados). Há test points, sem rótulo | — |
| **Conectores** | FFC/flex (tela, touch) no topo; headers placa-a-placa; conector grande da chicote (quadlock) no canto; USB/aux na frente | — |

Metadados FCC confirmados: FCC ID 2AA98-9178, Applicant Visteon Electronics
Germany GmbH, doc 3444307 SHA-256 `d76cb612a4174cc17f90b2f2ac37a7d062bc594984c160d706b6fb319f6c0e60`, 5 páginas,
concessão 2017-07-04. Esquemáticos (`PWB22696` e outros) **confidenciais**. Note
que a placa fotografada é **PWB22697**, não `PWB22696` do esquemático — pode ser
revisão diferente.

## O que isso corrige

- **A Visteon usa i.MX6, NÃO TI Jacinto.** A ideia anterior de "genuína = Jacinto
  5e + QNX" veio do projeto Hackaday 203094, que é de unidade **Technisat/Preh**
  (ele diz que o sistema MIB foi "developed by Technisat/Preh", não nomeia
  fabricante e não cita Visteon; seus chips são sem atribuição). **Descartado para
  a Visteon.**
- O i.MX6 coloca a sua Visteon na **mesma família de SoC** dos clones RCD330/340
  (dmaniaa/b00k), que também são i.MX6. Isso aumenta a chance de os formatos deles
  terem parentesco — mas **não prova** que a sua aceite os mods nem o atualizador
  `.tar` (os binários e endereços daqueles mods são de outra placa/SW).

## Armazenamento (chip de firmware)

Fonte: write-up de RE "Visteon Firmware Repacking" (gorgias.me, 2018), sobre a
**plataforma Visteon iMX6**. Ele mostra:

- O sistema fica em **eMMC**: dispositivo **`/dev/mmcblk2`** (partição de sistema
  `/dev/mmcblk2p2`), bloco **uSDHC** do i.MX6 (`2198000.usdhc`, `mmc2`). Isso é
  eMMC, não NAND bruta nem só SPI.
- Partição de sistema formatada **ext3** (`mkfs.ext3 /dev/mmcblk2p2`).
- Existe uma série ligada "Raw NAND File Recovery" — ou seja, **algumas** unidades
  Visteon têm NAND; esta tem eMMC.

Nas fotos do FCC o **BGA do eMMC não foi isolado** (resolução; pode estar no verso
ou sob blindagem). Mas o tipo de armazenamento (**eMMC `mmcblk2`**) está
documentado para a plataforma Visteon iMX6. O backup completo é lendo esse eMMC.

## OS: forte evidência de Linux (não confirmado só para a 187C)

O mesmo write-up da Visteon iMX6 mostra userland **Linux**, não QNX:

- `./etc/init.d/rcS`, bootloader **U-Boot** (`boot_config`), partições **ext3**,
  binário **ARM LE ELF**, ISO com `System id: LINUX`.
- Frase do artigo: *"On Visteon's iMX6 platform, a specific 'recovery partition'
  handles system upgrades."* QNX **não** é citado em lugar nenhum.

Isso é **forte evidência de que a Visteon iMX6 roda Linux**, não QNX. Ressalva: o
artigo não dá part number, então não está provado **especificamente** para a sua
6RF035187C — mas, somado ao i.MX6 das fotos, Linux é agora a hipótese dominante e
QNX ficou improvável. Confirmação final só lendo o software da sua placa.

## MIB2 STD PQ tem vários fornecedores

Technisat/Preh, Delphi, Harman e **Visteon** fazem MIB2 STD PQ, com hardware
diferente. O toolbox olli991 serve só a Technisat/Preh (incompatível com Delphi/
Harman). Então ferramentas/menus de uma marca **não valem** automaticamente para a
Visteon.

## Atualização e recuperação Visteon via USB/SD (documentado)

Fonte: mesmo write-up Visteon iMX6. Fluxo do atualizador de fábrica:

- A central lê um **`upgrade-ring.iso`** de uma mídia USB/SD montada
  (`/tmp/mnt/..._0/upgrade-ring.iso`).
- Pacote organizado em **três diretórios: `APP` / `SOC` / `MCU`** (APP = mapas/voz;
  SOC = sistema do core board; MCU = firmware do MCU e do painel) + `version.txt`
  para validar versão.
- **Sem verificação de assinatura criptográfica** — o ISO só carrega um **MD5**
  (checa corrupção, não origem).
- Recuperação/atualização usa uma **partição de recuperação** + variável do U-Boot
  **`boot_config`**: grava `2` para o U-Boot subir a partição 2, reinicia no
  ambiente de recovery, formata/monta `mmcblk2p2` e extrai `rootfs.tar` do ISO.

Implicações:
- Existe, sim, um **caminho oficial de recuperação por USB/SD** (ISO), mas ele
  **grava** na eMMC (formata a partição de sistema) — não é read-only.
- Como o ISO é **sem assinatura**, é tecnicamente moldável — mas mexer nisso é
  gravação de firmware na central, **fora do permitido** até ter recuperação
  validada.

## Compatibilidade com os projetos RCD330/340 (não presumir pelo CPU)

Mesmo SoC (i.MX6) e provável mesmo OS (Linux) **não** significam formato igual:

| | **Visteon (gorgias)** | **RCD330/340 (dmaniaa/b00k)** |
|---|---|---|
| Mídia de update | `upgrade-ring.iso` (ISO9660) | `.tar` plano |
| Mecanismo | partição de recovery + U-Boot `boot_config` | `opt/sysupdate` + `flag.ini` |
| Pacote | dirs `APP`/`SOC`/`MCU` + `version.txt` | `config.txt` + `opt/stdplus.ini` + `script/` |
| Assinatura | não (só MD5) | não |
| Armazenamento | eMMC `mmcblk2` (ext3) | NAND/UBIFS (mtd) |

São **mecanismos de atualização diferentes**. O `.tar` dos mods RCD330/340 **não**
corresponde ao fluxo ISO/recovery da Visteon. **Não presumir compatibilidade pelo
processador.** Nenhuma fonte liga os mods RCD330/340 à Visteon genuína.

## Extração do firmware SEM desmontagem e SEM gravação

Nenhum método confirmado para a Visteon. O que existe nas fontes:

- O método do gorgias **não é limpo**: para ler/repacar ele obteve um **shell root
  na central** (exploração/reverse shell) e depois mexeu em `boot_config` — ou
  seja, exige execução de código no aparelho e grava. Não serve como dump
  read-only sem desmontar.

- **Menu de Engenharia "Green Menu" + Dump menu → SD/USB** (toolbox olli991, só
  **Technisat/Preh**): dump de arquivos para SD, sem abrir nem cabo serial; dump
  completo do eMMC pede exFAT/NTFS com ~7,3 GB livres. **Porém** habilitar o menu
  exige mudar adaptação (bloco 5F) = **gravação de codificação** → viola "não
  gravar". E é de outro fornecedor; não confirmado para Visteon.
- i.MX6 tem **Serial Download Mode** (BootROM USB-OTG), mas (a) serve para
  carregar, não dumpar; (b) entrar costuma exigir strap/botão interno = abrir a
  unidade. Não é leitura sem desmontagem.

Conclusão: **não há, nas fontes públicas, método read-only, sem desmontagem e sem
gravação, confirmado para a 6RF035187C.** Falta saber o OS e se há menu de dump na
versão Visteon.

## Backup em bancada (com desmontagem — fora do pedido atual)

Guia eMMC (Scribd, só resumo): abrir a central e ler o chip de memória com leitor
SD nos pinos → `.IMG`. Backup completo da família é **lendo o chip**. Como o
NAND/eMMC não foi localizado nas fotos, o encapsulamento e a posição na sua placa
ainda precisam ser vistos. Remover BGA é destrutivo; só com equipamento e prática.

## Comparação com a sua 6RF035187C HW557 (sem presumir igual)

- **Fabricante bate** (Visteon). SoC **i.MX6**, RAM **Nanya DDR3**, placa
  **PWB22697** são da unidade fotografada (Visteon **Alemanha**, 2017). A sua é
  **Brasil**, **6RF035187C**, HW **557** — família igual, revisão a confirmar.
- `HW557` e `187C` **não aparecem cruzados** com nenhum PWB em fonte pública. Não
  dá para afirmar que a sua placa é PWB22697 nem que os mesmos chips/rev estão nela.
- A tela 6,5" bate (AUO C065VVN01.4 é 6,5").

## O que ainda falta obter da SUA central

1. Abrir e **ler os marcadores dos chips da sua placa** (confirmar i.MX6, variante,
   RAM, e **localizar o NAND/eMMC**).
2. Número/revisão da **sua** placa (é PWB22697? outra?).
3. **OS real** (Linux vs QNX vs outro) — definidor do método.
4. Se a sua unidade tem **menu de engenharia/dump** e se aceita dump para SD.
5. Localizar **test points / UART / JTAG** na sua placa.

## Equipamentos para backup em bancada (se for por o chip)

- Estação de **ar quente/retrabalho BGA** (remover/reinstalar eMMC/NAND) ou
  adaptador in-circuit.
- **Leitor eMMC/NAND** (socket→USB, leitor SD nos pinos, ou programador tipo
  RT809H/Easy-JTAG).
- Estação de **solda**, fluxo, **microscópio/lupa**, estêncil de reball (BGA).
- **Fonte de bancada** regulável; **USB-TTL 3,3 V** para UART, se houver test points.
- Antiestática.

Avisos: remover o chip de memória é destrutivo e pode brickar a central se o
reball/ressolda falhar. Nada disso antes de confirmar o SoC/OS da sua placa, achar
o chip de memória e ter recuperação validada.

## Limitações

- Chips lidos de **fotos** (resolução limitada): i.MX6 e Nanya confirmados pelo
  logo + padrão de marcação; a **variante exata** do i.MX6 e os **part numbers
  completos** não foram 100% legíveis. NAND/eMMC não localizado.
- As fotos são da placa **PWB22697 Visteon Alemanha 2017**; a sua pode diferir.

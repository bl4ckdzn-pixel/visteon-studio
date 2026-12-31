# Plano — levar a UI23 (arm23-display / jetta23) à central física

Status em dez/2026. A UI23 "exata" (Passat B8) já roda sobre o firmware **5532**
no emulador QEMU (variante `5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar`,
platform=1 PQ), incluindo a troca de cor do menu. Este documento lista o que
falta para que a **central real do Gabriel** (Visteon MIB2 STD+ PQ, 6RF035187C,
HW 557) possa receber esse visual com segurança.

Nenhuma etapa abaixo grava na central. É o roteiro de pré-requisitos; a
instalação só acontece depois que todos forem cumpridos e validados.

## Decisão do dono (dez/2026): central já na 5532

O Gabriel **atualizou a própria central para a 5532**. Logo a versão instalada na
unidade = a versão de todo o desenvolvimento. A antiga incerteza 5516 vs 5532
deixa de existir: não há mais risco de incompatibilidade de versão. A 5516 está
descartada.

## Trava de instalação (reformulada)

Não depende mais de "obter a 5516". Depende de **backup íntegro da própria
central do Gabriel + procedimento de recuperação validado** antes de qualquer
escrita. Enquanto isso não existir, instalação física fica bloqueada.

## Lacunas conhecidas (do relatório de engenharia reversa)

- O rótulo "5516" é só string de coding (`CUSTM_PQ`/`CUSTM_MQB`); a string `5516`
  não aparece em nenhum programa. Isso quer dizer que a versão instalada precisa
  ser confirmada pelo **conteúdo dos binários**, não pelo número exibido.
- O repack comunitário `std_plus_pss-6.5inch_5516_pq.tar` é de 2017 (geração
  anterior à 5532). Layout de partição, offsets de `opt/hmi` e assinaturas podem
  divergir da 5532. Não serve como fonte confiável sem verificação de hash.

## Etapas (ordem obrigatória)

1. **Obter a 5516 real da própria central** (backup completo, offline), não um
   repack de terceiros. Sem isto nada avança.
2. **Verificar hashes** de cada binário da 5516 obtida e registrar um inventário
   (como já é feito p/ a 5532 em `tools/verify_jetta_5532.py`). Comparar o
   layout com o da 5532: partições, `opt/hmi`, `opt/vstudio`, init, assinaturas.
3. **Matriz de compatibilidade 5516 × arm23-display**: confirmar que o
   `arm23-display`/`jetta23` compilado depende apenas de libs e ABIs presentes na
   5516 (libvmf_client, toolchain, símbolos). Hoje ele é linkado contra o stage
   da 5532 — reavaliar contra a 5516.
4. **Resolver o problema do serviço**: `jetta23` substitui `opt/hmi` e **não**
   sobe `vmf`/`pwr_agent`. Numa central real isso brica rádio/telefone/CAN/
   App-Connect (reboot loop). Para instalação real, a UI23 precisa rodar **junto**
   do hmi OEM (como o companion `jetta23-vmf` faz), ou subir vmf/pwr_agent por
   conta própria. Decidir a arquitetura antes de qualquer pacote.
5. **Emular a 5516** (não a 5532): montar a 5516 real no QEMU e repetir os testes
   de menu/toque/boot/HMI que hoje passam na 5532. Só então o comportamento é
   "comprovado na 5516".
6. **Procedimento de recuperação validado**: backup íntegro + método de restore
   testado no emulador (e, idealmente, via rota de recovery da própria central)
   ANTES de qualquer escrita. Sem recuperação validada, não instalar.
7. **Gerador de pacote 5516**: só depois de 1–6, produzir um pacote específico da
   5516 com os hashes corretos. Nunca reusar o pacote da 5532.
8. **Instalação**: etapa final, manual, com backup + recovery à mão. Fora de
   escopo até 1–7 estarem completos e verdes.

## O que já está pronto e reaproveitável

- Render da UI23 (arte B8 em `emulator/b8-lab/ui23/arm.raw`, código
  `tools/b8/*.h` e `tools/jetta_live/*`) — provado em QEMU/5532.
- Companion `jetta23-vmf` (roda junto do hmi OEM, read-only, preserva
  vmf/pwr_agent) — bench QEMU passou. É o caminho mais seguro para central real,
  porque não substitui o hmi.
- Harness de boot/captura QEMU (`emulator/rcd330-fw/tools/run_rcd330.sh`,
  `tools/emu_ctl.py`), verificação de hash (`tools/verify_jetta_5532.py`).

## Decisão pendente para o Gabriel

Conseguir um **backup real da 5516 da própria central** é o gargalo. Sem ele, as
etapas 2–8 não podem ser validadas e a instalação segue bloqueada. Definir como/
se esse backup será obtido é o próximo passo humano.

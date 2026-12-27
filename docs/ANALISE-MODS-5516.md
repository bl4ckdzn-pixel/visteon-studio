# Análise profunda dos mods 5516 (repo b00k23101983-cloud/r340g-sw5516-ops-rvc-mod)

Análise estática offline. Nada foi executado, nenhum pacote foi gerado, nada foi
gravado na central. Os binários do repositório **não** foram rodados. O extrator
de PIN SAFE (`safe_code_tool/`) **não** foi lido nem usado.

SHA-256 dos arquivos analisados:

| Arquivo | SHA-256 |
|---|---|
| `std_plus_pss-6.5inch_backup5516.tar` | `808d208ca5a28def44bb3ce6aaf3fa90ebed848eee1a3e2931bdde1c4679ad6b` (MD5 `028d114fcf15d5cf98d9bb364e5b2a05`) |

## Objetivo: existe backup COMPLETO por pendrive da minha 6RF035187C/HW557/SW5516?

**Não.** O pacote de backup do repositório copia só a camada de aplicativos e as
codificações, não uma imagem bruta da NAND. E ele roda pelo atualizador OEM, que
grava na memória interna para funcionar. Detalhes abaixo.

## ops_dual.c — o que é, e o que toca

É a **biblioteca do mod** (overlay de câmera de ré + parktronic no HMI), não uma
ferramenta de backup. 63 KB de hooks EGL/GLES sobre `/opt/hmi`.

Alvos de escrita (únicos no arquivo):

- `/tmp/ops_dual.log`
- `/pss1/ops_live.log`, `/pss1/ops_prev.log` (máx. 4096 B por sessão)
- `/pss1/ops_collapsed`, `/pss1/ops_boot_try` (estado)

**Não há** `/dev/mtd`, `nanddump`, `dd`, `flash`, `mount` de partição nem dump de
firmware. A lib só escreve log/estado em `/pss1` e `/tmp`. Ela **não** faz backup.

## build_dual_tar.py — o atualizador e o formato do pacote

Monta um `.tar` plano, sem assinatura, que o `opt/sysupdate` OEM aceita. Estrutura:
`config.txt` + `opt/stdplus.ini` + `script/before_app_update.sh` (+ payload).

Truque de compatibilidade: embute `AP_VER=7.5.0.9` e `CUSTM_PQ=5532` para o
atualizador aceitar o pacote como "mais novo", com todas as flags de flash em 0
(`kernel_update:0`, `bootloader_update:0`, `vip_update:0`, `bt_update:0`,
`middleware_update:1`). A ação real fica no script `before_app_update.sh`.

Instalação do mod (resumo do script embutido):
1. `mount -o remount,rw /` — **remonta a raiz como gravável** (escrita interna).
2. Faz backup de `/opt/hmi` → `/opt/orig/hmi`, **travado por MD5**:
   `ORIG_HMI_MD5_5516 = "9e28b9d04312f21f7cddd8539aefdf9d"`. Se o `/opt/hmi` da
   central não bater com esse MD5: `ERROR: /opt/orig/hmi MD5 (...) != SW 5516 (...)!
   Aborting safely.`
3. Copia `libops_overlay.so` para `/opt/lib/`.
4. Substitui `/opt/hmi` por um wrapper `/bin/sh`.

O desinstalador (`releases/3_uninstall_ops`) restaura `/opt/hmi` de `/opt/orig/hmi`.

## Arquitetura do sistema

- **CPU/ABI do alvo:** ARMv5TE, soft-float, glibc 2.13 (README). É a ABI de menor
  denominador comum, compilada com Zig 0.16.0 sem VFP, para rodar em qualquer MIB2
  PQ. Casa com o Linux 3.0.35 / i.MX6 que a documentação dmaniaa levanta (código
  ARMv5 soft-float roda no Cortex-A9).
- **Memória interna:** NAND em partições MTD. O `/opt` (rootfs UBIFS) é montado
  read-only e remontado rw só durante a atualização. `/pss1` e `/pss2` guardam
  codificações e estado. `/dev/mtd5` é a partição "logo" (800×480), com dois slots:
  `0x00000000` (image1) e `0x00300000` (image2), `SLOT_SIZE 0x300000` — confirmado
  em `flash_logo.c`.
- **Único escritor direto de MTD no repo:** `flash_logo.c` grava `/dev/mtd5`
  (logo). Salva a logo original na USB antes. É opt-in e **não** faz parte do
  backup. Não foi executado.

## Formato dos pacotes de atualização

`.tar` plano **sem assinatura** (PQ), aceito pelo `opt/sysupdate` via
`SETUP → Informação do Sistema → Atualizar Software`. `config.txt` lista flags de
flash e `[file]:[...]` para extrair; `opt/stdplus.ini` carrega `AP_VER` (controle
de versão) e `PACK_TYPE=VW_PQ_PSS`. Builds CR222/HAB são assinados RSA-2048 —
estes mods não são, e não se deve contornar assinatura.

## Métodos documentados de extração/backup

Só um: o pacote `releases/1_backup`. O `before_app_update.sh` dele copia para a USB:

- subconjunto de `/opt` (hmi, sysupdate, camera, config, lib, etc.)
- `/pss1`, `/pss2` (codificações)
- `/etc/rc.d`, `/etc/fstab`
- `/opt/gresfiles` como `gresfiles.tar`
- `sysinfo.txt` (uname, mounts, df, fb), `dmesg.txt`

**É backup só da camada de aplicativos + codificações.** Não há dump de `mtd0`
(U-Boot), `mtd1` (kernel) nem da rootfs UBIFS inteira. Ou seja: **não recupera um
bootloader/kernel/rootfs corrompido.**

## Compatibilidade C × E

- O repo é **estritamente 6RF035187E, SW5516**, `AP_VER=7.4.8.4`. O README diz que
  os endereços dos hooks em `/opt/hmi` são fixos para 5516 e que o mod não serve a
  outras versões (5532, 5518, 5614) nem a Desay/Noname.
- A sua é **6RF035187C** (Visteon Brasil). O `/opt/hmi` dela é quase certamente um
  binário diferente do 187E, com MD5 diferente de `9e28b9d0...`. Então o mod
  **abortaria sozinho** no passo do MD5 — seguro, mas significa **incompatível**.
- O formato do pacote (tar PQ sem assinatura) é portável; os **binários** do mod
  não são.

## Backup sem modificar a memória?

**Não é possível com este método.** Até o pacote "read-only backup" roda pelo
atualizador OEM, que:
- grava `/sysupdate/flag.ini`,
- remonta `/` como rw,
- reinicia a central.

"Read-only" ali quer dizer "não altera os aplicativos", não "zero escrita
interna". Não existe, neste repositório, um caminho que leia a memória sem passar
por essa gravação.

## Recuperação em caso de falha

- O único "recovery" documentado é o **desinstalador do mod** (`releases/3`), que
  reverte `/opt/hmi` a partir de `/opt/orig/hmi`. O README afirma que instalar/
  desinstalar não toca EEPROM/MCU, codificações VCDS, rádio/Bluetooth nem o PIN.
- Isso recupera **o mod**, não um brick. Se o fluxo OEM corromper kernel/rootfs,
  não há imagem completa para restaurar — porque o backup acima não captura essas
  partições. **Não há procedimento de recuperação validado de brick.**

## O que ainda falta obter da MINHA central para confirmar compatibilidade

Nenhum destes é legível por USB ou Bluetooth (já comprovado em `CONEXOES.md`), e
todos exigem ler o sistema de arquivos da central — o que, por este método, só
acontece rodando o atualizador OEM (gravação interna). Daí o impasse:

1. **MD5 do `/opt/hmi`** da sua unidade (para saber se 187C 5516 == 187E 5516).
2. **`AP_VER` e `CUSTM_PQ`** reais do seu `/opt/stdplus.ini`.
3. **Velocidade do CAN** (`VW_PQ_PSS` 100 kbps vs `VW_PQ_PSS_HS` 500 kbps).
4. **Mapa de partições MTD** confirmado na sua central.
5. **PIN SAFE** conhecido (o README exige saber antes de qualquer mod).

## Conclusão

Não existe, hoje, backup completo e read-only da sua central por pendrive. O
método documentado é parcial (sem NAND bruta) e depende de gravação interna via
atualizador OEM. O mod 5516 é de 187E e provavelmente aborta no gate de MD5 da
187C. Sem um dump completo e sem recuperação de brick validada, qualquer gravação
segue reprovada (ver `AUDITORIA-EXTRACAO.md`).

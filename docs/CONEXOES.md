# Conexões com a central Visteon — USB e Bluetooth

Investigação de descoberta e leitura apenas. Nada foi gravado, emparelhado ou
modificado na central. As interfaces abaixo foram identificadas pelas APIs do
próprio macOS (`system_profiler`, `ioreg`, nós `/dev/cu.*`).

## Bluetooth

A central aparece emparelhada e conectada como **"Jetta 211"**.

| Campo | Valor |
|---|---|
| Endereço (MAC) | `48:F0:7B:F5:6A:2C` |
| Tipo | Bluetooth **Classic (BR/EDR)**, "Handsfree" |
| Serviços SDP | HFP, AVRCP, A2DP, ACL (`Services: 0x800019`) |
| BLE / GATT | **Nenhum** — a central não anuncia Low Energy nem serviços GATT |
| Interface serial | `/dev/cu.Jetta211` (RFCOMM/SPP, criado pelo driver `IOUserBluetoothSerialDriver` do macOS) |

A central é só áudio/telefonia Bluetooth Classic. Os perfis são os padrão de
kit automotivo: mãos-livres (HFP), controle de mídia (AVRCP), áudio (A2DP) e, em
alguns builds, catálogo telefônico (PBAP). O módulo é o Visteon/ALPS **C210**,
que confere com o Bluetooth da sua unidade.

Há um **canal RFCOMM (porta serial)** exposto em `/dev/cu.Jetta211`. Ele existe
porque o perfil mãos-livres usa RFCOMM; **não** é uma porta de diagnóstico
documentada. Não enviei nenhum byte a esse canal (só descoberta de serviço).

### Interface de diagnóstico via Bluetooth

Nenhuma encontrada. A central MIB2 PQ não documenta um canal de diagnóstico por
Bluetooth. O diagnóstico de fábrica dessa plataforma é por CAN/UDS (pelo
veículo) e por Exlap/USB (ferramenta de serviço) — não por BT. Os perfis BT
vistos são todos de áudio e telefonia.

## USB

Comparei `system_profiler SPUSBDataType`, `ioreg -p IOUSB` e os nós `/dev/*.usb*`
antes e depois de conectar o cabo USB-A → USB-C entre o MacBook e a central:

| | Antes | Depois |
|---|---|---|
| Dispositivos USB (Product ID) | 0 | 0 |
| `ioreg` IOUSB (diff) | — | sem mudança |
| Serial USB (`cu.usbserial`/`cu.usbmodem`) | nenhum | nenhum |

**Nenhuma interface USB nova apareceu.** O único nó serial que surgiu entre os
snapshots foi `/dev/cu.Jetta211`, que é o RFCOMM do **Bluetooth**, não do USB.

Confirma a hipótese: a central MIB2 é **host USB** (recebe telefones para
CarPlay/Android Auto e pendrive para mídia/atualização). Ligada ao Mac por USB,
ela **não enumera** como dispositivo — o Mac não vê porta serial, armazenamento
nem interface de dados. Logo, não há acesso a arquivos ou à memória interna por
essa via.

## USB × Bluetooth — o que cada via permite

| | **Bluetooth (Jetta 211)** | **USB (a confirmar)** |
|---|---|---|
| Estado | Conectado, verificado agora | Pendente (precisa do cabo) |
| Natureza | Central é periférico BT Classic do Mac | Central provavelmente é host USB |
| Canais | HFP/AVRCP/A2DP + RFCOMM `/dev/cu.Jetta211` | Mídia/atualização por pendrive; CarPlay/AA por telefone |
| Diagnóstico documentado | Nenhum por BT | Exlap/serviço é por USB na ferramenta OEM, não exposto ao Mac comum |
| Útil para este projeto | Leitura de perfis; sem acesso a arquivos/firmware | Caminho real de backup/extração é o pendrive (atualizador OEM), analisado em `AUDITORIA-EXTRACAO.md` |

Conclusão: nem o Bluetooth nem a conexão USB direta ao Mac dão acesso aos
arquivos ou à memória interna da central. O Bluetooth é só áudio/telefonia. O
caminho de backup documentado continua sendo o pendrive lido pelo atualizador
OEM — que grava na memória interna e por isso segue reprovado até validarmos
recuperação (ver `AUDITORIA-EXTRACAO.md` e `DESCOBERTAS.md`).

## Diferença entre a central e o adaptador OBDII

São dois dispositivos Bluetooth distintos e não devem ser confundidos:

| | **Central Visteon** | **Adaptador OBDII (ELM327)** |
|---|---|---|
| Nome BT | "Jetta 211" | "OBDII" |
| Rádio | Bluetooth **Classic** (BR/EDR) | Bluetooth **Low Energy** (BLE) |
| Serviços | HFP, AVRCP, A2DP (áudio/telefonia) | GATT, serviço `FFF0` (serial ELM327) |
| Porta serial | `/dev/cu.Jetta211` (RFCOMM/SPP) | `/dev/cu.OBDII` (`BTTTYName "OBDII"`) |
| Função | Multimídia do carro | Lê o barramento OBD/CAN do motor por UDS |
| Limite conhecido | Sem canal de diagnóstico | Faz UDS, **falha em CAN bruto**; TP 2.0 não funciona (ver `jetta-diag`) |

O adaptador OBDII fala com os **módulos do veículo** (ECU do motor etc.), não com
a central. A central é só mídia. Uma via não substitui a outra.

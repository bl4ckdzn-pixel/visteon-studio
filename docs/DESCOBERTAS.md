# Descobertas técnicas

Fonte principal: [dmaniaa/rcd330-fw](https://github.com/dmaniaa/rcd330-fw), commit `06d3cc3c2b0495786785b3671711dd03a7d850c7` (20/12/2026), licença MIT. A leitura cobriu os guias de arquitetura, empacotamento, recursos gráficos, codificação, painel, IPC, comparações de versões e o DBC do PQ35. O código C++ da interface recriada e o submódulo do QEMU não foram revisados linha a linha.

**Nada aqui foi testado na central 6RF035187C.** Não há cópia do firmware 5516 neste Mac nem no repositório.

Níveis usados: **documentado** (consta da referência), **inferido** (conclusão nossa) e **desconhecido**.

## 1. Sua central e a referência

| Item | Sua central | Referência mais próxima | Situação |
|---|---|---|---|
| Número de peça | 6RF035187C | `6RF035187` aparece nas strings do processador veicular da 5624 PQ | Documentado, sem a letra C |
| Firmware | 5516 | 5515 (`7.4.8.2`, abril de 2017) | 5516 não é citada |
| Hardware | 557 | 555, para a 5515 | 557 não é citado |
| Bluetooth | C210 | C210 | Igual |
| Android Auto | 1.3.0 | GAL 1.3.0 na 5515 | Igual |

É provável que a 5516 seja muito próxima da 5515 (inferido). A 5515 PQ e a 5624 PQ têm 3.434 arquivos idênticos. Um dono de 6RF035187C [relata no Team-BHP](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) que a unidade saiu de fábrica com a 5516.

**Pendência importante:** há dois firmwares PQ, para CAN de 100 kbps (`VW_PQ_PSS`) e de 500 kbps (`VW_PQ_PSS_HS`). O processador veicular é diferente em cada um. O valor da sua central precisa ser lido em `/pss1/stdplus.ini` (`[Upgrade] PACK_TYPE` e `[VIP] CANSPEED`), nunca deduzido.

## 2. Arquitetura (documentada)

- **Processador principal:** NXP i.MX6 Solo/DualLite, Cortex-A9, 512 MB de RAM, 256 MB de NAND.
- **Sistema:** Linux 3.0.35, sistema de arquivos UBIFS.
- **Processador veicular:** Renesas RH850/F1L. Controla CAN, energia, watchdog, sintonizador e amplificador. Conversa com o Linux por SPI.
- **Tela:** 800 × 480, toque Atmel maXTouch.
- **Partições:** `mtd0` bootloader, `mtd1` kernel, `mtd2` sistema, `mtd3` e `mtd4` configurações e cópia, `mtd5` logotipo.

## 3. Interface gráfica (documentada)

O programa é `opt/hmi`. Ele usa Qt 4.7.4 apenas para eventos e um motor próprio (IGDT) sobre OpenGL ES 2.0.

- As imagens ficam em `opt/gresfiles/*_ovg.bin`, sem cabeçalho. Dimensões, formato e tamanho estão em uma tabela dentro de `opt/hmi`.
- O carregador respeita o tamanho gravado na tabela. Por isso, uma imagem nova só dispensa mexer no programa se tiver as mesmas dimensões e não passar do tamanho original (inferido a partir do carregador documentado).
- Posições, cores de texto e navegação estão compiladas em `opt/hmi`.
- A interface recriada do repositório cobre 1.849 de 9.580 funções.

## 4. Dados do veículo sem OBD2

O processador veicular PQ da 5624 recebe estes quadros do CAN de infotainment:

| Dado | Quadro | Até onde chega |
|---|---|---|
| Velocidade e rotação | `0x359`, `0x35B` | Interface (VMF `0xA2:0x00`) |
| Temperatura externa | `0x527` | Interface (VMF `0xA2:0x05`) |
| Temperatura do óleo | `0x555`, byte 7, `valor − 60 °C` | Serviço Exlap (VMF `0xC6:0x00`) |
| Pressão do turbo | `0x555`, byte 4, `valor × 0,02 bar` | Serviço Exlap |
| Consumo médio | `0x629`, `0x62B`, `0x62D` | Serviço Exlap |
| Arrefecimento | `0x35B`, byte 3, `valor × 0,75 − 48 °C` | Processador veicular |

Portanto há um caminho plausível para óleo e turbo sem adaptador e sem alterar outros módulos. Ainda falta provar:

1. que a 5516 encaminha os bytes 4 e 7, já que a referência descreve o encaminhamento sem listar cada propriedade;
2. que o gateway do Jetta 2014 transmite e preenche o `0x555`, pois o DBC é de 2008;
3. se a pressão é absoluta ou relativa.

A tomada OBD2 fica atrás do gateway. Ler por ela não prova o que circula no CAN de infotainment.

## 5. Comunicação, backup e recuperação

- **Atualização por USB/SD:** pacote `.tar`. Nas versões PQ analisadas não há assinatura criptográfica. As versões CR222 são assinadas; o Studio só as lê.
- **Um pacote de atualização não é um backup.** Ele não traz codificação, estado das partições de configuração nem, em geral, o logotipo.
- **Console serial:** UART4, em conector de 18 pinos não montado. Exige abrir a central.
- **Boot por USB:** um autor constatou que, na unidade 187A dele, os eFuses bloqueiam o boot alternativo do i.MX6. Se valer para a sua, uma falha no bootloader exigiria regravar a NAND por hardware.
- **Recuperação:** o wiki do r/RCD_330 lista guias, mas eles não estão no repositório e não foram validados.

Conclusão: **não existe hoje procedimento de recuperação validado para a sua central.** A tela Recuperação lista as sete etapas necessárias.

## 6. CarPlay sem fio

- O CarPlay sem fio usa Bluetooth para iniciar e Wi-Fi para transmitir.
- A lista documentada de componentes tem só o módulo Bluetooth ALPS C210, ligado por UART. Nenhum Wi-Fi foi encontrado.
- A pilha CarPlay documentada opera por USB (`iap2d`, `usbroleswitch`, módulo `g_iap_ncm_audio`).

**Conclusão: sem evidência de viabilidade nativa.** Confirmar exige ver a placa. Mesmo com um Wi-Fi USB, faltariam driver para o kernel 3.0.35 e suporte na pilha certificada da Apple. A opção realista é um adaptador externo que recebe o CarPlay sem fio e se apresenta à central como iPhone com cabo. Um vendedor afirma que a 5624 melhora a conexão desses adaptadores; é alegação comercial, não verificada.

## 7. O que é possível

| Mudança | Avaliação |
|---|---|
| Trocar imagens e ícones | Viável, com mesmas dimensões e tamanho limitado |
| Trocar logotipo de inicialização | Viável; falta documentar o cabeçalho de 4 bytes |
| Mudar cores de texto e posições | Condicional: exige alterar `opt/hmi` |
| Telas novas, temas dinâmicos, animações | Condicional: exige interface recriada completa |
| Óleo, turbo e consumo na tela | Condicional: provas da seção 4 e interface alterada |
| CarPlay sem fio nativo | Sem evidência |

## 7.1 Busca pelo firmware 5516 (26/12/2026)

Procurei o `std_plus_pss-6.5inch_5516_pq.tar` nos acervos pedidos. Resultado:

- **Nenhuma fonte autorizada publica o firmware original 5516 da sua central.** O Reddit (r/RCD_330/wiki) bloqueou o acesso automatizado; o repositório dmaniaa não traz imagens de firmware; o 4PDA é um fórum fechado.
- Achei um repositório de **mods** que mira exatamente a SW 5516: [b00k23101983-cloud/r340g-sw5516-ops-rvc-mod](https://github.com/b00k23101983-cloud/r340g-sw5516-ops-rvc-mod). Ele é para o part number **6RF035187E**, não o seu **C**, e exige `AP_VER=7.4.8.4`. Traz pacotes de mod (câmera, logo, backup), não o firmware de fábrica. A origem dos binários não é declarada. Inclui um extrator de PIN SAFE, que **não** foi usado nem baixado.
- Os MD5 que esse repositório cita (ex.: backup `028d114fcf15d5cf98d9bb364e5b2a05`) são de pacotes de mod, não do firmware original, e não foram verificados.

Portanto, **nada foi baixado nem analisado como firmware real.** A análise segue com pacotes sintéticos até você obter um `.tar` legítimo. Quando houver um, a ferramenta de extração registra o SHA-256 do pacote e de cada arquivo.

## 8. Próximas provas, sem gravar nada

1. Obter legitimamente o pacote 5516 ou 5515 PQ e importá-lo no Studio.
2. Conferir se a varredura de texturas encontra cerca de 2.800 arquivos e decodifica todos.
3. Rodar o pacote original no emulador QEMU do repositório, que funciona em macOS.
4. No emulador, injetar o quadro `0x555` e observar a mensagem VMF `0xC6:0x00`. Isso responde à pendência 1 sem tocar no carro.

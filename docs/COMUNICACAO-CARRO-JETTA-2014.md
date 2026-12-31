# Comunicação da central com o Jetta 2014 (31/12/2026)

Pesquisa para os itens que a UI23 mostrava sem dados ou bloqueados. Cada conclusão indica a origem:

- **Lido no binário:** executáveis do firmware 5532 PQ local (`hmi`, `exlap`, `connect_mgr`).
- **Fonte pública:** documentação, código ou fórum, com link no fim.
- **Não verificado:** falta ensaio com o carro ou com a central 5516.

Nada foi medido no veículo nem na central física. Nenhum arquivo de terceiros foi executado.

## Chicote e redes

- A central conversa com o carro pelo CAN de infotainment. Um microcontrolador próprio (VIP) recebe os quadros e repassa ao Linux só uma seleção, pelo barramento interno VMF. A interface nunca vê o CAN inteiro.
- Em carros PQ35, relatos públicos indicam no gateway J533 o CAN-H de infotainment no pino 20 e o CAN-L no pino 10. No Jetta de equipamento simples, o gateway pode estar dentro do BCM (J519). **Não verificado neste carro:** confirme no esquema elétrico do chassi antes de tocar em qualquer fio.
- O diagnóstico do rádio usa 0x773/0x7DD (módulo 5F) em ISO-TP. Módulos PQ antigos usam TP 2.0. O adaptador OBD BLE do proprietário lê o motor por UDS, mas não faz TP 2.0 nem CAN bruto.

## O que o VIP PQ entrega ao HMI (grupo VMF C6)

Lido em `exlap`, na tabela a partir de 0x2c8c4. A faixa enviada pela versão PQ é 0x2AA a 0x2EA, 0x2FC, 0x2FD e 0x303.

| Identificador | Dado |
|---|---|
| 2AC, 2AD | Setas |
| 2B6 | Kickdown |
| 2B7, 2FB, 2B9 | Marcha atual e recomendada |
| 2BB, 2BC | Velocidade |
| 2C0 | Rotação |
| 2C1, 2C2 | Freio pisado |
| 2C3, 2C4 | Embreagem |
| 2CA, 2CC | Consumo e unidade (já usados) |
| 2DB | Temperatura do óleo (já usada) |
| 2FA | Portas e travas |

A presença na tabela não garante que este Jetta envie o dado.

## Turbo, potência e torque

Os identificadores existem, mas ficam fora da faixa PQ: turbo absoluto 0x28C, turbo relativo 0x28D, potência 0x29F, torque 0x2A0, tensão 0x272, óleo do câmbio 0x27B, pressão de freio 0x27A.

O valor de turbo está no CAN: quadro 0x555 (`mMotor7`), byte 4, 0,02 bar por passo. O ensaio em QEMU registrado em [TELEMETRIA-5532.md](TELEMETRIA-5532.md) alterou esse byte e nenhum evento chegou ao HMI. O mesmo quadro entregou a temperatura do óleo.

**Conclusão:** nenhum ajuste de software no HMI obtém esses três dados. A leitura precisa de uma fonte externa.

Alterar o firmware do VIP para repassar o quadro foi descartado: ele também participa do antifurto e da rede do carro, e um erro ali pode inutilizar a central.

A fonte criada é a [ponte](../tools/jetta_bridge/README.md), um ESP32-S3 ligado à USB da central. O kernel da 5532 não tem driver serial USB nem `hidraw`, mas monta `usbfs` em `/proc/bus/usb`. Por isso a ponte é um dispositivo USB próprio, lido por `ui23_carlink.h`.

### Modo normal: escuta do CAN de tração, sem OBD

A ponte fica em paralelo com o par do CAN de tração (500 kbit/s) e só escuta. O controlador opera em `LISTEN_ONLY` e o fio de transmissão não é ligado. Os quadros abaixo vêm do `vw_pq.dbc` do opendbc. A lista de v-ivanyshyn, feita em um PQ46, concorda com torque, rotação e turbo.

| Quadro | Bytes | Dado |
|---|---|---|
| 0x280 `Motor_1` | 1 | Torque indicado, 0,39 % do máximo |
| 0x280 `Motor_1` | 2 e 3 | Rotação, 0,25 rpm |
| 0x280 `Motor_1` | 6 | Perda mecânica, 0,39 % do máximo |
| 0x480 `Motor_5` | 0, página 0 | Torque máximo, 10 Nm por passo |
| 0x588 `Motor_7` | 4 | Pressão do coletor, 0,01 bar absoluto |
| 0x440 `Getriebe_1` | 6, bit 7 | Falha registrada no câmbio |
| 0x1A0 `Bremse_1` | 1, bits 0 e 2 | Luz do ABS e luz do freio |

- **Torque:** (indicado − perda) × máximo. É o modelo da própria ECU, não uma medida em dinamômetro. **Potência:** torque × rotação. Os dois aparecem sem "est.".
- **Turbo:** pressão do coletor menos a atmosférica. A atmosférica é aprendida com a ignição ligada e o motor parado por 5 s, e fica guardada na ponte. Até lá o turbo mostra `--`.
- **Câmbio e freios:** só avisos. "Sem aviso" fica branco, porque uma luz apagada não prova que o módulo está sem falhas.

O passo do turbo merece conferência: esta rede usa 0,01 bar segundo o opendbc, e o quadro 0x555 do infotainment usa 0,02 bar segundo outra fonte. **Nenhum destes sinais foi confirmado neste carro.**

### Onde está o par

| Rede | CAN-L | CAN-H | Fonte |
|---|---|---|---|
| Tração, 500 kbit/s | pino 6 do J533 | pino 16 do J533 | Mikrocontroller.net (Golf 5 e Jetta 1KM). Um relato no fórum da Ross-Tech sobre um Jetta GLI 2017 cita os mesmos pinos. |
| Infotainment, 100 kbit/s | pino 10 | pino 20 | Mikrocontroller.net |

Uma página da go-parts indica 5 e 15 para a tração, o que nas outras fontes é o CAN de conforto. Os esquemas do Jetta 2011 e 2012 dão ao par de tração os nós B383 (H) e B390 (L) do chicote. **Confirme no esquema do chassi.** Se o par estiver errado, a ponte não recebe os quadros e a tela continua em `--`.

### Modo OBD, opcional

O programa compilado com `JB_OBD=1` lê a tomada de diagnóstico. Os PIDs 61 a 63 não existem neste motor, então torque e potência são calculados da carga absoluta (PID 43), com 1984 cm³, mistura 14,7 e rendimento de 33 %, e aparecem com "est.". O turbo é o PID 0B menos o PID 33.

## Câmbio, freios e bateria por TP 2.0 (modo OBD)

No modo OBD, a ponte abre um canal TP 2.0 com os módulos 02 (câmbio), 03 (freios) e 1F (gateway) e pede a lista de falhas (`18 02 FF 00`).

- **Verde, "Sem falhas":** o módulo respondeu que a memória está vazia.
- **Amarelo:** quantidade de falhas e o primeiro código VAG.
- **Cinza, "Sem dados":** o módulo não respondeu, recusou ou a leitura tem mais de 30 s.
- **Bateria:** tensão que a central já recebe. Fica amarela se o gateway registrar a falha 00532 (tensão de alimentação B+). Não há medida de saúde da bateria.

Memória de falhas vazia não mede desgaste de pastilha, embreagem ou óleo. A pesquisa pública confirmou só o motor (01) e a abertura de canal em 0x200. Os endereços lógicos 02 (câmbio), 03 (freios) e 1F (gateway) não têm fonte pública conferida; um projeto cita 19 para o gateway. Uma leitura completa com VCDS neste carro resolve isso. Alguns módulos só respondem após abrir uma sessão de diagnóstico; a ponte não faz isso, e nesse caso a tela mostra "Sem dados".

## CarPlay, Android Auto e MirrorLink

Lido em `connect_mgr` (0xdb84) e no `hmi` original (0x347af0, 0x349ef8). Os grupos VMF são C8 e C9.

| Mensagem | Conteúdo |
|---|---|
| C8:01 | `[0 conectou, 1 saiu] [0 mídia, 1 iOS, 2 Android] [?] [funções] [?]` |
| Funções | 0x01 Android Auto, 0x02 CarPlay, 0x04 MirrorLink, 0x10 CarLife |
| C9:03 | Nome do aparelho, 20 bytes, em resposta a 82:02 |
| C9:04 | Número de série. A UI23 não pede nem guarda. |

A UI23 agora mostra o aparelho ligado no USB, o nome e se a função pode ser usada. Uma função só aparece como compatível quando o telefone a oferece e a codificação da central a permite.

**O CarPlay agora abre pela UI23.** A sequência foi lida no `hmi` 5532 (0x32cd7c a 0x330dfc) e está em `ui23_carplay.h`:

| Passo | Mensagem |
|---|---|
| Avisar e estabelecer | `81 0E`, `81 14`, resposta C3:15 (1 = aceito) |
| Iniciar | `81 01`, resposta C3:04 (0 = iniciado) |
| Entregar a tela | C3:05, resposta `81 04` |
| Devolver a tela | C3:06, resposta `81 05` |
| Som | C3:09 e C3:0A, canal 12, respostas `81 08` e `81 09` |
| Toque | `81 0C` com posição e contato |
| Ré ocupa a tela | `81 0A` e `81 0B` |

O vídeo sai em `/dev/fb1`, abaixo da interface. A página CarPlay da UI23 fica transparente e o vídeo aparece. A câmera de ré e os avisos originais continuam por cima. A reconstrução do HMI não ativava a transparência por pixel de `/dev/fb0`; o ajuste da fábrica (0x5f978) foi incluído.

Como na fábrica, o Bluetooth do telefone é desligado antes. A UI23 avisa e pede um segundo toque.

**Não verificado:** nenhuma sessão real foi aberta. O CarPlay exige o chip de autenticação da Apple, que existe na central e não existe no Mac nem no QEMU. Os testes usam mensagens sintéticas. Durante o CarPlay, o aviso de volume da UI23 não aparece sobre o vídeo.

Android Auto e MirrorLink continuam na tela original.

## Aplicativos

A antiga página TV virou Aplicativos, com Spotify, Waze e espelhamento do iPhone. O Netflix foi retirado a pedido do proprietário.

Os aplicativos originais não podem ser instalados na central:

- **Spotify:** só distribui o SDK para aparelhos a empresas parceiras aprovadas, com certificação, e não aceita pessoas físicas. O aplicativo comum é para Android e iOS. Para tocar dentro da central foi adaptado o [`librespot`](../tools/spotify23/README.md), um cliente não oficial que exige Premium. O próprio projeto avisa que o uso provavelmente viola as regras do Spotify.
- **Waze:** só existe para Android, iOS e carros com Google integrado. A central não tem nenhum deles, nem GPS. A saída foi mostrar a tela do iPhone, sem CarPlay, com o [receptor de espelhamento](../tools/tela23/README.md).

O caminho com os aplicativos originais é a projeção:

| Aplicativo | iPhone por CarPlay | AI Box Android na USB |
|---|---|---|
| Spotify | Sim | Sim |
| Waze | Sim | Sim |

O AI Box é um Android que se apresenta à central como um telefone com CarPlay. Não achamos fonte que confirme um modelo com a RCD330, e ele precisa de internet própria.

- O cartão Spotify abre uma página própria: o que toca, as listas do telefone e a conta. O Bluetooth não informa qual aplicativo toca, então a página não afirma que a faixa é do Spotify.
- Os cartões Waze e Espelhar iPhone usam o espelhamento e nunca abrem o CarPlay. O Bluetooth não transporta vídeo, por isso a [ponte](../tools/jetta_bridge/README.md) cria uma rede Wi-Fi.

### Internet na central

O kernel da 5532 (`3.0.35-7.6.10-gd7a715a`) não tem Wi-Fi nem PPP. O `launch.sh` de fábrica carrega `usbnet.ko` e `cdc_ncm.ko` na partida, e os CRCs que esses módulos exigem do kernel existem nele. Os dois carregaram no QEMU com o kernel de fábrica. Por isso a ponte também se apresenta como placa de rede USB-NCM e repassa o Wi-Fi do telefone. O QEMU não emula uma placa NCM, então a troca de dados entre a ponte e a central não foi ensaiada.

O `rcd330-noname-redux` traz uma alternativa com adaptador RTL8821CU e módulos próprios, feita para o CarPlay sem fio.

## Itens que estavam bloqueados

| Item | Resultado |
|---|---|
| Zerar "desde a partida" | Liberado. Argumento 1, o mesmo da tela de fábrica (`VCarMfaPage`, 0x2971ac). |
| Zerar "longo prazo" | Liberado. Argumento 2, mesma origem. |
| Zerar "desde o abastecimento" | A tela de fábrica não oferece. Continua cinza. |
| Restaurar padrão do volume | Não existe padrão só do volume. O botão usa a restauração de fábrica do som inteiro e avisa antes. |

O pedido de zerar exige ignição ligada, função anunciada pelo carro e ausência do bloqueio de condução, como na fábrica. Os dois pedidos precisam de um segundo toque.

## Sem fonte nesta central

- **Pressão por pneu:** o sistema do carro compara a rotação das rodas e só gera alerta.
- **Câmbio, freios e bateria na manutenção:** só com a ponte descrita acima.
- **GPS, trânsito, sintonizador de TV e Car-Net:** não há receptor nem serviço.

## Fontes públicas

- [ergosteur/rcd330-fw](https://github.com/ergosteur/rcd330-fw) e [dmaniaa/rcd330-fw](https://github.com/dmaniaa/rcd330-fw): reconstrução do HMI e emulação.
- [commaai/opendbc](https://github.com/commaai/opendbc): sinais CAN PQ, incluindo `mMotor7`, `Motor_1` e `Motor_5`.
- [jazdw: TP 2.0](https://jazdw.net/tp20): formato do canal usado na ponte.
- [Macchina: CAN em VW MK5 e MK6](https://forum.macchina.cc/t/some-vw-can-stuff-to-help-out-people-with-mk5-and-some-mk6-type-platform-vehicles/660).
- [Vehicle Reverse Engineering: Volkswagen](https://vehicle-reverse-engineering.fandom.com/wiki/Volkswagen).
- [fweiss/jetta-can](https://github.com/fweiss/jetta-can).
- [TDIClub: gateway do Jetta MK6](https://forums.tdiclub.com/index.php?threads%2Fjetta-mk6-can-gateway-location.430892%2F=#post-4698526) e [VWVortex](https://www.vwvortex.com/threads/can-bus-gateway-mk-6-jetta.8200257/).
- [Esquema do rádio 8DM/8UY, Jetta 2014](https://portal-diagnostov.com/en/2021/01/24/6654999-vw-jetta-2014-radio-system-8dm-8uy-wiring-diagrams-pin-connector-locat/).
- [xerootg/esp32_tp20_datalogger](https://github.com/xerootg/esp32_tp20_datalogger): leitura por TP 2.0.
- [dniHze/desay-rcd330-android-auto](https://github.com/dniHze/desay-rcd330-android-auto): Android Auto na variante Desay, incompatível com a Visteon.
- [v-ivanyshyn: identificadores do CAN de tração PQ46](https://github.com/v-ivanyshyn/parse_can_logs/blob/master/VW%20CAN%20IDs%20Summary.md)
- [Mikrocontroller.net: CAN no Golf 5 e Jetta 1KM](https://www.mikrocontroller.net/topic/182291)
- [Ross-Tech: J533 no Jetta GLI 2017](https://forums.ross-tech.com/index.php?threads/36560/)
- [Spotify: hardware comercial](https://developer.spotify.com/documentation/commercial-hardware/onboarding)

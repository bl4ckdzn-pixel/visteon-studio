# Waze e espelhamento do iPhone, sem CarPlay

Mostra a tela do iPhone na central por AirPlay, o "Espelhar Tela" do próprio iPhone. Com o Waze aberto no telefone, o mapa aparece na UI23 sem cabo e sem CarPlay.

**O Waze continua no telefone.** Ele só existe para Android, iOS e carros com Google integrado. A central é um Linux ARMv7 de 2011, sem GPS, sem Android e sem versão do Waze que rode nela. Aqui a central é a tela.

## O que muda em relação ao CarPlay

| | Espelhamento | CarPlay |
|---|---|---|
| Cabo | Não | Sim |
| Toque na tela da central | Só volta à interface. O app é tocado no iPhone | Funciona |
| iPhone | Precisa ficar desbloqueado e com o app aberto | Pode ficar bloqueado |
| Imagem | Igual à do telefone. De lado ocupa a largura toda | Feita para o carro |
| Ponte Wi-Fi | Necessária | Não |

Bluetooth não serve para isto: ele não transporta vídeo.

## Como funciona

```
iPhone ─Wi-Fi─ ponte ESP32-S3 ─USB (rede)─ central: tela23 ─ decodificador ─ /dev/fb1 ─ sob a UI23
```

| Parte | De onde vem |
|---|---|
| Rede | A [ponte](../jetta_bridge/README.md) cria o ponto de acesso. A central dá endereço ao telefone, sem oferecer rota de internet, para o iPhone seguir nos dados móveis |
| AirPlay | Biblioteca do [UxPlay](https://github.com/FDH2/UxPlay) 1.73.7, GPL-3.0 |
| Nome na rede | `mdns23.h`, só IPv4. O `mdnsd` de fábrica encerra logo na partida no kernel da 5532, que não tem IPv6 |
| Vídeo | `libCarPlayPlatformScreen.so` de fábrica: decodificador e conversor do i.MX6. Nenhuma sessão de CarPlay é aberta |
| Som | AAC-ELD pelo FFmpeg 7.1 (LGPL), entregue ao `aplay` na saída de mídia |

O plano `/dev/fb1` também serve à câmera de ré e ao CarPlay. O receptor só o ocupa enquanto a página está na tela e a interface repete o pedido a cada segundo. Na ré, ou com o CarPlay aberto, ele solta o plano. Sem pedidos por três segundos, solta sozinho.

## Usar

1. Grave nome e senha do ponto de acesso na ponte, como explica o [README dela](../jetta_bridge/README.md).
2. No iPhone, entre nesse Wi-Fi. Se ele avisar que não há internet, mantenha a conexão.
3. Central de Controle, **Espelhar Tela**, **Jetta UI23**.
4. Abra o Waze e deixe o telefone de lado.
5. Na central: Menu, **Aplicativos**, **Waze**. Um toque na imagem volta à interface.

O som do espelhamento só é ouvido com uma fonte de Mídia escolhida na central, como no Spotify.

Monte a rota com o carro parado. Vídeo à vista do motorista com o carro andando é proibido, exceto navegação.

## Arquivos

| Arquivo | Papel |
|---|---|
| `tela23.c` | Receptor |
| `screen23.h` | Vídeo pela biblioteca de fábrica, tamanho e posse do plano |
| `sound23.h` | Som |
| `mdns23.h`, `names/` | Anúncio do receptor na rede |
| `stat23.c` | Contorna uma falha do zig 0.13 com a glibc 2.13 |
| `tela23.sh` | Acha a ponte, dá endereço ao telefone e inicia o receptor |
| `build.sh` | Compilação para glibc 2.13, em Linux x86-64 |
| `test_*` | Testes sem telefone e sem central |

Em uma instalação futura, os arquivos e um `busybox` ficam em `/opt/tela23`, e o `launch.sh` ganha uma linha antes do HMI:

```sh
/opt/tela23/tela23.sh &
```

A ponte faz uma coisa por vez: ponto de acesso para o espelhamento ou internet para o [Spotify na central](../spotify23/README.md). O Spotify por Bluetooth não depende dela.

## O que não foi verificado

- Nada rodou na central física, na 5516 nem com um iPhone. No QEMU, com o kernel de fábrica da 5532, o receptor ficou no ar, se anunciou e respondeu ao AirPlay pela interface local.
- O QEMU não emula o decodificador de vídeo. Os endereços vêm da leitura da `libCarPlayPlatformScreen.so` da 5532, e a 5516 pode ter outra versão.
- O iPhone trocar para dados móveis ao ver um Wi-Fi sem internet é o comportamento esperado, ainda sem ensaio aqui.
- A ponte usa USB de 12 Mbit/s. O espelhamento pede 800×480 a 30 quadros, e a folga real só aparece no uso.
- Vídeos protegidos ficam pretos no espelhamento. Isso não é contornado.

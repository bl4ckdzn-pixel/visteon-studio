# Spotify na central

Roda o [librespot](https://github.com/librespot-org/librespot) 0.8.0 (MIT) dentro da própria central. O iPhone vira o controle: no aplicativo do Spotify, escolha o aparelho **Jetta UI23**. A página Spotify mostra faixa, artista e os botões de voltar, pausar e avançar.

Não é o aplicativo original do Spotify, que não existe para esta central. É um cliente não oficial.

## Antes de usar

- Exige **Spotify Premium**.
- Os autores do librespot avisam que conectar com ele provavelmente viola as regras do Spotify. O risco para a conta é seu.
- Nada aqui foi instalado na central nem testado com uma conta.

## Como funciona

| Etapa | Peça |
|---|---|
| Internet | O ponto de acesso do iPhone chega pelo Wi-Fi da [ponte](../jetta_bridge/README.md), que aparece na central como placa de rede USB (NCM). |
| Driver | `usbnet.ko` e `cdc_ncm.ko` de fábrica, que o `launch.sh` da 5532 já carrega na partida. |
| Tocador | `librespot`, executável estático ARMv7. |
| Som | `aplay` de fábrica em `plughw:0,2`, a saída de mídia. |
| Tela | O lançador grava o estado em `/tmp/spotify23`. O adaptador do HMI lê e entrega à página Spotify. |

O som só chega aos alto-falantes com a fonte **Mídia** selecionada e nenhum pendrive tocando. Isso vem do ensaio em carro do projeto [rcd330-noname-mods](https://github.com/ergosteur/rcd330-noname-mods). Com o rádio ligado, a página mostra "Escolher Mídia".

O relógio da central precisa estar certo, porque a conexão segura depende da data. O lançador nunca muda a data. Ele troca os servidores de nome em `/etc/resolv.conf` enquanto usa a internet da ponte.

## Arquivos

| Arquivo | Função |
|---|---|
| `spotify23.sh` | Acha a ponte, pede endereço, inicia o librespot e publica o estado |
| `dhcp.sh` | Configura só a placa de rede da ponte |
| `busybox` | Estático, GPL-2.0, igual ao da bancada (`emulator/rcd330-fw/tools/prebuilt/busybox-armv5l`). O pacote da 5532 não traz cliente DHCP. |
| `control.py` | Acrescenta ao librespot 0.8.0 o canal dos botões da tela |
| `build.sh` | Compila no Linux ou no Colab |
| `reuseport.py` | Ajuste da `libmdns` para o kernel da central |
| `test_spotify23.sh` | Teste sem rede, sem conta e sem som |

Em uma instalação futura, os arquivos ficam em `/opt/spotify23` e o `launch.sh` ganha uma linha antes do HMI:

```sh
/opt/spotify23/spotify23.sh &
```

## Partida e rede

- O kernel da central não tem IPv6. `control.py` faz a descoberta usar IPv4.
- O kernel 3.0 não conhece `SO_REUSEPORT`. `reuseport.py` torna essa opção facultativa na `libmdns`; sem isso a descoberta não inicia.
- Na partida, o librespot espera o kernel juntar números aleatórios (`/dev/random`). No QEMU, sem atividade de hardware, essa espera trava. Na central o hardware gera essa atividade, mas o tempo não foi medido.
- A ponte precisa estar no modo de internet do telefone. No modo de ponto de acesso, usado pelo [espelhamento](../tela23/README.md), o Spotify na central fica sem rede.

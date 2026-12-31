# Interfaces alternativas para Volkswagen e aplicação à 187C LS

O objetivo é abrir a UI23 na 6RF035187C, HW 557, SW 5532 PQ ROW LS, com a autorização da própria central. O ParkPilot original do Jetta tem prioridade sobre a imagem e o toque ao engatar a ré, apertar o botão ou se aproximar de um obstáculo. O carro tem quatro sensores em cada eixo e não tem câmera.

## O que foi possível aproveitar

O [lançador Noname](https://github.com/ergosteur/rcd330-noname-mods/blob/main/docs/running-homebrew-apps.md#L1-L38) é o exemplo mais próximo de um aplicativo ARM recebendo o visor e o toque. O menu Apps já precisa estar instalado. O usuário inicia o aplicativo e, ao sair, volta ao lançador. O [registro do desenvolvimento](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/re-notes/homebrew-launcher.md#L572-L575) deixa em aberto a interrupção por ré. Não há demonstração de abertura automática na 187C LS nem das três formas de acionar o ParkPilot deste Jetta.

O [relatório da 5532 PQ ROW](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/docs/firmware-reports/5532.md#L220-L224) permitiu comparar componentes com o TAR local. Coincidem os identificadores de `opt/hmi` e `opt/launch.sh`. A imagem do VIP e a versão AP diferem. A comparação não estabelece compatibilidade entre pacotes.

A [reconstrução pública](https://github.com/dmaniaa/rcd330-fw/blob/3b3e3d4362e1bc050787db4ed559ff75a8f7787f/src/hmi/README.md#L1-L7) oferece código C++ para testar o ciclo de vida da página. O projeto executa um aplicativo recompilado no QEMU no lugar do aplicativo de fábrica. A [cobertura documentada](https://github.com/dmaniaa/rcd330-fw/blob/3b3e3d4362e1bc050787db4ed559ff75a8f7787f/docs/hmi-internals.md#L516-L541) inclui o estacionamento em emulação. Substituir o aplicativo no carro também substituiria as telas originais do antifurto e do ParkPilot. O [ensaio de sincronização](INTEGRACAO-NATIVA-UI23.md#sincronização-da-página-após-a-troca-de-tela) usa essa base apenas na bancada.

## Outras centrais, fóruns e ferramentas

| Referência | O que o exemplo demonstra | Limite para este carro |
|---|---|---|
| [Team-BHP, discussão sobre RCD330 e RCD340](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) e [UK-Polos](https://uk-polos.net/viewtopic.php?p=601185) | Relatos com a identificação 187C, 557 e 5532. Há exemplos de alterações visuais e diagnósticos. | Faltam o registro de uma nova página e o teste da prioridade dos sensores na variante LS. |
| [RCD330 Redux](https://github.com/DinTonic/rcd330-noname-redux#supported-radios) | Configuração de CarPlay sem fio no rádio. | A versão suportada é a 6RD035187B Noname 5614. |
| [MOTOR-TALK](https://www.motor-talk.de/forum/rcd-330-plus-t5937548.html?page=62) e [Touran Klub](https://www.touranklub.pl/forum/viewtopic.php?start=150&t=21653) | Personalização de recursos e relatos de projeção e estacionamento em outras unidades. | Uma imagem na primeira manobra não demonstra que a tela retorna nas seguintes. É preciso testar ciclos repetidos. |
| [MIB2 High Settings](https://github.com/mib2h/mib2h-settings), [MHI2 CarPlay Maps](https://github.com/tomasz-twardzicki/MHI2-Carplay-Maps) e [MIB2 Toolbox](https://github.com/jilleb/mib2-toolbox) | Personalização de menus, mapas e gráficos da plataforma MHI2. | A pilha de aplicações e as versões alvo diferem do aplicativo Qt e IGDT da 5532. |
| [MirrorLink Pi](https://github.com/rsyrnicki/mirror-link-pi) | Projeção do conteúdo de um Raspberry Pi pelo MirrorLink. | Depende de um aparelho externo. |
| [VAGbit MIBridge](https://github.com/VAGbit/VAGbit-MIBridge/blob/main/readme.md#L175) e [CanDash](https://github.com/VAGbit/VAGbit-CanDash) | Ponte de dados com placa ESP32-S3 e visualização no computador. | Os dados recebidos pela rede e a propriedade do visor são questões separadas. |
| [Visteon Phoenix Studio](https://www.visteon.com/resources-insights/automotive-intellect-blog/automotive-intellect-blog-details/2019/Digital-displays-enable-feature-updates-over-the-air-05-14-2019/default.aspx) e [informações de software VW](https://www.volkswagen.de/de/besitzer-und-service/ueber-ihr-auto/kundeninformationen/rechtliches/softwareinfo.html) | Ferramentas de desenvolvimento de interface e informações de licenciamento. | Nas páginas consultadas não foi identificado um SDK de extensão para a 187C 5532 LS. |

## Evidência que falta

O teste decisivo é a própria aplicação 5532 registrar a UI23 e permitir a apresentação do primeiro quadro e o primeiro toque na mesma sessão. Isso precisa ocorrer quando a unidade inicia liberada e após o desbloqueio normal. A cada interrupção pelos sensores, um toque iniciado antes da troca deve terminar sem clicar na tela que recebeu o foco. O retorno deve usar uma autorização nova. Os relatórios da bancada distinguem os sinais simulados dos eventos observados no processo completo.

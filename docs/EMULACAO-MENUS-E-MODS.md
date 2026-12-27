# Emulador real, personalização e extensões — 27/12/2026

A central física de Gabriel continua com SW 5516/HW557 (6RF035187C). Os testes abaixo foram no Mac, com o pacote local 5532. Não houve conexão ao carro, alteração da proteção antifurto física ou gravação em central/pendrive. Nenhum arquivo de variante deve ser usado para atualizar a central.

## Emulação
- QEMU: corrigida drenagem da saída do processo para evitar travamentos; comunicação com a ponte com timeout e encerramento controlado.
- Ambiente de fábrica virtual já existente: boot até FM; RADIO, MEDIA, PHONE, APP, SETUP e submenus navegáveis. A tela de mídia sem dispositivo pode retornar ao rádio; com USB sintético a tela mostrou a mídia, título, álbum e artista.
- Corrigidos os auxiliares ausentes awk/free e o caminho /carplay/bin no ambiente virtual, quando há executáveis no /opt. Não comprova sessão CarPlay real.
- USB e SD: arquivos de imagem opcionais copiados para a sessão; nenhuma escrita em discos físicos. USB sintético de teste incluído.
- Evidências em emulacao-menus/ (capturas da tela do próprio firmware e logs de teste). O teste de navegação executou 106,896 s e passou. Leitura de USB original passou; não mede saída de áudio nem avanço real do tempo da faixa.
- Ainda faltam dependências idênticas ao sistema real (Qt 4.7.4, parte de GStreamer e auxiliares udev); opção de rootfs original autorizado. Câmera, áudio real, Bluetooth e sessão CarPlay não validados. Não é uma emulação integral de todos os periféricos.

## Interface
- Aba Personalização: prévia da interface original do Studio em 800x480, cores/presets, painel de desempenho com sinal, animação de percurso, sliders, editor, simulador e galeria. A seleção é salva no projeto ao aplicar o painel. Os valores de turbo, óleo etc. são SIMULADOS; o acesso real ao turbo, sua referência absoluta/relativa e os demais sinais não estão confirmados.
- Emulador: seleção rápida 5532 original, RDS, mídia/RDS; opção USB de teste. As variantes não são padrão e não são homologadas para instalação.
- Temas/layout e telemetria são visualizações do Studio, não um HMI compilado para a central. A exportação gráfica existente continua separada; não há garantia de aceitação pela 5516 nem aplicação de layout novo no QEMU.

## Repositórios
- third_party/rcd330-noname-redux: https://github.com/DinTonic/rcd330-noname-redux — commit abb0f9c8295afcfa1ef60a131019335d27820b1d. Código local, licença preservada. Alvo documentado 6RD035187B/5614, dongle RTL8821CU 5 GHz + BT; não foi aplicado na 187C/5532. Não ativar CarPlay sem fio por declaração visual; a adaptação exige novos testes e Wi-Fi físico.
- third_party/rcd330-noname-mods: https://github.com/ergosteur/rcd330-noname-mods — commit 0888b66f2c7e32aaf5c4afd30ccfb1886bf63554. Código local, licença preservada. Patcher aceitou os bytes da 5532 sem forçar compatibilidade.
- 5532-rds-emulador-apenas.tar: patch RDS, boot e leitura de mídia USB passaram (35,147 s); apresentação de RDS em uma estação real não validada.
- 5532-mods-emulador-apenas.tar: mídia + RDS, iniciou HMI e enumerou partição USB, mas não recebeu status de playtime; teste falhou. Mantido somente para depuração no emulador.
- Não foram habilitados região norte-americana, SSH, launcher ou álbum art. Launcher/álbum art precisam de Zig/patchelf e testes próprios.
- SHA-256 original 5532: 7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f, inalterado.
- SHA-256 RDS: 92504914884103ed0188247a250a18f7839bb97e5d9125b5a1f08cf8b683683d.
- SHA-256 mídia/RDS: a42a1bdf1d170b8a6e833682b73118bc996346c765c9a1c4974bfc24ef7c9219.

## Testes
- swift test: 25 StudioCore (inclui layout de telemetria), 1 teste padrão EmulatorEngine, 3 opt-in ignorados nesse comando. Sem falhas.
- Opt-in: teste de menus original passou, teste USB original passou e teste USB com RDS passou; mídia/RDS falhou, registrado.
- Python: teste da ponte passou.
- Backup anterior às mudanças: pasta irmã visteon-studio-repair-backup-20261227-034023.

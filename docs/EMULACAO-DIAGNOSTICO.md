# Emulação: diagnóstico e correções (27/12/2026)

## Causa reproduzida
O runner ARM/RH850 do QEMU enviava stdout e stderr para um Pipe sem consumidor. Com o buffer cheio, o socket QMP deixava de atender. Em teste controlado com o pacote real, o QMP passou a responder após a drenagem da saída e retornou frames PPM de 800×480. Um runner sintético com mais de 1 MiB de saída reproduziu o bloqueio antes da correção.

## Correções no Studio
- Saída do runner e stderr da ponte em arquivos por sessão, sem depender de consumo de Pipe.
- Socket e framebuffer isolados para cada sessão, timeout de conexão e de resposta do QMP; respostas de erro visíveis.
- Encerramento monitorado, atualização do estado, prevenção de captura simultânea e remoção do encerramento indiscriminado de processos.
- Botão Ver log para abrir o registro da sessão e acompanhar o boot.
- Testes Swift e Python para a regressão e para conexão sem QMP.

## Verificação no MacBook Air ARM64
- 24 testes do StudioCore + 2 testes do EmulatorEngine passaram; 1 teste Python da ponte passou.
- Teste com o firmware real 5532: boot até HMI, frame 800×480 de 1.152.015 bytes, toque recebido pelo HMI, número 1 apareceu no campo da tela antifurto, QEMU continuou rodando e foi encerrado pelo Studio. Nenhum código foi submetido. Capturas reais: `emulacao-teste/antes.png` e `emulacao-teste/depois.png`.
- Um teste anterior reproduziu o aviso `m_subspeller == NULL` e não apresentou mudança visual naquele momento; o reteste mostrou o dígito. O teste de transporte verifica o recebimento do toque; `VS_REAL_EMU_STRICT_UI=1` exige alteração do frame também.
- O pacote 5532 continua inalterado (SHA-256 7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f).

## Limitações ainda abertas
O update 5532 é parcial, não é dump completo da Visteon 5516. O ambiente de fábrica emulado utiliza dependências de substituição; há alertas HMI de cursor/subspeller e componentes ausentes (Qt 4.7.4 original, programas auxiliares e partes do stack de mídia). O boot e o transporte de toque foram verificados. Menus após autenticação, áudio, Bluetooth, CarPlay e todas as funcionalidades reais ainda não foram validados. Para investigar o restante, obter o ambiente original correspondente e usar acesso autorizado à central. Nenhum sistema do carro foi alterado, nenhum código antifurto testado ou firmware gravado.

## Repetir
- `swift test`
- `VS_REAL_EMU_TEST=1 swift test --filter EmulatorEngineTests` (requer firmware e QEMU locais; pode demorar durante o boot)
- `python3 -m unittest discover -s tools -p test_emu_daemon.py`
- `./make-app.sh` para montar `dist/Visteon Studio.app`.

Backup das fontes anteriores: pasta irmã `visteon-studio-repair-backup-20261227-033036`.

Atualização: consulte [EMULACAO-MENUS-E-MODS.md](EMULACAO-MENUS-E-MODS.md) para testes posteriores de menus, mídia virtual e extensões.

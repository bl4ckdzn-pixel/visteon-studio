# Evidências da bancada UI23 e 5532 LS

## Studio 0.33

O [teste ARM isolado](native23/transferencia-principal-033.json) inclui os 13 atalhos, a navegação interna e a retomada após o ParkPilot com serviços simulados. Os eventos de toque e as permissões são entradas de teste.

A [partida do HMI com a UI23 embutida](native23/partida-principal-033.json) confirmou a seleção do menu antes da conexão VMF. O antifurto manteve o controle. A falha do GStreamer também consta na [referência original](stock/logs-pbzmt5ce/report.json). Esses testes não validam o desbloqueio no carro.

A [partida com os módulos do Studio](native23/partida-modulos-033.json) produziu os mesmos três quadros e o mesmo resultado de visor e toque. O registro dessa execução incluiu 24 pedidos adicionais do modo de áudio antes da resposta do serviço. A causa da demora é desconhecida.

## Studio 0.31

O [ensaio isolado](native23/transferencia-3g-032.json) inclui o retorno da unidade já liberada com o mesmo processo e o ParkPilot ativo ao fim da inicialização. A UI23 abriu uma vez após o fechamento do estacionamento. O programa de teste simulou a autorização e os periféricos. Os dois relógios produziram os mesmos 51 registros de confirmação.

Na [partida completa da reconstrução](native23/partida-3g-032.json), o leitor iniciou, mas o antifurto continuou com o visor e o toque. A falha do GStreamer permanece. O [lançador comunitário](../../homebrew/prepare_launcher.py) foi testado à parte, com entradas e saídas simuladas. Nenhum desses ensaios demonstra a inicialização pelo executável original da central.

## Studio 0.29

A [partida ARM com a UI23 embutida](native23/partida-3g-integrada.json) usou a reconstrução pública 3b3e3d43. O processo conectou o leitor VMF, preparou a UI23 e iniciou a leitura do toque. O antifurto permaneceu em primeiro plano e os quadros de 4 e 16 segundos coincidiram com a referência fora do cursor. A UI23 ficou sem o visor e sem o toque durante o bloqueio. O erro do GStreamer também consta no [ensaio com o aplicativo de fábrica](stock/logs-pbzmt5ce/report.json). O ensaio terminou com falha.

## Studio 0.25

Os testes da [integração nativa](../../../../docs/INTEGRACAO-NATIVA-UI23.md) registram separadamente o primeiro quadro da UI23 e o encaminhamento do toque. Ambos permaneceram inativos com o antifurto em primeiro plano. A [primeira partida](native23/partida.json) perdeu mensagens VMF. A [repetição com o relógio ARM ajustado](native23/partida-com-relogio-arm.json) passou na comunicação. O erro do GStreamer persistiu nas duas execuções. Nenhum ensaio cobriu um desbloqueio real.

## Histórico da sessão 37

Os caminhos desta pasta correspondem à sessão 37 do [diagnóstico da 187C](../../../../docs/UI23-187C-5532-para-Claude.md). Os três arquivos JSON reproduzem as medições originais. Os arquivos de log são trechos em ordem de execução, com os eventos necessários para conferir os resultados. Não incluem a imagem do firmware, dados individuais do carro ou conteúdo de entrada do usuário.

| Ensaio | Resultado | Evidência |
|---|---|---|
| Aplicativo de fábrica | Ativou o visor. Falha do GStreamer no processo de mídia. | [Relatório](stock/logs-pbzmt5ce/report.json) e [registro](stock/logs-pbzmt5ce/arm.log) |
| Reconstrução passiva final | Leitor de mensagens conectado, toque pronto e UI23 preparada. O antifurto manteve o primeiro plano. A falha de mídia se repetiu. | [Relatório](boot4/logs-5k1jls2h/report.json) e [registro](boot4/logs-5k1jls2h/arm.log) |
| Partida anterior | O controlador virtual de toque falhou com erro −22. A tela ficou preta. | [Relatório](boot2/logs-yh5s2epy/report.json) e [registro](boot2/logs-yh5s2epy/arm.log) |
| Módulos ARM com serviços de teste | A UI23 recebeu os toques. O ensaio cobriu a prioridade do ParkPilot e a recuperação de falhas do leitor. | [Registro](routed3/arm-run.log) |

Na comparação visual, o primeiro quadro foi idêntico. Nos outros dois, 78 pixels do cursor piscante variaram. A verificação de imagem aceita essa variação, por isso os hashes podem diferir mesmo com `matches_stock` verdadeiro. A verificação de execução continua reprovada quando há uma falha do GStreamer.

[Resultados anteriores de clima, estacionamento e áudio](Verificacao-187C-5532-LS.txt) são de outra rodada. O perfil interativo Discover Pro UI23.1 inicia diretamente o programa de demonstração no QEMU. O carregamento da UI23 pelo aplicativo de fábrica e a transferência de foco após o desbloqueio continuam sem validação.

Os scripts do emulador e a preparação da reconstrução se baseiam no [projeto público rcd330-fw](https://github.com/dmaniaa/rcd330-fw/tree/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043). O [aviso MIT do projeto de origem](../../../../emulator/rcd330-fw/LICENSE) acompanha o código derivado.

[Verificação do emulador para macOS](emulador-mac.json) inclui a identificação do pacote, a soma de verificação do firmware separado e os eventos do teste de toque no QEMU.

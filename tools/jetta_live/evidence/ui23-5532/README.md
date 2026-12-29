# Evidências da bancada UI23 e 5532 LS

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

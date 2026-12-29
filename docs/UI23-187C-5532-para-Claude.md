# Diagnóstico para revisão técnica no Claude

Quero que a aplicação de fábrica da Visteon 6RF035187C, HW 557, software 5532 PQ ROW LS, carregue a interface UI23 dentro da própria central. Ela deve receber o visor e o toque quando o sistema já estiver legitimamente liberado ou após o desbloqueio normal. O antifurto e o ParkPilot originais devem manter prioridade. O Jetta TSI 2014 tem quatro sensores dianteiros e quatro traseiros, sem câmera. O ParkPilot aparece por ré, botão ou proximidade. Só tenho a central instalada no carro.

## O que está travando

1. **Aplicativo original.** O executável ARM `/opt/hmi` da 5532 LS foi conferido contra a referência. A inspeção de dependências e importações da página retornou `Direct dependency on page: False imported page functions: []`. Ainda não identificamos um mecanismo suportado para registrar a UI23 no processo original e receber os eventos de foco e toque. Esse resultado descreve o vínculo direto. Ele não exclui a existência de outra API. O projeto dispõe de uma reconstrução pública parcial, sem o código-fonte de fábrica ou um SDK da Visteon confirmado para essa versão.
2. **Reconstrução em QEMU.** A aplicação recompilada da revisão pública `dmaniaa/rcd330-fw@b9f86a66` carregou `libui23.so` e `libui23page.so`. O ensaio completo usou `--passive-ls` em RAM. Ele reproduz as janelas de antifurto e não recebe nem valida PIN. Nenhum desbloqueio foi tentado. Por projeto, o verificador considera um erro a UI23 assumir a tela durante esse ensaio. Por isso, o resultado abaixo não demonstra uma falha após a digitação do PIN. Essa etapa segue sem teste.
3. **Possível bloqueio na reconstrução.** O gerenciador pode registrar uma janela protegida antes de saber se a fábrica consegue criá-la. Quatro janelas estão ausentes da fábrica pública. Se não existir uma instância, a confirmação de fechamento da mesma instância não pode ocorrer. Nesse caso a UI23 pode continuar aguardando mesmo após uma liberação legítima. É uma hipótese para a reconstrução, sem comprovação no carro.
4. **Dados do veículo.** O registro do leitor VMF não comprova a chegada contínua de dados reais. A lógica também exige página ativa, toque disponível, estado de energia válido, dados recentes e ParkPilot livre. A partida já liberada e a troca de foco foram testadas com serviços simulados. Falta demonstrar a sequência completa com o controlador original, inclusive os três acionamentos do ParkPilot e o retorno à UI23.

## Evidência do último ensaio completo da reconstrução

```json
{
  "main": true,
  "wake": true,
  "ui23": {
    "vmf_attached": true,
    "page_prepared": true,
    "input_ready": true,
    "input_lost": false,
    "presented_with_input": false
  }
}
```

O dispositivo de toque foi configurado, a conexão Qt foi criada e o leitor iniciou. A página ficou preparada, sem confirmação de um primeiro quadro da UI23 com destino de toque ativo. O primeiro quadro do antifurto coincidiu byte a byte com o do original. Aos 4 e 16 segundos, diferiram apenas os 78 pixels do cursor.

**Falha registrada nas duas execuções completas**, tanto na referência original quanto na reconstrução, com o mesmo ambiente gráfico emulado.

```text
GStreamer-CRITICAL **: gst_element_class_add_pad_template: assertion `GST_IS_PAD_TEMPLATE (templ)' failed
Runtime errors. Inspect arm.log and vip.log.
```

A asserção do processo de mídia reprovou o ensaio completo. Não há evidência de que ela impeça a concessão do visor e do toque.

**Falha intermitente em uma partida anterior** da reconstrução, com tela preta e `wake=false`.

```text
atmel_mxt_ts: probe of 3-004b failed with error -22
HMI ==== INFO: ts_open error
```

As 15 tentativas de abrir o dispositivo se esgotaram. Na execução final o kernel reconheceu o controlador T100 e o leitor iniciou. Não há diagnóstico de falha física do touchscreen.

## Onde conferir

No projeto `visteon-studio`, os caminhos abaixo são relativos a `tools/jetta_live/`.

- `verify_native23.py:83–89` examina o executável de fábrica.
- `igdt_source/link_bench.py:107–134` confere o vínculo das bibliotecas na reconstrução.
- `igdt_source/verify_boot.py:223–227,270–279` registra os estados da partida e verifica o ensaio passivo.
- `igdt_source/prepare_scene.py:81–96`, `igdt_source/ui23_owner.cpp:127–149,173–204` e `igdt_source/ui23_display.h:61–107` tratam da prioridade das janelas, da navegação e do foco.
- `igdt_source/ui23_passive.h` contém a apresentação de bancada. Na árvore pública, consultar também `src/hmi/control_logic/subsystem/proxy_decoders.cpp:364–376`.
- `igdt_source/ui23_scene.cpp` e `igdt_source/ui23_sample.h` tratam da apresentação e da validade de toques enfileirados.

No diretório de trabalho, as evidências estão em `work/original2014/session37/`. Cada pasta de partida contém `report.json` e `arm.log`.

| Pasta | Execução |
|---|---|
| `stock/logs-pbzmt5ce/` | Aplicativo original |
| `boot4/logs-5k1jls2h/` | Reconstrução final com os dois módulos |
| `boot2/logs-yh5s2epy/` | Falha anterior do controlador de toque emulado |
| `routed3/arm-run.log` | Ensaios ARM com serviços simulados |

Os 43 testes Python passaram. Os ensaios ARM separados cobriram a partida simulada, perda e recuperação do leitor, fila cheia, descarte de toques atrasados e o mapa de 384.000 posições do ParkPilot. Nenhum desses resultados comprova a integração com o aplicativo de fábrica. O pacote LS e seus 16 componentes conferidos permanecem íntegros. Não foi gerado firmware USB.

## Pedido de revisão

Identifique se existe uma API, SDK ou ponto de extensão documentado para a **187C 5532 LS** que permita registrar uma página no aplicativo de fábrica, observar a liberação legítima e receber ou devolver o foco de imagem e toque. Cite a evidência e a versão aplicável. Revise separadamente o ciclo de vida das janelas na reconstrução. Proponha um teste que diferencie a falta de registro da página, a falta de confirmação de fechamento e a falta de telemetria. Preserve as proteções do sistema e a prioridade do ParkPilot. Não presuma que um estado desconhecido equivale a autorização.

# Visteon Studio · Jetta UI23.1

[Diagnóstico da UI23 na 187C 5532](docs/UI23-187C-5532-para-Claude.md) · [Relatórios e registros de teste](tools/jetta_live/evidence/ui23-5532/README.md) · [Integração e telemetria](docs/TELEMETRIA-5532.md)

## UI23 5548 · versão 6

Interface própria para a Visteon MIB2 STD+ PQ 6RF035187C do Jetta, com o sistema 5532 completo por baixo. **Projeto experimental.** A versão 2 abriu e funciona em uma central real, com animações travadas e alguns defeitos de uso. A versão 3 os corrigiu. A versão 4 abre e fecha as telas sem transição e prepara o desenho para 60 quadros por segundo. A versão 5 trouxe o volume e o ParkPilot da própria UI23. A versão 6 corrige a leitura dos sensores do ParkPilot, traz 32 cores e leva uma cópia adaptada do módulo CAN, para receber o clima e os bancos. Ela mostra o número de software 5548. O ritmo real ainda não foi medido na central.

> **Atenção.** A versão 6 é a primeira que grava o módulo CAN (VIP), que liga e desliga a central. Isso só foi ensaiado no computador. Uma falha nessa gravação pode deixar a central sem ligar e exigir conserto em bancada. Leia [como instalar e como voltar](tools/ui23_pacote/README.md) e [o que foi alterado no módulo](tools/vip_climate/README.md) antes de usar.

O firmware da Volkswagen, a imagem do módulo CAN e o pacote TAR não são distribuídos aqui. O [montador](tools/ui23_pacote/README.md) gera o pacote a partir da sua própria cópia da 5532 e confere o SHA-256 dessa cópia.

| | |
|---|---|
| ![Menu principal](docs/ui23-v2/menu-1.png)<br>Menu principal | ![Rádio com a barra diminuída](docs/ui23-v2/radio-barra-diminuida.png)<br>Rádio com a barra diminuída |
| ![Estado do veículo com o menu de páginas](docs/ui23-v2/selecao-sport-offroad.png)<br>Estado do veículo com o menu de páginas | ![Monitor de desempenho](docs/ui23-v2/sport-barra-diminuida.png)<br>Monitor de desempenho com a barra diminuída |
| ![Perfil de condução](docs/ui23-v2/modo-de-conducao.png)<br>Perfil de condução | ![Climatização](docs/ui23-v2/climatizacao.png)<br>Climatização |
| ![Balanço e fader](docs/ui23-v2/balanco-fader.png)<br>Balanço e fader | ![Aplicativos](docs/ui23-v2/aplicativos.png)<br>Aplicativos |

As 43 imagens estão na [galeria](docs/ui23-v2/README.md). São imagens do desenhista, não fotos da central.

### Funções

| Área | O que a UI23 faz |
|---|---|
| Rádio | FM e AM, 15 memórias, busca, varredura, sintonia manual e lista de emissoras |
| Mídia | Troca de fonte, tocar, pausar, avançar, voltar, repetir e misturar |
| Telefone | Bluetooth, busca de aparelhos, discar, atender e desligar |
| Som | Volume, mudo, equalizador, balanço, fader e volumes por função |
| Veículo | Velocidade, rotação, portas, luzes, bateria, viagem, autonomia e revisão |
| Condução | Só os perfis que o carro anuncia |
| Climatização | Ventilador, A/C, recirculação, AUTO, desembaçador e aquecimento dos bancos, com animação. Depende do módulo CAN adaptado e de o carro mandar as mensagens |
| Personalização | 32 cores para a interface inteira, HOME, páginas próprias, tela de inicialização e nome do perfil |
| App-Connect | O CarPlay abre pela UI23. Android Auto e MirrorLink abrem pela tela original |
| Spotify | Por Bluetooth, com o aplicativo no telefone |
| Outros | Cronômetro, imagens, idiomas, unidades, data e hora |

Quando a central não informa um valor, a tela mostra `--` ou "Sem dados". A lista completa, com o que falta em cada item, está na [auditoria de funções](docs/AUDITORIA-FUNCOES-UI23.md).

### Uso na central

- **Gestos:** arraste para o lado troca de página no menu, de memórias no rádio, de tela no veículo e de foto. Na capa da mídia, troca de faixa. Listas rolam com o dedo. Segurar uma memória do rádio grava a estação atual.
- **Barra inferior:** depois de alguns segundos ela diminui e mostra só os ícones. No monitor de desempenho os mostradores crescem e as setas somem. Um toque traz tudo de volta.
- **Antifurto:** a tela e a verificação são as de fábrica.
- **Trocar de interface:** segure os dois botões giratórios e o SETUP por 15 segundos. O mesmo gesto volta para a UI23.
- **Queda:** a UI23 reabre sozinha. Depois de 4 quedas em 10 minutos, a original abre até a próxima partida.
- **Volume:** a faixa é da UI23, na cor do tema, também sobre o CarPlay.
- **ParkPilot:** a tela é da UI23, com quatro sensores na frente e quatro atrás, nas cores de fábrica. A página de fábrica decide quando abrir e cuida do som. Se a UI23 não puder desenhar, o aviso de fábrica aparece.

### Ainda não funciona

- Câmera de ré, navegação, trânsito e Car-Net.
- Temperatura escolhida no ar: o código chega, mas a escala é desconhecida. A tela mostra `--`.
- Turbo, potência e torque: dependem da [ponte ESP32-S3](tools/jetta_bridge/README.md), que não foi montada.
- Waze e espelhamento do iPhone: dependem da ponte e do [receptor de tela](tools/tela23/README.md), sem ensaio com iPhone.
- Android Auto e MirrorLink dentro da UI23.

## Visteon Studio para macOS

O aplicativo trabalha com os TARs da **5532 LS** e da **UI23.1**. Para montá-lo no Mac com o ambiente de bancada, execute `sh make-mib2.sh` e abra `dist/Visteon Studio MIB2.app`.

1. Em **Pacotes TAR**, arraste os dois arquivos juntos, escolha um de cada vez ou clique em **Usar TARs do projeto**. O Studio identifica o conteúdo em qualquer ordem. Se os arquivos vieram da release privada, extraia primeiro os ZIPs. A UI23.1 está na pasta `emulator/variants` do emulador.
2. Em **Comparação**, veja os arquivos alterados, exclusivos de cada versão e críticos. A lista compara conteúdo, tipo, permissões e destino de links. A busca filtra caminhos. **Exportar JSON** salva todas as diferenças e os dois hashes, sem copiar o conteúdo ou os caminhos locais dos TARs.
3. Em **Gerar firmware → UI23 · Bancada ARM**, clique **Exportar UI23** e escolha uma pasta de destino vazia. O [Studio 0.35](docs/INTEGRACAO-NATIVA-UI23.md) reúne o aplicativo integrado, suas bibliotecas, duas fontes, os gráficos selecionados e um manifesto em uma única pasta. O aplicativo original da 5532 fica fora da montagem. O resultado serve para bancada e ainda depende dos serviços do sistema.
4. Para usar a bancada, escolha **Emulador · QEMU → Gerar TAR para QEMU** e selecione a pasta. O Studio relê as entradas, monta uma nova imagem e confere o SHA-256 antes de disponibilizá-la. Se o nome já existir, a nova cópia recebe um número. **Abrir TAR gerado** permite verificar outra cópia. Os arquivos de entrada e saída são conferidos novamente ao reabrir o app.
5. Em **Emulador**, escolha a 5532 original, a UI23.1 de demonstração ou a imagem combinada **5532 + UI23**. Clique em **Iniciar emulação**. A navegação para outra aba encerra a sessão.
6. Em **Emulador → Dados**, o painel destaca os sinais recebidos da imagem combinada desde a versão 0.26. Na UI23 combinada, abra **Veículo → Dados de condução** para as viagens. Em **Sport**, toque no relógio direito para alternar entre tensão e temperatura do óleo.
7. O Studio 0.27 permite [analisar registros CAN](docs/TELEMETRIA-5532.md#registros-vagbit-no-studio-027) sem carregar um TAR nem iniciar o QEMU. Em **Emulador → Dados**, selecione **Abrir registro…** para CRTD, VAGbit PQ Event Logger ou PQCSV. O menu **VAGbit · Polo** aparece quando o repositório do MIBridge está na pasta ao lado do projeto.
8. O Studio 0.28 inclui o [leitor direto de eventos VMF](docs/TELEMETRIA-5532.md#leitura-direta-no-studio-028) no núcleo ARM da UI23. Ele pode usar uma segunda fonte para velocidade, rotação, temperatura externa, acessórios e ignição. O painel separa a declaração do arranjo 4 + 4 das leituras recebidas de cada eixo.
9. O Studio 0.30 espera a entrega dos toques pendentes do rádio e do ParkPilot antes de abrir ou retomar a UI23. Os [testes de transferência](docs/INTEGRACAO-NATIVA-UI23.md#transferência-do-visor-e-do-toque) usam uma reconstrução do aplicativo no QEMU. Os TARs originais permanecem intactos.
10. O Studio 0.31 inclui o adaptador de [retomada após um ciclo de energia](docs/INTEGRACAO-NATIVA-UI23.md#retomada-do-lançador-e-prioridade-do-parkpilot). A bancada testa a abertura com o processo já em execução e um pedido de estacionamento durante a partida. O teste do menu comunitário é separado da aplicação reconstruída.
11. No Studio 0.34, o [HMI ARM reconstruído seleciona a UI23 como menu principal](docs/INTEGRACAO-NATIVA-UI23.md#seleção-da-interface-principal). Os testes cobrem a partida já autorizada e a espera pela autorização da central. O teste de partida desse executável usa uma cópia em memória no QEMU. A imagem combinada de comparação continua com o HMI de fábrica.

**O TAR combinado da aba Emulador segue a montagem anterior e é exclusivo do QEMU.** A montagem combina o aplicativo original da 5532, a fonte e parte dos gráficos da UI23.1 com o leitor VMF e o adaptador de visor ARM. As telas integradas são um subconjunto da demonstração UI23.1. O teste usa a interface de fábrica durante o ParkPilot. O TAR gerado exclui o instalador USB e não deve ser usado na central física. A [integração na 187C](docs/UI23-187C-5532-para-Claude.md) ainda está em desenvolvimento.

O gerador local reproduz a [montagem ARM23](docs/TELEMETRIA-5532.md#ensaio-do-cliente-arm-de-exibição). Durante o empacotamento do app, `tools/bundle-arm23.sh` obtém apenas os dois clientes ARM de `emulator/variants/5532-ARM23-pq28-QEMU-APENAS.tar` ou da pasta indicada por `VS_ARM23_MODULES` (`jetta23-vmf` e `arm23-display`). São necessários os dois módulos de referência para gerar a imagem. A leitura e a comparação também funcionam sem os módulos. A emulação precisa do QEMU ARM e RH850, das ferramentas e das bibliotecas locais.

Para incluir os testes de integração com os TARs privados, execute `VS_WORKBENCH_TEST=1 swift test -j 1`. Os testes de inicialização do QEMU são separados. Os TARs, inclusive o gerado, podem conter dados privados da unidade. Guarde-os localmente.

## Interface UI23.1

A [bancada da UI23.1](docs/BANCADA-UI23.md) usa os controles físicos virtuais para mostrar climatização e aquecimento dos bancos em 800 × 480.

| Climatização e som | Bancos e desempenho |
|---|---|
| ![Difusores, pés e para-brisa com 21 e 24 graus](docs/ui23/climatizacao.png) | ![Banco esquerdo no nível 3 e direito no nível 2](docs/ui23/bancos.png) |
| ![Balanço e fader sobre as duas fileiras de bancos](docs/ui23/balanco.png) | ![Monitor Sport com os comandos recolhidos](docs/ui23/sport.png) |

A faixa inferior mostra só as funções ativas. Uma mensagem acima dela confirma cada mudança. Os [jatos de ar](docs/ui23/jatos.gif) acompanham a velocidade da ventilação. Climatização e aquecimento são telas de leitura.

Em **Som → Balanço - Fader**, toque nos bancos ou arraste o ponto azul. Em **Ajustes**, personalize os três painéis da HOME e o nome na tela de inicialização. **Modo de condução** tem um atalho na segunda página do MENU. Veja [como executar os testes e gerar as demonstrações](docs/BANCADA-UI23.md#simulador-interativo-para-navegador) com os recursos da bancada local.

## Versão anterior · UI21

Interface de bancada para a multimídia do Jetta. A UI21 roda como aplicativo ARM dentro do QEMU. O programa desenha em 800 × 480, recebe os toques do controlador virtual e abre o menu diretamente.

**Uso exclusivo no emulador.** Os registros da UI21 citam a versão anterior **5516**. A restauração completa da central ainda precisa de validação.

A [comparação de partida da 5532](docs/BANCADA-UI21.md#resultado-dos-ensaios) usa uma cópia com a UI21 desativada. A compactação do atlas permitiu recuperar o vídeo do programa original nessa cópia. O teste verifica pixels no visor. A execução da UI21 com os serviços da central continua pendente.

## Monitor de desempenho e volume

| Instrumentos no QEMU | Aumento do volume |
|---|---|
| ![Três mostradores com óleo, pressão do turbo e potência](docs/ui21/sport.png) | ![Barra de mídia sobre o cabeçalho](docs/ui21/vol-up.png) |

A UI21 usa os mostradores do conjunto PQ local e oito recursos gráficos conferidos diretamente na 5532. Os três instrumentos exibem uma sequência de demonstração com números e ponteiros sincronizados. A barra de volume usa o tom selecionado em toda a largura da tela. A pausa preserva a posição na faixa. O tempo da animação é experimental. [Ensaios, referências da Volkswagen e pendências para a central](docs/BANCADA-UI21.md).

## Outras telas da UI20

![Menu do Jetta UI20 capturado no QEMU](docs/ui20/01-menu.png)

| Estado do veículo com a barra recolhida | Climatronic |
|---|---|
| ![Jetta e alerta de óleo de demonstração](docs/ui20/state.png) | ![Duas zonas e controles de ventilação](docs/ui20/climate.png) |
| **Manutenção dos pneus** | **Modos de condução** |
| ![Pressões de teste nas quatro posições](docs/ui20/tires.png) | ![Perfis com molduras neutras](docs/ui20/modes.png) |
| **Telefone desconectado** | **Bluetooth** |
| ![Acesso à busca](docs/ui20/phone.png) | ![Busca, pareados e histórico](docs/ui20/bluetooth.png) |

As imagens mostram apenas a área da tela do emulador com dados de demonstração. O aplicativo macOS compõe a barra retrátil. A galeria exclui a área de trabalho, listas pessoais, registros e nomes de aparelhos.

**Ensaio anterior da UI20** · A grade nova apareceu na primeira tentativa em três inicializações consecutivas. O percurso completo registrou 82 quadros. As outras duas partidas verificaram a tela de pneus sem entrada de pressão.

A [UI21](docs/BANCADA-UI21.md) e as prévias anteriores estão documentadas para consulta histórica.

[Galeria e ensaios da UI20](docs/BANCADA-UI20.md) · [Verificação por função](docs/VALIDACAO-MIB2.md) · [Inventário](docs/INVENTARIO.md)

## Prévia HTML anterior · BR7

Depois de clonar o repositório, abra [dist/MIB2-Jetta.html](dist/MIB2-Jetta.html) no navegador para usar o simulador local. O [guia BR7](docs/MIB2-JETTA-BR7.md) descreve a versão anterior.

- Em **Home → Personalizar**, toque em cada posição para alternar os conteúdos. **Trocar disposição** gira os três painéis. As setas do rádio mudam a estação sem sair da Home. A rota da Home acompanha a navegação simulada.
- Em **Ajustes → Inicialização → Nome do perfil**, digite até 18 caracteres e salve. O sistema seleciona a saudação personalizada. Use **Visualizar** para conferir.
- Em **Dados da viagem**, deslize para os lados ou use as setas. Em **Som**, arraste os controles de graves, médios e agudos ou use os botões + e −.
- Em **Ajustes → Cores da tela → Tema do menu**, mantenha o padrão colorido ou escolha uma cor entre 24 tons.
- Em **Veículo**, toque no Jetta ou em **Detalhes** para inspecionar motor, câmbio, pneus, freios, bateria e óleo. Toque no carro na tela de componentes para alternar o aviso da peça selecionada. A lupa amplia a região.
- Em **Veículo → Seleção**, escolha Offroad, Dados da viagem, Treino Think Blue, Estado do veículo, Monitor de desempenho ou ParkPilot. Os setores do ParkPilot alternam entre livre, amarelo e vermelho. **Limpar** reinicia todos.
- Em **Navegação → Bússola**, a vista traseira do Jetta acompanha a direção da rota simulada. O mesmo botão fecha a bússola.
- Em **Ajustes → Climatronic**, ajuste as zonas entre 17 e 26 °C. Os extremos aparecem como LOW e HIGH. Os botões de saída alternam entre frente, pés e para-brisa.

A [publicação da GHF Garage](https://www.instagram.com/p/CtcQ6qLOspN/) orientou o desenho. As vistas do Jetta preto com teto solar e interior bege são ilustrações geradas para o simulador com base no veículo do projeto. A vista transparente é esquemática. As posições das peças são aproximadas e não servem como guia de reparo. As leituras, os sensores, a rota e os alertas são simulados. A tela App-Connect demonstra a interface e não conecta um telefone por USB.

O HTML histórico pode ser aberto separadamente no navegador. Ele fica fora do aplicativo de firmware.

## Linha de comando

```bash
swift run vstudio analyze pacote.tar
```

```bash
swift run vstudio diff original.tar modificado.tar
```

```bash
swift run vstudio extract pacote.tar pasta_saida --png
```

`extract` grava os arquivos em uma pasta vazia, um `SHA256SUMS.txt` conferível com `shasum -a 256 -c`, um `manifest.json` com o SHA-256 do pacote e de cada arquivo, e, com `--png`, as texturas decodificadas. Ele só escreve na pasta escolhida; nunca toca no pacote nem na central.

`vstudio fixture saida.tar` cria um pacote sintético para testes, sem conteúdo da Volkswagen.

## Desenvolver

```bash
swift test
```

- `Sources/StudioCore`: leitura de tar, texturas, compatibilidade, comparação, sinais, projeto e versões. Não depende da interface.
- `Sources/VisteonStudio`: aplicativo SwiftUI.
- `Sources/vstudio`: linha de comando.
- `docs/DESCOBERTAS.md`: pesquisa, evidências e limitações.

Os projetos do editor antigo permanecem em `~/Library/Application Support/Visteon Studio`. O fluxo de TARs não altera esses arquivos.

## Limitações

- O leitor de texturas segue o formato documentado, mas só foi testado com arquivos sintéticos.
- Funções originais, como Rádio e Mídia, aparecem no simulador apenas como destino dos botões.
- Os textos e as telas originais de `opt/hmi` ainda não são extraídos.
- As fontes instaladas no Mac servem para a prévia. Usá-las na central exigiria licença própria.

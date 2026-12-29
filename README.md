# Visteon Studio · Jetta UI23.1

[Diagnóstico da UI23 na 187C 5532](docs/UI23-187C-5532-para-Claude.md) · [Relatórios e registros de teste](tools/jetta_live/evidence/ui23-5532/README.md) · [Integração e telemetria](docs/TELEMETRIA-5532.md)

A versão [Discover Pro para o Jetta](docs/BANCADA-UI23.md) roda no emulador ARM e no navegador. O painel de teste simula os botões físicos. O visor de 800 × 480 confirma cada ajuste de climatização e aquecimento. A indicação dura quatro segundos, ou 1,6 segundo ao desligar o último banco.

O proprietário confirmou que a Visteon do Jetta já usa o **SW 5532**. A variante do barramento CAN da central ainda precisa ser confirmada. O TAR **5532 LS** guardado no Mac contém a interface original. A **UI23.1** é uma versão de bancada sem instalador para a central. [Identificação dos arquivos e histórico](docs/HISTORICO-MIB2.md). O [cliente ARM de leitura](docs/TELEMETRIA-5532.md) foi testado no QEMU com os serviços da 5532 LS. No perfil UI23 + 5532, o Studio apresenta quadros ARM e encaminha os toques. A tela original assume a exibição durante a ré. A entrada de vídeo e a saída de áudio físicas continuam sem validação.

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

## Testar a UI21

1. No Mac com a bancada local preparada, execute `sh make-mib2.sh` na raiz do projeto e abra `dist/Visteon Studio MIB2.app`.
2. Em **Emulador**, selecione **Jetta UI21 · ARM / QEMU**. Para testar os pneus, ative **Personalizar → Vídeo → Simular pressão dos pneus (PSI)** e clique em **Iniciar**. Sem essa opção ou uma entrada de teste, a tela indica que a pressão está indisponível. O caminho da variante e as dependências estão no [guia de bancada](docs/BANCADA-UI21.md).
3. Deslize a grade para a esquerda e abra **Manutenção**. Em **Sport**, toque no centro de um mostrador para escolher o fundo e na legenda para percorrer leituras. Em **Ajustes**, arraste a lista para ver as opções restantes.
4. Use **Volume − / Mudo / +** e observe a barra no topo. O volume controla a mídia local do aplicativo. O botão TUNE continua separado.

O repositório contém o código, os testes e a documentação. Os binários locais do QEMU, os arquivos da central, as imagens de disco e o atlas de laboratório são pré-requisitos externos. O aplicativo do Mac e a variante ARM de testes têm funções distintas. A prévia HTML pode ser aberta separadamente.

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

Para montar a versão MIB2 no macOS com o Swift instalado, execute `./make-mib2.sh` e depois `open "dist/Visteon Studio MIB2.app"`. O script verifica a integridade do HTML antes de empacotá-lo.

Os firmwares, as dependências externas em `third_party`, os binários pré-compilados do emulador e as saídas de laboratório ficam fora do repositório. A prévia HTML pode ser aberta sem esses arquivos.

## Aplicativo de análise

```bash
./make-app.sh
```

```bash
open "dist/Visteon Studio.app"
```

Para importar um firmware, use Importar firmware ou arraste o `.tar` para a janela. O arquivo é só lido. Na tela Comparação, o arquivo arrastado entra como pacote modificado.

## O que faz

| Tela | Função |
|---|---|
| Central | Identidade da unidade e auditoria do projeto |
| Editor | Telas, elementos, ícones, cores, tipografia, temas e transições |
| Simulador | Interface interativa com sinais do CAN simulados |
| Inicialização | Tela de abertura, com texto ou imagem |
| Firmware | Análise do pacote e compatibilidade |
| Recursos | Texturas e arquivos, com teste de substituição |
| Comparação | Diferenças entre dois pacotes, com partes críticas marcadas |
| Versões | Cópias do projeto e do firmware, conferidas por SHA-256 |
| Recuperação | Etapas exigidas antes de qualquer gravação real |
| Viabilidade | O que é possível, condicional ou sem evidência |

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

`extract` grava os arquivos em uma pasta vazia, um `SHA256SUMS.txt` conferível com `shasum -a 256 -c`, um `manifest.json` com o SHA-256 do pacote e de cada arquivo, e, com `--png`, as texturas decodificadas. Ele só escreve na pasta escolhida; nunca toca no pacote nem na central. O mesmo existe no app, em Recursos → Extrair.

`vstudio fixture saida.tar` cria um pacote sintético para testes, sem conteúdo da Volkswagen.

## Desenvolver

```bash
swift test
```

- `Sources/StudioCore`: leitura de tar, texturas, compatibilidade, comparação, sinais, projeto e versões. Não depende da interface.
- `Sources/VisteonStudio`: aplicativo SwiftUI.
- `Sources/vstudio`: linha de comando.
- `docs/DESCOBERTAS.md`: pesquisa, evidências e limitações.

O projeto em edição e as versões ficam em `~/Library/Application Support/Visteon Studio`.

## Limitações

- O leitor de texturas segue o formato documentado, mas só foi testado com arquivos sintéticos.
- Funções originais, como Rádio e Mídia, aparecem no simulador apenas como destino dos botões.
- Os textos e as telas originais de `opt/hmi` ainda não são extraídos.
- As fontes instaladas no Mac servem para a prévia. Usá-las na central exigiria licença própria.

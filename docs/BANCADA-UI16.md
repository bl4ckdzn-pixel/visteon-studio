# Jetta UI16 no QEMU

O botão **Jetta UI16 • ARM** usa o arquivo local `emulator/variants/5532-passat-b8-UI16-JETTA-BR10-QEMU-APENAS.tar`. O executável do 5532 continua como base. A biblioteca do projeto desenha a interface no framebuffer. O app Mac necessita do repositório local, do QEMU e da variante. A prévia HTML funciona separadamente.

Esta versão serve para avaliação visual e de interação. Não é um pacote de atualização. O backup indicado pelo proprietário permanece separado. Consulte o [histórico da 5532](HISTORICO-MIB2.md).

## Uso

- Em **Ajustes**, use a seta superior para percorrer as três partes da lista. Em **Unidades**, escolha CV ou kW, Nm ou kgfm, km ou mi. A opção de distância também afeta velocidade, autonomia, consumo por litro e navegação. O Studio guarda as unidades para a próxima sessão.
- Em **Sport**, toque no centro para escolher o fundo. Toque em **Leituras** para escolher uma das dez grandezas. A legenda avança pelas grandezas disponíveis. A potência usa CV por padrão. O torque do QEMU é uma estimativa a partir de potência e rotação. A entrada externa da prévia precisa de um valor numérico em `torqueNm`. Sem ele o instrumento fica sem leitura.
- **Mídias** usa arquivos escolhidos no Mac. O programa recebe comandos de volume, três bandas, balanço, reprodução e posição. O fader é apenas visual na saída estéreo. A identificação da faixa e a fila local ficam no Mac. Nenhum arquivo de áudio foi alterado.
- **Menu** volta à grade. **Power** alterna o relógio de espera e a última tela. No QEMU o relógio usa os recursos da 5532 e parte da hora do Mac na inicialização. Não desliga fisicamente o equipamento.
- Em **Veículo → Seleção** estão Offroad, viagem, Think Blue, estado do veículo, monitor e ParkPilot. Sete toques na versão em **Ajustes → Sistema** liberam a simulação da sessão. O mapa é uma demonstração offline. Os sensores, os dados do veículo e o rádio são simulados.

## Origem e limites da comparação

O HTML é a referência visual. O processo em `tools/b8/colab/render_ui16.py` exporta componentes em 800 × 480 com Playwright. O empacotador `tools/b8/pack_ui16.py` separa título, linhas, corpo, rodapé e estados variáveis dos controles. O código em `HTMLControls.h` recompõe as camadas e processa os toques no ARM. A barra superior usa a hora e o modo correntes. A interface da bancada não executa JavaScript dentro da central.

As comparações usam o português do Brasil e o tema inicial. A referência e os componentes vêm do mesmo HTML. O teste confere a reprodução do layout, não a autenticidade de um firmware VW. A região do relógio, de 100 × 42 pixels, é excluída porque os instantes de captura são diferentes. A barra superior restante entra na comparação. A lista de Ajustes avança por páginas no ARM e rola no HTML.

Os ícones mapeados em `tools/b8/pq-icons.json` vêm da referência local MIB2 PQ P0478T, que inclui modificações de terceiros. As marcas do App-Connect, os elementos do relógio e os segmentos do ParkPilot são da exportação 5532. A origem de cada elemento do sistema completo não foi certificada pela Volkswagen.

O ARM ainda tem composição própria em Home, dados de viagem, mostradores, mapa, Climatronic, personalização e parte do menu Veículo. A galeria do HTML tem mais opções de abertura e de perfil. Idiomas secundários, recolhimento da barra, animações e arraste não têm equivalência completa. As páginas compiladas em português não trocam todos os textos com o idioma. O estado da faixa ativa e os controles de áudio dependem do app Mac. O App-Connect da UI16 abre telas informativas e não inicia projeção real. Não houve ensaio de áudio físico, Bluetooth, CarPlay ou barramento do carro nesta versão.

## Reprodução

Com a base e os recursos locais disponíveis, preserve as variantes anteriores. O script de montagem recusa sobrescrever arquivos. Para o processamento gráfico use a sessão dedicada do Colab, sem enviar a imagem da central. A exportação requer Playwright, Chromium, Pillow e NumPy. A compilação local da bancada depende do projeto Swift e das bibliotecas ARM já preparadas.

- `tools/b8/preview16.c` exercita rotas, leituras, teclas, unidades, mapa, áudio e os oito setores com AddressSanitizer e UndefinedBehaviorSanitizer.
- `tools/b8/verify_ui16.c` grava os estados do renderizador em `preview/`. Execute `python3 tools/b8/colab/match_controls.py caminho/para/widgets.zip` no diretório de trabalho do renderizador. A matriz inclui 16 páginas e estados iniciais, 4 guias, 21 combinações sincronizadas das três bandas e 101 volumes.
- No Mac, `VS_B8=1 swift test -j 1 --filter testB8TouchRoutes` grava as capturas da VM em `docs/b8-lab/qemu16/`. Use `python3 tools/b8/colab/compare_ui16.py docs/b8-lab/qemu16 caminho/para/widgets.zip` para conferir 11 estados diretamente no ARM.

## Resultado da comparação

No arquivo ARM registrado no histórico, as 142 comparações do renderizador e as 11 comparações das capturas do QEMU com os recursos do HTML não apresentaram diferenças fora da área da hora. As 11 capturas da VM cobriram as três posições da lista de Ajustes, Unidades, Mídias sem faixa, Telefone desconectado, App-Connect, equalizador centralizado, graves em +1, balanço centralizado e volume inicial. A conferência não mede som, latência, gestos, idiomas secundários ou trânsito de dados físicos.

# Teste local da Jetta UI17

O painel Emulador oferece duas opções. O modo HTML interativo abre o mesmo documento do MIB2 Studio no WebKit, com dados de demonstração. Os atalhos inferiores usam as rotas do documento. Em ARM / QEMU, o Mac exibe os quadros da aplicação ARM e envia os toques à máquina virtual. Para alternar durante uma emulação, pressione Parar.

No modo ARM, a variante local fica em `emulator/variants/5532-passat-b8-UI17-JETTA-BR10-QEMU-APENAS.tar`. O ZIP do app contém o HTML e depende do projeto local para abrir a variante no QEMU. Essa variante serve exclusivamente para emulação. O [histórico](HISTORICO-MIB2.md) identifica o backup 5532 em separado.

## Conferência

- No WebKit, execute `swift tools/b8/colab/verify_ui17.swift` na raiz do repositório após montar o app. O teste usa preferências temporárias. Verifica navegação, recolhimento da barra, fundos e grandezas, Home, mapa e cores.
- No ARM, abra Veículo, toque no carro para inspecionar os componentes ou use Seleção para abrir o monitor. Toque no centro de um instrumento para trocar o fundo e em Leituras para trocar a grandeza.
- A exportação visual e a conferência do renderizador usam os scripts da UI16 atualizados. O comparador de 142 casos cobre ajustes e controles já mapeados e ignora a hora. Ele não mede a animação nem comprova equivalência geral.
- A lista de Ajustes é paginada na bancada ARM. O mapa, a Home, algumas telas de Veículo e a animação entre páginas ainda têm implementação própria. O seletor de leituras usa a ordem do HTML e converte cada escolha para o índice de telemetria do ARM.
- As imagens dos ícones seguem os arquivos de referência do projeto. A origem de cada recurso está descrita na [documentação da UI16](BANCADA-UI16.md). A aparência na central física ainda precisa de validação.

## Resultado no Mac

A carga inicial com o arquivo gráfico descompactado falhou ao abrir o dispositivo de vídeo. A bancada UI17 monta uma cópia compactada e a descompacta em segundo plano no ambiente virtual. A execução direta do QEMU abriu o vídeo em 800 × 480 e registrou `VST-B8: READY`. A tela do código antifurto permaneceu em primeiro plano. A sequência de navegação dentro dessa VM ficou pendente. Nenhum código foi informado.

O teste do WebKit integrado passou, assim como o teste do renderizador em C com sanitizadores no Colab. O comparador conferiu 142 estados sem diferenças fora da hora. Esses testes são independentes da inicialização do firmware.

## UI17.1 no Mac

Na sessão do app com a UI17, a página 249 já tinha um quadro do rádio enquanto a janela ainda exibia o indicador de carregamento. A descompactação dos recursos ocorre em paralelo e o rádio parado pode deixar de gerar novos quadros. Um passo de TUNE no emulador gerou o segundo quadro. O registro confirmou a abertura do menu e a navegação até Ajustes e Cores da tela.

A UI17.1 exibe o primeiro quadro visível sem aguardar a abertura do menu. Enquanto o rádio virtual permanecer na página 249 aguardando os recursos, o app solicita novos quadros com passos alternados de TUNE. O primeiro ocorre após 8 segundos de rádio parado. Há no máximo seis tentativas, que podem alterar a frequência simulada. A recuperação termina quando os recursos ou o painel ficam prontos. Para testar a lógica, execute `swift test -j 1 --filter RadioFrameTests`.

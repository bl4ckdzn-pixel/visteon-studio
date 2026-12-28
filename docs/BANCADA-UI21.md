# Jetta UI21 no emulador ARM

**A 5516 está instalada no Jetta. A 5532 LS é o backup de referência.** O proprietário confirmou essas duas informações. A UI21 funciona no QEMU do Mac. O arquivo da bancada não serve para atualizar ou recuperar a central física.

## Como experimentar no Mac

1. Abra o **Visteon Studio MIB2** versão **0.21.0** no Mac que contém a pasta local do projeto e as dependências do QEMU. Se uma versão anterior estiver rodando, pare a emulação antes de iniciar a nova.
2. Em **Emulador**, escolha **Jetta UI21 · ARM / QEMU** e pressione **Iniciar**. Na segunda página da grade, abra o monitor de desempenho.
3. Observe óleo, pressão do turbo e potência em CV. O ciclo se repete automaticamente. O toque no centro escolhe o fundo. Deslize verticalmente em um instrumento ou toque nas setas de seleção para trocar a leitura. As setas do título alternam com o cronômetro.
4. Use os controles **Volume − / Mudo / +** abaixo do visor. Confira se a barra de ponta a ponta acompanha a cor do tema e se o título continua legível. Em **Ajustes → Cores da tela**, altere o tom e repita. O TUNE continua separado.
5. Em **Mídia**, escolha uma faixa local, deixe avançar e pause. O tempo e a posição devem permanecer parados. Arrastar a barra com a faixa pausada define um novo ponto de retomada.

## O que foi implementado

| Área | Comportamento e limites |
|---|---|
| Desempenho | As faces e o ponteiro vêm do conjunto PQ P0478T existente no projeto. O renderizador usa a resolução de origem, a mesma referência de centro para a rotação e a leitura numérica e suavização nas bordas. A demonstração é acelerada. As variações de temperatura, carga e velocidade são fictícias e ficam no Sport. |
| Volume | A barra ocupa os 800 pixels da tela. O preenchimento usa o tom ativo e o trilho permanece cinza. Oito recursos de origem conferidos pixel a pixel com a 5532 fornecem os segmentos e os ícones. A largura e a cor são personalizações desta versão. A animação dura 160 ms e a indicação some 2,5 s após o último comando. Esses tempos são experimentais. |
| Mídia | O app guarda a posição da faixa antes da pausa e usa o relógio do reprodutor quando ele volta a avançar. Os comandos afetam o reprodutor local. A interface não muda o volume do sistema macOS. |
| Outras animações | As transições de página e barra no Mac ainda usam 300 ms. A busca de telefone usa a sequência de 23 quadros disponível na galeria local, com intervalo de 50 ms. Os tempos de fábrica continuam sem medição. |

O [manual do Golf, figura 53](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-golf/my-2017_5gm-012-766-af.pdf#page=77) descreve os três instrumentos, a seleção vertical e a passagem para o Laptimer. O [manual da Composition Touch R 340G](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-novo-polo/Polo_MY%2022_22A.5B1.POL.66%20-%20Manual%20de%20instru%C3%A7%C3%B5es.pdf#page=148) descreve o controle giratório e o mudo. O [vídeo do Canal TechVW](https://www.youtube.com/watch?v=WbxAQ3TMc7Y) menciona na descrição a mudança de 5516 para 5532. Nenhuma dessas referências permitiu cronometrar toda a sequência de volume da 5532. O teste local com a interface original parou na tela antifurto, sem contorná-la.

## Verificação da 5532 LS

A conferência somente de leitura encontrou 3.749 entradas, `CUSTM_PQ=5532`, `PACK_TYPE=VW_PQ_PSS` e `CODINGS=0`. O SHA-256 do backup permanece `7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f`. O arquivo está preservado fora do Git. Ele é um pacote de atualização e a restauração integral da central do Jetta ainda não foi demonstrada.

O arquivo de teste do QEMU tem 884 entradas. Seu SHA-256 é `3b087e56c0e6aff741ff638faaec86b8658a5f50d9903d1ef60d4bf3bb834528`. O executável ARM e seus recursos somam 96.083.254 bytes em disco. Essa soma não mede o pico de RAM.

| Conferência | Resultado |
|---|---|
| Núcleo, VIP, áudio, CarPlay, câmera | Os arquivos kernelImage, vipImage.bin, audio_proc, carplayd e camera coincidem byte a byte com a referência. A partida da bancada executa diretamente a tela ARM e não inicia a pilha normal de serviços. |
| Sons | Seis arquivos WAV coincidem integralmente, incluindo os cinco toques. O caminho de áudio até os alto-falantes não foi testado. |
| Interface e inicialização | O laboratório altera a partida e exclui o programa de interface original e a pasta com 2.862 entradas gráficas. O pacote de teste não tem os componentes de atualização da 5532. |
| Volume de outras fontes | O teste cobre mídia e mudo. A 5532 também contém ícones específicos de telefone, navegação, voz, informações e anúncios de trânsito. Cada um depende do contexto de áudio fornecido pela central. |

## Por que ainda não há instalador

A ficha local identifica **Visteon 6RF035187C, HW 557**. O proprietário confirmou a 5516. A variante do barramento na própria unidade ainda não foi lida. O perfil local usado para o visor ARM é HS. Para os ensaios comparativos da 5532 LS, usei cópias temporárias do perfil com LS. A configuração do carro permanece desconhecida.

- A configuração do pacote 5532 LS habilita cinco grupos de atualização, incluindo kernel, bootloader, processador veicular, Bluetooth e middleware. A atualização 5532 intacta não inclui a UI21 e não é uma imagem completa da 5516.
- A partida da 5532 faz referência a `camera`, `vmf`, `hal_init` e `pwr_agent`. A partida independente do monitor de teste termina em `jetta21`. Deixar os executáveis originais no disco não garante que os serviços sejam iniciados.
- O exportador de recursos gráficos do Studio substitui arquivos em `opt/gresfiles`. A lógica de toque, os cálculos dos instrumentos e a reprodução de mídia dependem de código que esse exportador não transfere para a central.

## Resultado dos ensaios

| Ensaio no Mac | Evidência e limites |
|---|---|
| UI21 ativa no QEMU | Os dois testes específicos passaram. O roteiro registrou 82 etapas de navegação. O outro teste capturou 240 quadros em 11,49 s e confirmou a sequência de volume de 65% para 70%, retorno a 65%, mudo e restauração em 65%. |
| Reprodução | O teste com áudio local verificou a pausa, a retomada e o deslocamento para 6 s durante a pausa. As duas suítes Swift registraram 49 testes aprovados, 8 ignorados e nenhuma falha. |
| 5532 intacta e 5532 com os arquivos da UI21 inativos | A segunda imagem preservou o conteúdo de 3.744 entradas originais. O programa e três recursos da UI21 foram adicionados sem permissão de execução, em uma árvore separada. Os cinco itens excluídos correspondem a `config.txt`, `u-boot.bin`, ao diretório `script` e a seus dois scripts. |
| Partidas com perfil LS | Nas duas imagens, o programa original iniciou e registrou a página antifurto 232. Também houve o evento 249 e avisos de fila cheia na comunicação com o processador veicular. O evento 249 não comprova acesso ao menu. A operação completa continua sem validação. |
| Verificador | Quatro testes com arquivos sintéticos passaram. Foram exercitados os erros de textura, mudança de início, ativação indevida de executável, alteração da interface original e inclusão de arquivos de instalação. |

Na primeira tentativa, com os recursos juntos e sem compactação, o registro indicou a página 232, mas a abertura de `/dev/fb0` falhou e a captura veio preta. Compactar o atlas de 90.948.418 para 12.858.043 bytes permitiu ao programa original abrir o vídeo novamente. A imagem ARM de 800 × 480 mostrou o pedido de código antifurto, sem entrada de credenciais. O verificador compara o conteúdo do atlas após descompactação com o da UI21 ativa. A verificação de vídeo exige pixels acesos.

A verificação automatizada contou 30.319 pixels iluminados em cada quadro. Os hashes RGB dessas duas capturas diferem. Em um par de capturas independentes, os 384.000 pixels coincidiram. Não há evidência de equivalência em outras telas ou durante uma animação.

A comparação mede apenas a partida do programa original com espaço adicional ocupado no sistema de arquivos emulado. Não mede a memória livre na central nem exercita duas interfaces ao mesmo tempo.

| Instrumentos da UI21 | Volume de mídia |
|---|---|
| ![Mostradores com leituras simuladas](ui21/sport.png) | ![Volume com o tema azul](ui21/vol-up.png) |

## O que falta para um teste físico

1. **Integração da interface.** Integrar a nova tela ao ciclo normal de serviços da unidade com uma solução suportada para o hardware identificado. Conservar a interface original como caminho de recuperação. Validar toque, botões, encoder, comando do volante, câmera e prioridade da ré.
2. **Dados e áudio.** Receber e validar as leituras reais do veículo, incluindo a indisponibilidade de cada sinal. O volume precisa ser sincronizado com a fonte ativa, amplificador, mudo, chamadas e avisos. Verificar limite ao ligar e ajuste por velocidade quando disponíveis. Ensaiar rádio, USB, Bluetooth, projeção pelo telefone e retorno de uma chamada.
3. **Desempenho e energia.** Medir memória, armazenamento, tempo de quadro, partida, suspensão, retomada e desligamento em uma unidade de bancada compatível. Validar com dados ausentes e diferentes perfis de veículo.
4. **Atualização e retorno.** Conferir revisão e variante de barramento, validar uma cópia recuperável da própria unidade e testar a restauração em bancada. A entrega para a central exige pacote específico do equipamento e procedimento de atualização validado.

O próximo ensaio físico útil é comparar o funcionamento normal de uma unidade de bancada compatível com o protótipo, sem instalar o arquivo do QEMU no Jetta.

## Reprodução da bancada

O ZIP do aplicativo usa o diretório local do projeto e as dependências privadas do emulador ARM e RH850. O clone isolado não contém os binários, o atlas ou o backup. O pacote UI21 termina em `QEMU-APENAS.tar`.

1. No ambiente gráfico privado, reúna os mesmos fontes, cabeçalhos e atlas usados na [bancada UI20](BANCADA-UI20.md). Inclua as cinco imagens locais do conjunto PQ com os nomes `1709.png`, `1764.png`, `1751.png`, `1750.png` e `1753.png`. Execute `python3 tools/b8/colab/build_ui21.py` com libpng e ziglang 0.13. O programa verifica dimensões, testa o renderizador com sanitizadores de memória e comportamento indefinido e produz `jetta21`.
2. No Mac, use `LAB` para apontar para a pasta com `jetta21`, `font.raw`, `arm.raw` e `ui_assets.h`. A montagem local usa Python 3.11 ou posterior, Pillow, a galeria 5532 local e a base de bancada. O script rejeita arquivos de saída existentes. Se a variante já estiver pronta, inicie pela verificação.
3. Execute os testes com o QEMU local livre. A opção de captura grava somente o visor com instrumentos simulados em uma pasta ignorada pelo Git.

```sh
python3 tools/build_jetta_display.py \
  emulator/variants/5532-redesign-QEMU-APENAS.tar "$LAB" \
  emulator/variants/5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar

python3 tools/verify_jetta_5532.py
python3 tools/test_verify_jetta_5532.py
python3 tools/probe_jetta_5532.py
python3 tools/check_5532_video.py
sh make-mib2.sh
swift test -j 1 --filter testPauseHoldsRenderedFrameAndResumes
VS_SPORT21=1 VS_SPORT_CLIP=1 VS_B8=1 swift test -j 1 --filter testB8TouchRoutes
VST_TIRE_PSI=32,33,31,32 VS_B8=1 swift test -j 1 --filter testB8TouchRoutes
```

A sequência de teste varia a carga e a velocidade apenas no renderizador Sport da UI21. O código guarda o fundo sem ponteiros, atualiza cada leitura e calcula a posição do ponteiro com a mesma amostra. A conversão de unidades só muda o valor exibido. Não há gravação de dados na rede do veículo.

A verificação local abre os arquivos apenas para leitura, confere o SHA-256 de referência, decodifica os oito recursos de volume do pacote original, compara os sons e valida se a inicialização aponta para o programa de bancada. Seu resultado nunca autoriza instalação física.

O teste opcional de vídeo prepara ou confere `5532-OEM-UI21-COMPACTA-QEMU-APENAS.tar`. Ele usa uma cópia LS do perfil do emulador e um arquivo novo de estado do processador para cada partida. Lê um quadro da referência e outro da cópia com a UI21 desativada. Confere o formato, conta os pixels iluminados e registra o SHA-256 do quadro sem guardar os dados de tela no relatório. Não envia teclas nem toques. O cursor pode mudar de fase entre as capturas.

# Discover Pro no Jetta · UI23.1

No Visteon Studio MIB2, abra **Emulador → MIB2.5 Discover Pro · ARM / QEMU → Discover Pro • UI23.1 → Iniciar**. Pare a sessão em andamento antes de trocar a variante. A imagem UI23 usa os recursos da bancada local 5532 e serve exclusivamente para simulação em 800 × 480. A prévia HTML anterior e a opção Original continuam disponíveis separadamente.

## Conferência visual

- Em **MENU → segunda página → Imagens**, confira as quatro vistas do Jetta, a rotação, o ajuste de tamanho e a apresentação. A ilustração do Golf no [guia Discover Pro, página 167](https://volkswagen-forest.jp/wp-content/themes/www.volkswagen-forest.jp.v.1.4/assets/pdf/9inch.pdf#page=169) corresponde ao visualizador.
- Em **Veículo → Ajustes → Modo de condução**, selecione um perfil e confira a personalização de Individual. A seleção e os dados de bordo são simulados.
- Em **Estado do veículo**, o Jetta fica à direita e o aviso à esquerda. A posição foi adaptada da [figura QM8007 do guia do Arteon](https://www.volkswagen.co.jp/idhub/content/dam/onehub_pkw/importers/jp/pc/after_service/owner/pdf/userguide/Arteon_web.pdf#page=34). O desenho do sedã é específico desta bancada.
- Em **Sport**, confira pressão do turbo, potência e força G. Os dígitos inteiros aparecem sem preenchimento à esquerda. Os segmentos são desenhados pelo emulador. Os textos usam a VWThesis MIB Regular do conjunto local.
- Nas telas com barra retrátil, aguarde três segundos. Movimente o cursor ou toque no rodapé para expandir a barra. Um botão visível responde no primeiro clique, mesmo com a barra recolhida.

## Climatização e bancos

Com o rádio, o mapa ou outra página aberta, use os botões físicos simulados abaixo da central. A indicação permanece por quatro segundos a partir do último ajuste. Alternar entre climatização e aquecimento preserva a página de origem. As duas telas ignoram toques, inclusive nos locais do antigo menu inferior.

- **Climatização** usa a vista frontal do Jetta com as temperaturas nos cantos. As setas saem dos difusores do painel, da base do para-brisa e das saídas dos pés. A velocidade e o alcance acompanham a ventilação nas sete combinações. A faixa de 46 pixels indica ventilação, A/C, AUTO e SYNC. Os ícones de recirculação e dos dois desembaçadores ficam em cinza quando inativos e em âmbar quando ativos. Desligar apenas o A/C mantém a ventilação. Com o ventilador desligado, os jatos somem e as temperaturas ficam em cinza.
- **Aquecimento** mostra apenas os dois bancos dianteiros. Cada botão percorre os níveis 3, 2, 1 e desligado. Os nomes ficam nos cantos da faixa de 50 pixels. Os ícones dos bancos e as três barras de cada lado indicam a intensidade, sem números. Ao desligar o último banco, a central volta imediatamente à página anterior.

A [foto da central do Golf 7.5](https://autobum.ba/detalji-artikla/130734) orientou o formato das setas de ar. O manual brasileiro do Passat descreve as [cores e a sincronização das zonas](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-passat/Passat%20MY%202019.pdf#page=138) e os [níveis de aquecimento](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-passat/Passat%20MY%202019.pdf#page=141). A duração, o enquadramento dos bancos, a posição das temperaturas e a faixa sem botões são adaptações para o Jetta. O modo AUTO usa uma temperatura interna simulada de 22 °C.

## Conferência com vídeo e adaptações do Jetta

- O [Golf 7.5 com Discover Pro](https://www.youtube.com/watch?v=izsYRkn0okY&t=52s) orienta a grade do MENU, a disposição das seis memórias do rádio, a escolha de fonte e os [dados de condução](https://www.youtube.com/watch?v=izsYRkn0okY&t=140s). Em **Desde o abastecimento**, a largura do Jetta passou de 304 para 336 pixels. As outras duas memórias mantêm a largura anterior.
- O [Passat B8](https://www.youtube.com/watch?v=lpcnutabAnA&t=731s) orienta o estado do veículo, a lista de seleção, [Consumidores de conforto](https://www.youtube.com/watch?v=lpcnutabAnA&t=751s), Offroad e cronômetro. A versão do Jetta omite o botão Start-stop e a área de toque correspondente. O [manual brasileiro do Jetta 2019](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-novo-jetta/Jetta%20MY%202019.pdf#page=34) usa “Consumidores de conforto” na lista de funções do sistema Infotainment.
- O monitor Sport mostra [três instrumentos com setas](https://www.youtube.com/watch?v=lpcnutabAnA&t=807s). [Em repouso](https://www.youtube.com/watch?v=lpcnutabAnA&t=817s), o central aumenta de tamanho. O Studio recolhe também a barra inferior. O quadro bruto do QEMU mostra a barra antes da animação feita pelo Mac.
- Os vídeos mostram versões e mercados diferentes. As telas sem quadro correspondente usam o guia e o desenho do simulador. Exemplos incluem os controles exclusivos da bancada, a telemetria simulada e a personalização das fotos do Jetta.

## Simulador interativo para navegador

Depois de preparar os recursos locais com o comando de verificação abaixo, execute `python3 tools/b8/build_web23.py dist/Discover-Pro.html --demos`. Para outra pasta de recursos, informe `--assets`. A opção `--demos` também cria `Climatizacao.html` e `Aquecimento.html` na pasta de saída. O primeiro percorre 24 situações. O segundo começa na sequência dos bancos.

Cada arquivo inclui o renderizador em WebAssembly e os recursos necessários para executar a interface localmente no Safari ou Chrome. Aceita clique, toque, arrasto, rolagem e pressão longa. A mídia USB permite escolher áudio local. O navegador não acessa o Bluetooth nem os serviços do veículo. A galeria opcional `Comparativo.html` reúne capturas das duas versões.

## Validação local

A pasta privada `emulator/b8-lab/ui23` contém o atlas, o arquivo da fonte e as tabelas da bancada. O script aceita outro caminho em `VST_UI23_LAB`. A montagem também usa os PNGs locais de `emulator/mib-reference/skin1-images-reference-png` e o backup 5532 verificado. A opção `--check` executa a verificação do renderizador sem substituir o TAR. A compilação ARM requer o Zig e a base `5532-redesign-QEMU-APENAS.tar`. Sem argumentos, o script preserva qualquer variante UI23 já existente.

```sh
tools/b8/build_ui23.sh --check
swift test --filter 'MIBInputTests|RadioFrameTests|JettaPlaybackTests'
VS_B8=1 VS_UI22_MEDIA=1 \
  VS_B8_IMAGE="$PWD/emulator/variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar" \
  swift test --skip-build --filter PassatB8Tests.testB8TouchRoutes
```

Para testar apenas a sequência de climatização e bancos, acrescente `VS_B8_HEAT=1` às variáveis do último comando. As capturas de toque ficam em `docs/b8-lab/qemu23`. Os recursos originais e as imagens ARM permanecem na máquina da bancada.

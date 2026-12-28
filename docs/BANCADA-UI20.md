# Jetta UI20 no emulador

A versão 0.20.0 abre a grade do Jetta em um aplicativo ARM independente. O QEMU executa a imagem de teste em 800 × 480. O Mac envia os toques e os comandos do painel, exibe os quadros e anima a barra inferior. A prévia HTML continua disponível em um modo separado.

**Exclusivo para bancada.** Esta imagem não tem instalador para a central física. O [histórico](HISTORICO-MIB2.md) distingue o arquivo 5532 LS preservado no Mac do registro anterior de SW 5516. A compatibilidade com a unidade do veículo continua em aberto.

## Como testar no Mac

1. Abra o Visteon Studio MIB2 e entre em **Emulador → Jetta UI20 · ARM / QEMU**.
2. Para ver pressões fictícias, abra **Personalizar → Vídeo** antes de iniciar e marque **Simular pressão dos pneus (PSI)**. O controle começa desmarcado. Feche Personalizar e clique em **Iniciar**.
3. Deslize a grade para a esquerda ou toque na seta à direita. Entre em **Manutenção → Pneus**. A dianteira fica para cima. O lado esquerdo da imagem corresponde ao lado esquerdo do veículo.
4. Pare a sessão, desmarque a simulação e inicie de novo. As quatro leituras devem virar traços. O indicador cinza não informa que a pressão está correta.

| Quatro pressões simuladas | Sem leituras individuais |
|---|---|
| ![Quatro posições com linhas até os pneus e números em PSI](ui20/tires.png) | ![Pressão individual indisponível, sem zeros fictícios](ui20/boot-tires.png) |

A variável opcional `VST_TIRE_PSI` recebe quatro inteiros de zero a 99, na ordem dianteiro esquerdo, dianteiro direito, traseiro esquerdo e traseiro direito. Um zero explícito é uma leitura de teste. Um conjunto incompleto ou inválido deixa a pressão indisponível. A UI20 não recebe dados CAN, não calcula valores a partir de um aviso de pneus e não fornece recomendações de calibragem.

## O que conferir

| Na tela | Interação |
|---|---|
| ![Home com navegação, rádio e telefone](ui20/widgets.png) | **Home** · Toque nas setas do rádio para sintonizar. Personalizar permite escolher outro conteúdo e Trocar disposição alterna as posições. |
| ![Monitor com três instrumentos](ui20/sport.png) | **Sport** · Toque no centro para escolher o fundo de um instrumento. As setas acima e abaixo e os gestos verticais alternam as leituras em sentidos opostos. As unidades ficam em Ajustes. |
| ![Estado do veículo com barra recolhida](ui20/state.png) | **Veículo** · Aguarde três segundos sem mover o ponteiro. A barra deve recolher preservando a proporção do carro e o piso deve chegar até a barra. |
| ![Think Blue com escala azul](ui20/think-blue.png) | **Seleção → Treino Think Blue** · Confira o consumo, a escala azul e o indicador central. |
| ![Ajustes em lista](ui20/system.png) | **Ajustes** · Deslize a lista. Abra Bluetooth ou role até Climatronic e depois volte pela seta. |
| ![Controle das duas zonas](ui20/climate.png) | **Climatronic** · Confira as saídas de ar, a temperatura por lado e os comandos ON/OFF, A/C e SYNC. |
| ![Perfis com contornos neutros](ui20/modes.png) | **Modos** · Mude a cor do sistema e confira se as molduras permanecem neutras. |

### Telefone e privacidade

A organização de Telefone e Bluetooth segue a referência do [manual Volkswagen de Composition Media e Discover Media](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-amarok/my23/Composition_Media_e_Discover_Media_181.5B6.DMP.66_Manual_de_instrucoes_do_radio.pdf#page=52). As telas de busca, pareados e histórico consultam o Bluetooth do Mac quando o usuário solicita. O histórico lista até 20 dispositivos recentes do macOS. A consulta não faz pareamento nem comprova conexão com o Jetta ou projeção CarPlay.

| Telefone desconectado | Ajustes → Bluetooth |
|---|---|
| ![Telefone com opção de buscar aparelhos](ui20/phone.png) | ![Menu de busca, aparelhos pareados e histórico](ui20/bluetooth.png) |

O teste automático verifica o destino de cada toque. Os resultados do Bluetooth ficam na camada do Mac, fora das capturas. As imagens publicadas vêm de uma lista fechada de quadros do QEMU, compostos com a barra pelo mesmo componente do app. Os dados, o mapa e o horário são de demonstração.

### Movimento e fidelidade

A busca pode usar os 23 quadros da animação de conexão da 5532 guardados na galeria local. O aplicativo lê os arquivos na sequência original, de 00 a 22, com 129 × 24 pixels. Se algum arquivo faltar ou tiver outra dimensão, o texto de progresso continua disponível. Os quadros originais não são distribuídos.

O visor do Mac usa 50 ms por quadro de busca e transições de 300 ms, sem efeito de mola. São tempos de prévia. As tentativas de capturar a tela original no QEMU não produziram imagem útil para cronometrar as transições. A opção Reduzir Movimento do macOS desativa o deslocamento e mantém a indicação de busca estática.

A composição é independente do WebKit. Uma comparação de nove telas encontrou diferenças de fonte, cor, estado e controles. A Home e o Sport foram ajustados com essa referência. Telefone tem ações próprias para o Bluetooth do Mac. As telas de manutenção destacam posições ilustrativas dos componentes. A paridade visual exata com o HTML e a equivalência com o firmware de fábrica não foram validadas.

## Reprodução técnica

A bancada requer macOS 14 ou posterior, ferramentas do Xcode, Python 3.11 ou posterior, o fork local do QEMU com ARM e RH850, os recursos privados e a variante em `emulator/variants/5532-passat-b8-UI20-JETTA-BR10-QEMU-APENAS.tar`. O ZIP do app depende dessa instalação local. Um clone isolado permite consultar os fontes e usar a prévia HTML.

### Construção do aplicativo ARM

1. Na sessão gráfica dedicada do Colab, reúna os fontes de `tools/b8` e `tools/guest_vehicle`, os cabeçalhos gráficos `emulator/b8-lab/{b8_assets,b8frames}.h`, o atlas de bancada `arm.raw`, `font.raw`, `ui_assets.h` e os dois recursos de mostrador `1709.png` e `1764.png`. O atlas usado inclui os recursos de clima e idioma da UI19. O pacote de firmware e os dados da central ficam no Mac.
2. Na raiz desse ambiente de arte, execute `python3 tools/b8/colab/build_ui20.py` com compilador C, libpng e ziglang 0.13. O programa testa a renderização com AddressSanitizer e UndefinedBehaviorSanitizer e compila um executável ARM estático.
3. No Mac, reúna `jetta20`, `arm.raw`, `font.raw` e `ui_assets.h` em uma pasta local e defina a variável `LAB` com esse caminho. A montagem exige a base específica de laboratório e recusa sobrescrever a saída. Quem já tem a variante pronta pode ir direto aos testes.

```sh
python3 tools/build_jetta_display.py \
  emulator/variants/5532-redesign-QEMU-APENAS.tar "$LAB" \
  emulator/variants/5532-passat-b8-UI20-JETTA-BR10-QEMU-APENAS.tar
sh make-mib2.sh
```

O processo de inicialização executa diretamente `/opt/vstudio/jetta20`. A variante de teste exclui `/opt/hmi` e a árvore antiga de gráficos. Os toques são lidos do controlador virtual depois do registro dos drivers. A imagem é composta em memória antes de ser copiada para o visor. Os avisos dos dois processos do QEMU ficam separados da saída serial para evitar leituras incorretas dos números de página.

### Resultado desta versão

| Ensaio da imagem UI20 | Resultado no Mac |
|---|---|
| Primeira partida e navegação | Grade em 31,7 s. Percurso de 82 capturas em 172,9 s, sem falha. |
| Segunda e terceira partidas | Grade em 26,9 e 27,0 s. Acesso a Manutenção e Pneus sem leitura individual em ambos os casos. |
| Processo antigo | Nenhuma das três partidas iniciou a interface de rádio antiga. Um único primeiro quadro por processo. |
| Aplicativo macOS | 48 testes passaram e 8 foram ignorados na execução geral. Os ensaios específicos do QEMU e da galeria foram executados à parte. |
| Galeria | 19 quadros exportados em 800 × 480. Doze selecionados para publicação. |

Os tempos medem a chegada à grade na bancada. Não estimam o tempo de partida na central. Um ensaio anterior confundiu a página 41 com a 4 quando um aviso do RH850 entrou no meio do identificador. A execução acima já usa registros separados para ARM e RH850 e rejeita identificadores incompletos.

### Testes e galeria

Na pasta do projeto, execute os ensaios em sequência. O primeiro percorre as funções com valores simulados. O segundo inicia outra sessão sem pressões. O terceiro exporta as telas das duas sessões para `docs/b8-lab/qemu20/gallery`.

```sh
VS_B8=1 VST_TIRE_PSI=32,33,31,32 swift test -j 1 --filter testB8TouchRoutes
env -u VST_TIRE_PSI VS_B8=1 VS_BOOT_ONLY=1 swift test -j 1 --filter testB8TouchRoutes
VS_GALLERY=1 swift test -j 1 --filter testUI20Gallery
```

Confira a ausência de dados pessoais antes de selecionar os PNGs para publicação. Preserve localmente os arquivos PPM, registros, bancos de dispositivos, imagens de disco e o firmware.

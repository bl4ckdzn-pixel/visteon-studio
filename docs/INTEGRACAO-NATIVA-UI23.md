# Integração da UI23 na 187C com a 5532 LS

**Studio 0.35** exporta uma pasta de bancada com um único aplicativo ARM em `UI23/opt/hmi`. A UI23 é o menu principal do aplicativo reconstruído. O executável de fábrica, os scripts de instalação e os dois TARs ficam de fora. As entradas são preservadas para comparação.

Em **Gerar firmware → UI23 · Bancada ARM → Exportar UI23**, escolha um diretório que ainda não contenha a pasta UI23. O Studio valida os dois TARs e monta a pasta a partir da mesma lista de arquivos conferida no QEMU. A opção **Emulador · QEMU** continua separada e gera o TAR combinado anterior.

A pasta inclui 17 bibliotecas da referência LS, o carregador ARM, duas fontes e 593 texturas. A lista reúne os recursos das quatro telas protegidas e do ParkPilot, inclusive seus estados inativos, e os arquivos lidos nos dois cenários de entrada da UI23. Ela cobre esses cenários. Outras telas de serviço ainda podem exigir recursos adicionais. A QtCore 4.8.2 da bancada está identificada separadamente em `integracao.json`. A biblioteca da unidade física está ausente no TAR. A auditoria de símbolos confere as referências do executável e das bibliotecas. Essa conferência não demonstra a compatibilidade do aparelho.

Na [partida isolada da 0.35](../tools/jetta_live/evidence/ui23-5532/native23/partida-principal-035.json), o verificador retirou o aplicativo e todos os gráficos originais da cópia em RAM. Carregou o aplicativo integrado e apenas os recursos selecionados. A imagem do sistema, o ambiente gráfico de teste e os serviços ainda foram fornecidos pelo emulador. A UI23 desenhou o tema da autenticação em português. A lógica da página protegida continuou responsável pela entrada. As duas capturas estabilizadas passaram na comparação com o tema novo. A execução completa falhou no serviço de mídia com uma asserção do GStreamer. Não foi usado PIN.

Os [testes de navegação em ARM](../tools/jetta_live/evidence/ui23-5532/native23/transferencia-principal-035.json) exercitaram autorizações simuladas, a retomada após estacionamento e as rotas locais de Rádio, Mídia, Sistema, Som e Balanço/Fader. O teste de partida completa permaneceu na autenticação e não comprovou o menu após liberação real. A instalação por USB e a inicialização sem o sistema de bancada continuam indisponíveis.

## Seleção da interface principal

O gerador `igdt_source/prepare_scene.py` insere `Ui23SelectPrimary()` no `main.cpp` antes de `control->Init()`. A compilação verifica as referências no ponto de entrada e no controlador para impedir o reaproveitamento de um `main.cpp.o` antigo. Na bancada, o executável integrado ocupa o caminho `opt/hmi` na memória do QEMU. Ele já contém o menu e os recursos da UI23. O modo de comparação dos TARs continua usando os arquivos de entrada originais.

O controlador aguarda a autorização da central, a liberação do visor e do toque e dados recentes do veículo. Após a liberação, a UI23 assume a navegação nas telas elegíveis de Rádio, Mídia e Veículo. O antifurto e o ParkPilot continuam com prioridade. Depois de uma interrupção, o controlador descarta o toque anterior e exige uma nova autorização de exibição.

Os 13 atalhos mantêm a navegação dentro da UI23. Rádio e Mídia usam as [leituras disponíveis](TELEMETRIA-5532.md#leitura-direta-no-studio-028). Car-Net, App-Connect, Telefone, Navegação, Trânsito e TV exibem “Função indisponível” enquanto os serviços correspondentes não estiverem integrados.

### Autorização e PIN

Quando a central informa que já autorizou o uso, a UI23 inicia sem criar uma segunda solicitação de PIN. Um estado desconhecido, bloqueio ou janela protegida impede que o menu assuma a tela ou receba toques. Se a central pedir o código, a tela de autenticação dela permanece disponível. A UI23 não define, armazena nem envia um PIN.

Na preparação e antes da vinculação, o Studio compara oito arquivos e as rotinas de autenticação do controlador do visor com a revisão pública 3b3e3d43. A verificação dos objetos do adaptador também rejeita referências diretas a credenciais, gravação no PSS e envio pelo VMF. Essas verificações não leem a memória da central nem garantem o comportamento do atualizador físico.

### Histórico da versão 0.34

O [teste isolado em ARM](../tools/jetta_live/evidence/ui23-5532/native23/transferencia-principal-034.json) cobriu seis cenários. Com a autorização simulada desde o início, o menu respondeu ao primeiro toque sem solicitar código. Também foram verificados o primeiro quadro após a retirada das janelas protegidas, a retomada após o ParkPilot e a navegação por notificações normais de Rádio e Mídia enquanto a UI23 já detinha o visor. As solicitações prioritárias continuam a cargo do controlador da central.

Na [partida completa em QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-principal-034.json), a seleção ocorreu antes da conexão VMF. A tela de antifurto permaneceu igual à referência. A UI23 não apresentou um quadro nem recebeu um toque durante o bloqueio. O ensaio registrou uma falha do GStreamer também observada na [partida de referência](../tools/jetta_live/evidence/ui23-5532/stock/logs-pbzmt5ce/report.json). O teste não incluiu a digitação de PIN. A entrega do visor e do toque depois de uma autenticação real segue sem validação.

Na [partida com os módulos do Studio](../tools/jetta_live/evidence/ui23-5532/native23/partida-modulos-034.json), o controlador manteve a mesma tela de autenticação. A comparação ignora apenas o cursor intermitente do campo de entrada. A falha do GStreamer também ocorreu nessa execução.

O leitor de áudio acompanha os seletores de volume, mudo, balanço e fader. Ainda faltam a confirmação de reprodução física e a identificação dos sinais de climatização e bancos efetivamente entregues pela 187C do Jetta.

### Repetir a partida local do HMI

O aplicativo usa uma pasta de montagem local. O adaptador gráfico de teste permanece exclusivo da bancada. A verificação usa as imagens de referência do projeto e um disco temporário em memória. Cada execução cria um relatório próprio, inclusive em caso de falha do GStreamer.

```sh
bench=.build/HMI-UI23-bancada
testador=tools/jetta_live/igdt_source/verify_boot.py
python3 -B "$testador" "$bench/ui23-principal-QEMU-APENAS.arm" \
  --gl-shim "$bench/libEGL.so.1" --logs "$bench" --spi-start --buffered --pace-arm
python3 -B "$testador" "$bench/ui23-modulos-QEMU-APENAS.arm" \
  --shared-dir .build/Native23 \
  --gl-shim "$bench/libEGL.so.1" --logs "$bench" --spi-start --buffered --pace-arm
```

Para reproduzir o teste isolado, defina UI23_DIR com o caminho absoluto da pasta UI23 exportada. O teste exige a bancada QEMU já configurada e mantém o controlador de autenticação.

```sh
python3 -B "$testador" "$UI23_DIR/opt/hmi" --ui23-folder "$UI23_DIR" \
  --gl-shim "$bench/libEGL.so.1" --logs "$bench" --spi-start --buffered --pace-arm
```

## O que os dois TARs fornecem

| Componente | Verificação |
|---|---|
| 5532 PQ ROW LS | O aplicativo de fábrica usa o cliente VMF e o driver de vídeo. A tabela de dependências diretas não inclui a página UI23. |
| UI23.1 | Cinco arquivos adicionais, dois scripts de partida diferentes, nenhum `opt/hmi`. O programa de demonstração usa seu próprio fluxo de início. |
| Arquivos comuns | 800 iguais. A 5532 tem mais 2.864 entradas exclusivas, inclusive o aplicativo, os gráficos e quatro arquivos do atualizador. |
| Recursos da página nativa | Conferidos 3.670.912 bytes da fonte e 16.538.448 bytes de gráficos a partir do primeiro recurso de climatização. |

O Studio não copia os scripts da demonstração para a 5532. A ausência de uma dependência direta não exclui uma API de extensão. Ainda falta uma integração confirmada no aplicativo de fábrica para registrar a página, receber o visor e o toque após a autorização original e devolver ambos ao ParkPilot.

## Componentes de compilação

- `libui23.so` contém a interface integrada e recebe os dados dos serviços.
- `libui23page.so` usa a textura do aplicativo e encaminha os eventos atribuídos à página. Foi vinculada ao driver GLES da referência LS.
- `libui23host.a` contém o adaptador do visor e do toque para as revisões b9f86a66 e [3b3e3d43 da reconstrução pública](https://github.com/dmaniaa/rcd330-fw/blob/3b3e3d4362e1bc050787db4ed559ff75a8f7787f/src/hmi/README.md). O registro dos eventos ocorre durante a compilação da reconstrução com `prepare_scene.py`.
- `integracao.json` registra a origem dos arquivos, os hashes e as etapas que faltam.

O adaptador invalida a sessão quando o dispositivo, a conexão Qt ou o leitor de toque perde disponibilidade, mesmo quando a recuperação acontece antes da próxima verificação. O processo descarta eventos antigos e exige uma leitura atual do veículo e uma nova autorização de tela. Não envia comandos de estacionamento ou dados de autenticação.

## Como reproduzir os componentes em ambiente de desenvolvimento

O processo usa Python 3.11 ou posterior, Zig 0.17.1, os dois TARs privados, os cabeçalhos da revisão pública e o renderizador ARM embutido previamente compilado. A variável `UI23_CORE` aponta para o arquivo local `libui23.so` verificado. O comando exige uma pasta de saída nova.

```sh
python3 -B tools/jetta_live/compose_native23.py \
  --stock emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar \
  --ui23 emulator/variants/5532-passat-b8-r1-UI23-JETTA-BR10-QEMU-APENAS.tar \
  --core "$UI23_CORE" --hmi "$VST_IGDT_SRC" --zig "$ZIG" \
  --out .build/Native23
bench=.build/HMI-UI23-bancada
igdt=tools/jetta_live/igdt_source
python3 -B "$igdt/assemble_ui23.py" \
  --stock emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar \
  --hmi "$bench/ui23-principal-QEMU-APENAS.arm" \
  --bench-qt emulator/rcd330-fw/tools/prebuilt/libQtCore.so.4 \
  --assets "$igdt/bench_assets_035.txt" --out "$bench/UI23"
cp "$bench/UI23/opt/hmi" .build/Native23/ui23.arm
cp "$bench/UI23/usr/lib/libQtCore.so.4" .build/Native23/qt-bench.arm
cp "$bench/UI23/integracao.json" .build/Native23/assembly.json
sh make-mib2.sh
VS_NATIVE23_MODULES="$PWD/.build/Native23" swift test -j 1 --filter 'NativeIntegrationTests|NativeELFTests|FirmwareWorkspaceTests'
```

O gerador de fontes aceita os três módulos privados de compilação de .build/Native23 em `UI23_LIB_DIR`. Se houver `libui23host.a`, o CMake vincula o adaptador já compilado. O modo passivo é exclusivo dos testes da reconstrução.

## Arte da referência UI23-Completo (2026-12-31)

`embed23.py` e `embedded23.h` aceitam o pacote de `pack_ref23.py`: `ui23ref.raw`, `media5532.raw` e `font.raw` ficam embutidos na `libui23.so`, sem abrir arquivos. `check_surface23.sh` aceita esse pacote em `VST_UI23_LAB`. A nova biblioteca (SHA-256 `e5c5b6778e98617b5e29cbdb650bc638ed7f9a5e60b7aae19eb7854277c2b27e`) passou nos testes de unidade, na comparação arquivo × embutido, no vínculo com a 5532 LS e no convidado ARM em QEMU. Ela está em `.build/Native23-ref`.

Desde 31/12/2026 o pacote tem escolhas do proprietário que diferem da UI23-Completo, todas feitas por `pack_ref23.py` com hash fixo das origens:

- Modo de condução: fundos (paisagem refletida na lateral do carro) e ícones dos cinco perfis vêm do atlas anterior, `emulator/b8-lab/ui23/arm.raw`.
- Ajustes: um único ícone, as duas engrenagens vazadas do OEM, na mesma posição em todos os rodapés e ampliado no bloco do menu.
- `volume5532.raw` entra no pacote para a nota e o mudo do aviso de volume.

Todas as telas usam `dpAccent()`; só a paleta de cores mostra outros tons. Bluetooth, bateria do aparelho, mudo e nível de volume seguem os eventos dos grupos 31, 32 e 63. O ícone de Bluetooth exige o perfil de viva-voz, e a bateria só aparece com ele. Sem evento, nada é mostrado. A auditoria completa está em [AUDITORIA-FUNCOES-UI23.md](AUDITORIA-FUNCOES-UI23.md). Esses eventos foram testados com mensagens sintéticas; a entrega pela 5516 não foi confirmada.

`compose_native23.py` já exige os hashes do pacote novo, mas `CORE_SHA` ainda é do renderizador anterior. O pacote ARM precisa ser recompilado antes de compor de novo; até lá a composição falha de propósito.

`compose_native23.py` fixa esse hash. Em vez de deslocamentos do atlas antigo, ele localiza os três recursos da referência dentro da biblioteca pelo tamanho e pelo SHA-256. `VST_IGDT_SRC` aponta para `third_party/rcd330-fw-3b3e3d43/src/hmi`, baixado do commit público `3b3e3d43` (MIT). Os quatro cabeçalhos conferem com os hashes fixados. Os módulos compostos estão em `.build/Native23-v2`. `libui23page.so` e `libui23host.a` são idênticos aos anteriores.

A [partida dos módulos com a arte da referência](../tools/jetta_live/evidence/ui23-5532/native23/partida-modulos-ref.json) usou o HMI dinâmico `ui23-modulos-QEMU-APENAS.arm`. O VMF conectou, a página foi preparada, o toque ficou pronto e a autenticação apareceu com o tema UI23. A execução falhou na mesma asserção do GStreamer das partidas de referência. Não foi usado PIN.

O aplicativo integrado `ui23.arm` liga o renderizador de forma estática. A troca da arte exigiu recompilar a revisão pública. A recompilação foi feita em 2026-12-31:

1. O Colab compilou só o código público: a árvore de `prepare_scene.py --objects-only` sobre `third_party/rcd330-fw-3b3e3d43/src/hmi`, as fontes `igdt_source` e um sysroot vazio. Nenhum arquivo do firmware nem dados da unidade foram enviados. Foram 767 passos de ninja e 536 objetos C++, com zig 0.17.1 e o GCC 4.6/Qt 4.7.4 públicos do repositório de referência. O teste de configuração do CMake usou `CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY` porque não existe `libstdc++` no sysroot vazio. Ao fim, a sessão do Colab foi encerrada.
2. No Mac, a partir do HMI de fábrica da 5532 LS, foram gerados `igdt_tables_vw.cpp` (`gen_igdt_tables.py`) e `strings_vw.cpp` (`gen_strings.py`). Os seis objetos da UI23 foram compilados com `-DVST_EMBEDDED23` e o pacote da referência.
3. `link_bench.py --static-dir` gerou o novo `ui23.arm`, com sha256 `0fd1b76a1b3442c5c6c62d1ddc6541b2c8d8df8d4843dca54ac144ce7e6abf42`. As dependências dinâmicas são as mesmas da versão 0.35. `assemble_ui23.py` montou 615 arquivos sem nenhum faltando. O Qt da bancada não mudou (`8f331cff…`). O novo `assembly.json` tem sha256 `8775e19901d401cb376e5c8fc6eb7bcb0768abe4601b70997dc2b0ab747d0f8c`. Ele difere do anterior só na entrada `opt/hmi`.
4. A partida isolada no QEMU (`verify_boot.py --ui23-folder`) reproduziu os campos da referência 0.35. A única falha foi a do GStreamer, já conhecida (`evidence/ui23-5532/native23/partida-principal-ref.json`). Sem a pasta isolada, a partida acusou `VMF sendto: Resource temporarily unavailable` durante a subida dos serviços. Essa forma de partida não é a usada pela referência.
5. `bundle-native23.sh` e `NativeIntegration.swift` passaram a fixar os novos hashes. A cópia anterior ficou em `.build/Native23-035`. Os testes `NativeIntegrationTests`, `NativeELFTests` e `FirmwareWorkspaceTests` passaram, inclusive `testIntegratedBenchFromPrivatePair` com `VS_NATIVE23_MODULES=.build/Native23`. `testReadGenerateRestoreAndRemove` foi pulado porque exige os TARs privados.

Tudo isso vale apenas para a bancada QEMU. Nada foi gravado na central.

## Comandos pelo HMI (2026-12-31)

A UI23 passou a pedir ações ao HMI. O renderizador enfileira a ordem (`command23.h`), e `igdt_source/ui23_commands.cpp` a executa com as funções do HMI reconstruído. O mesmo adaptador devolve o estado lido dos serviços a cada 200 ms. A lista do que comanda, do que lê e do que continua sem fonte está em [AUDITORIA-FUNCOES-UI23.md](AUDITORIA-FUNCOES-UI23.md).

- O companheiro autônomo continua somente leitura. `link_bench.py` recusa, nas unidades `ui23_*`, símbolos do código de segurança e envio direto ao VMF.
- O novo `ui23.arm` tem sha256 `d136fb73f00abaf4e1afe6824ed48bf6d04087d3abf07aadb5e9fe528a839053` e `assembly.json`, `afc7367f5394fc236f8394917f3c5f5e0fe0dd8fa5720db3b690ca01fb49c495`. Eles substituem os hashes da seção anterior em `bundle-native23.sh` e `NativeIntegration.swift`. A cópia do pacote anterior ficou em `.build/Native23-antes-comandos`.
- A [partida isolada no QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-principal-comandos.json) terminou com o quadro da UI23, sinais e serviços lidos e só a falha conhecida do GStreamer. Os toques e os comandos não foram exercitados no QEMU: foram verificados nos testes do renderizador e do adaptador, este com dublês dos serviços.
- Rode a partida com o Mac livre. Com outros processos pesados, o RH850 virtual perde mensagens CAN (`Virtual RH850 dropped CAN messages`) e a tela fica preta. Isso ocorreu duas vezes e não se repetiu com o Mac livre.

Nada foi gravado na central, e a versão 5516 não foi testada.

## Aparelho USB, viagem e som (2026-12-31)

`prepare_scene.py` passou a editar também `vappconnectproxy.cpp`, com hash de origem fixo. As mensagens C8 e C9 que o proxy não tratava seguem para `Ui23PhoneLink`, que guarda tipo, funções e nome do aparelho. O proxy pede o nome com os mesmos quatro bytes do original. As ordens de zerar viagem e restaurar o som chamam `OnSetBAPResetDriveData` e `ResetFactoryCategory(5)`. A origem de cada dado está em [COMUNICACAO-CARRO-JETTA-2014.md](COMUNICACAO-CARRO-JETTA-2014.md).

- `ui23.arm`: sha256 `28ee8276b0838bda58ddd0425b0f7a6db8c9f34acbfdce8e7a09895111e0e9e1`. `assembly.json`: `6e2a55b90b635a058f5ba06f520a87605b57afd495d6d4a244e633d83e4f6d9f`. Esta composição está em `.build/Native23-antes-carplay` e a anterior a ela está em `.build/Native23-antes-appconnect`.
- `test_links23.c` cobre o segundo toque e a retirada do aparelho quando a leitura vence. Os dados são sintéticos.
- A partida no QEMU repetiu os campos da composição anterior e parou na "Proteção antifurto", como antes. O verificador ainda acusa a falha conhecida do GStreamer (`evidence/ui23-5532/native23/partida-principal-appconnect.json`).
- `GetFMAvailableAppRow` grava uma linha de log a cada chamada. O adaptador consulta essa função uma vez por conexão.
- Não houve ensaio com telefone, carro ou central física.

## CarPlay, Streaming e ponte OBD (2026-12-31)

`prepare_scene.py` passou a editar o proxy do CarPlay, a troca de som e `main.cpp`, todos com hash de origem fixo. O proxy conserva seu próprio envio; a UI23 só decide quando abrir, cobrir e soltar a projeção. `ui23_carlink.h` lê a ponte OBD por `usbfs`, apenas na entrada 0x81, e não envia nada a ela. O protocolo e os limites estão em [COMUNICACAO-CARRO-JETTA-2014.md](COMUNICACAO-CARRO-JETTA-2014.md).

- `ui23.arm`: sha256 `0adb301b6dacac9fe0c8fab33507d05669dd2b3c86fa2fd31daaeb19988d3080`. `assembly.json`: `ea10ab98e9903913c92d2ff694420074ba4278f7b6ef802c8ca99e15dd396d1d`. A composição anterior está em `.build/Native23-antes-carplay`.
- O HMI foi recompilado por inteiro no Colab (768 passos).
- `test_links23.c`, `test_commands.cpp` e `test_bridge.c` cobrem a sessão, os toques, o vencimento das leituras e os pacotes. Todos os dados são sintéticos.
- A partida no QEMU parou na "Proteção antifurto", como antes, com a mesma falha conhecida do GStreamer (`evidence/ui23-5532/native23/partida-principal-carplay.json`). Nem o CarPlay nem a ponte foram exercitados no QEMU.
- O firmware da ponte compilou no Colab com ESP-IDF 5.3.2, mas não foi executado em uma placa.
- Não houve ensaio com iPhone, carro, ponte montada ou central física.

## Retomada do lançador e prioridade do ParkPilot

O teste de regressão reproduziu uma partida em que a unidade já estava liberada, mas o programa continuou na página Rádio. O processo sobreviveu ao ciclo de energia e conservou a informação de que já havia apresentado a UI23.

Na reconstrução pública, o adaptador observa as transições de [energia da aplicação](https://github.com/dmaniaa/rcd330-fw/blob/3b3e3d4362e1bc050787db4ed559ff75a8f7787f/src/hmi/control_logic/subsystem/power/vpowerproxy.cpp#L828-L875). Se a aplicação já tinha concluído a inicialização, a sequência `WS_IDLE` e `WS_RUNNING` permite tentar abrir a página novamente. Uma repetição isolada de `WS_RUNNING` não reinicia o lançador. A página ainda depende de autorização, término da partida, dados atualizados do carro, tela livre e toque disponível. O código descarta o gesto anterior e exige uma nova sessão de vídeo e toque.

O gerenciador de janelas da reconstrução guarda o pedido de estacionamento separado dos demais avisos enquanto espera pela página principal. Outra mensagem não apaga o pedido. Antes de mostrá-lo, o gerenciador verifica a atividade do estacionamento e se o pedido ainda é o mesmo. Um pedido cancelado não pode reabrir a tela.

O [teste ARM isolado](../tools/jetta_live/evidence/ui23-5532/native23/transferencia-3g-032.json) passou com relógio normal e com contagem de instruções. Os serviços de autorização, a criação das páginas, os sensores e o vídeo foram simulados. Na [partida da reconstrução com o sistema 5532 LS em QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-3g-032.json), o antifurto original de referência e a reconstrução produziram quadros equivalentes fora do cursor. A UI23 preparou os recursos mas não apresentou quadro nem recebeu o toque. O teste completo reprovou pela asserção do GStreamer observada também na [partida da 5532 de fábrica](../tools/jetta_live/evidence/ui23-5532/stock/logs-pbzmt5ce/report.json).

### Sessão do menu comunitário

O [lançador de ergosteur](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/tools/homebrew/hb_launcher.c#L2103-L2137) recupera o toque e a camada de vídeo depois que o aplicativo filho termina. A [adaptação do processo pai](../tools/jetta_live/homebrew/prepare_launcher.py) fecha os recursos antes da entrega a um filho direto chamado `ui23`. Ao fim, o pai sai da sessão sem recuperar os recursos ou desenhar um relatório sobre outra tela. A adaptação rejeita uma segunda instância do lançador como intermediária. As demais pastas mantêm o comportamento anterior.

Para comparar a sessão normal com a adaptada, execute na raiz do projeto o teste abaixo com as fontes MIT na revisão `0888b66f`. As funções do lançador executam com toque, vídeo, arquivos e processo filho simulados. A unidade de compilação adaptada também foi compilada para ARM Cortex-A9.

```sh
python3 -B tools/jetta_live/homebrew/test_launcher.py third_party/rcd330-noname-mods/tools/homebrew
```

Esse ensaio é separado da abertura automática no processo reconstruído. O [menu Apps](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/docs/running-homebrew-apps.md#L1-L38) requer um lançador já instalado e seleção manual. A 5532 LS analisada não inclui esse menu. A adaptação do pai não detecta os sensores, não recebe autorização da aplicação de fábrica e não faz parte do TAR.

## Sincronização da página após a troca de tela

Na revisão 3b3e3d43 da reconstrução, foi possível reproduzir uma divergência. O gerenciador já exibia Veículo e o serviço de exibição ainda indicava Rádio como página principal. Ao entrar em Sistema, Voltar podia levar ao Rádio. A correção está no código que prepara a reconstrução. Ela não altera o executável do TAR de fábrica.

Depois de pedir uma troca, o adaptador confirma que a página pedida está em primeiro plano e ativa. O serviço confere a página de origem e a ausência de bloqueio e de janelas prioritárias antes de atualizar o histórico. Sistema preserva Veículo como destino de retorno. O código não solicita uma segunda abertura nem troca a fonte de áudio.

O [teste ARM da troca de tela](../tools/jetta_live/evidence/ui23-5532/native23/transferencia-3g-031.json) usou serviços de teste e os gráficos LS. A primeira execução falhou em uma verificação de retomada após a liberação do sensor traseiro. Não foi possível determinar a causa nesse registro. O teste ampliado conserva a verificação original e acrescenta uma pausa de 120 ms durante a retomada. Ele comprova que uma autorização vencida não atribui o toque e que a página volta a responder com uma autorização nova. As duas execuções finais passaram, uma com o relógio do computador e outra usando contagem de instruções apenas para verificar a ordem. A varredura de 384.000 posições não encontrou divergências no mapa de toque do estacionamento.

Na [partida completa da reconstrução em QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-3g-031.json), o aplicativo recebeu eventos, preparou a página e iniciou o leitor de toque. As duas capturas estabilizadas coincidiram com a referência do antifurto. Não houve apresentação da UI23 nem atribuição do toque a ela. A verificação completa falhou com a asserção do GStreamer também registrada na versão de fábrica.

A [comparação com projetos e fóruns VW](REFERENCIAS-INTERFACE-187C.md) descreve quais métodos dependem de outro aplicativo, modelo de central ou equipamento externo.

## Transferência do visor e do toque

Na versão 0.30, o adaptador aguarda a entrega dos eventos dos botões da página anterior. O renderizador pode esvaziar a fila de toques enquanto o Qt ainda tem um toque e uma soltura para entregar ao rádio. A nova verificação acompanha os eventos até o fim do tratamento pelo Qt, inclusive ao fechar o ParkPilot. Se a UI23 perder o foco durante um toque, ela descarta o restante do gesto até a soltura. A consulta de atualização do rádio agora termina antes de liberar o bloqueio que protege a página.

O [ensaio ARM isolado](../tools/jetta_live/evidence/ui23-5532/native23/transferencia-3g-030.json) registrou a associação da página, a apresentação do quadro e a atribuição do toque com a mesma autorização. Os quatro pontos de partida foram Rádio, Mídia, Veículo e Rádio já liberado. O teste de prioridade conferiu 384.000 posições com o ParkPilot aberto, sem divergências. A autorização, os serviços do veículo, a entrega pelo Qt, a criação das páginas e o vídeo foram simulados.

Na [partida do aplicativo reconstruído](../tools/jetta_live/evidence/ui23-5532/native23/partida-3g-030.json), a tela de antifurto permaneceu ativa. O leitor iniciou e a UI23 preparou os recursos. Não houve registro de associação da página ao renderizador, apresentação de quadro da UI23 ou atribuição de toque. A verificação completa reprovou pela asserção do GStreamer já observada na [referência de fábrica](../tools/jetta_live/evidence/ui23-5532/stock/logs-pbzmt5ce/report.json).

O executável de fábrica não importa funções da UI23. A integração testada exige compilar o código do aplicativo reconstruído. Preservar o aplicativo da 5532 exige uma forma confirmada de registrar a página nele. Trocar o executável pela reconstrução substituiria também a implementação original das janelas protegidas e do ParkPilot.

## Partida com a UI23 embutida

Na versão 0.29, a página é preparada dentro do processo ARM reconstruído. O adaptador aguarda a confirmação de liberação pelo serviço, a retirada das janelas protegidas e a disponibilidade do visor e do toque. Só registra a primeira abertura depois de apresentar um quadro e atribuir o toque à mesma sessão. Uma interrupção antes da apresentação permite mais uma tentativa.

A revisão 3b3e3d43 mantém as quatro páginas protegidas da reconstrução. O modo `--passive-ls` pertence à revisão anterior. Se o pedido de sensores chegar antes da primeira página, o serviço de exibição confere se o pedido continua ativo e o reapresenta uma vez pela fila normal. Um cancelamento descarta a pendência. Após o ParkPilot, a UI23 aguarda uma nova autorização e respeita o retorno manual à tela VW.

O ensaio usou `prepare_scene.py --objects-only`, os objetos de tela e de textos VW e `link_bench.py --static-dir` com os seis objetos C da UI23. O executável passou nas oito verificações de arquitetura e dependências de `TestHmiReadelfParsing` e `TestHmiBuild` da revisão pública, com a 5532 LS como referência. O verificador `verify_host_imports.py` encontrou 218 referências resolvidas pelas bibliotecas do TAR e 92 símbolos do Qt também referenciados pelo aplicativo de fábrica. O Qt da unidade física não está no TAR. A bancada usou a biblioteca substituta do emulador.

Na [partida em memória no QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-3g-integrada.json), o processo recebeu eventos VMF e preparou a página e o leitor do toque. Os quadros de 4 e 16 segundos coincidiram com a referência fora do cursor do antifurto. A UI23 não assumiu o visor nem o toque durante o bloqueio. O processo de mídia registrou a mesma falha do GStreamer observada no ensaio da 5532 de fábrica. A verificação completa falhou.

O início já liberado, o retorno depois da autorização e as interrupções pelo ParkPilot foram exercitados com serviços simulados. A validação desses caminhos na unidade física segue pendente. O executável da bancada não faz parte da atualização da central nem do TAR de demonstração.

## Aplicativos: Spotify, Waze e espelhamento

A página Aplicativos abre três páginas próprias da UI23. O Waze e o espelhamento usam um receptor AirPlay à parte, o [`tela23`](../tools/tela23/README.md), sem CarPlay. A UI23 lê o estado dele em `/tmp/tela23/status` e pede ou solta o visor por uma fila de ordens. A câmera de ré e o CarPlay têm prioridade sobre o espelhamento.

O executável foi compilado e vinculado de novo com esse adaptador. Na [partida em memória no QEMU](../tools/jetta_live/evidence/ui23-5532/native23/partida-principal-aplicativos.json), o quadro final é o mesmo da partida anterior e a única falha registrada é a do GStreamer, já conhecida. A tela para na proteção antifurto, como na referência.

No kernel de fábrica da 5532, também em memória no QEMU:

- O receptor carregou a biblioteca de vídeo de fábrica, gerou a chave, anunciou "Jetta UI23" na rede e respondeu à consulta `/info` do AirPlay. O QEMU não emula o decodificador, então nenhuma imagem foi decodificada.
- O kernel não tem IPv6, e o `mdnsd` de fábrica encerra logo na partida. O receptor passou a se anunciar sozinho, em IPv4.
- O librespot abriu a porta de descoberta, respondeu com o nome Jetta UI23 e aceitou uma ordem. Foram necessárias duas correções: IPv4 na descoberta e `SO_REUSEPORT` opcional, que só existe a partir do kernel 3.9.

Nada disso foi testado na central física, na 5516 ou com um iPhone.

## Pacote para a central (2026-12-31)

O proprietário informou que a central já usa a 5532, pediu um pacote e instalou a primeira versão. A UI23 abriu na central, mas com defeitos. A segunda versão fica em `.build/pacote-ui23`, está descrita em [tools/ui23_pacote](../tools/ui23_pacote/README.md) e ainda não foi instalada.

| Defeito na central | Causa | Correção |
| --- | --- | --- |
| Botões físicos sem resposta | `InsertPage` termina em `OnForceShowPage`, que não estava ligado à UI23 | A chamada leva à tela correspondente da UI23 |
| Interface da 5532 por baixo e lentidão | A UI23 devolvia o visor a cada leitura atrasada e redesenhava a cada mensagem do carro | A página fica com a UI23, e o redesenho tem limite por segundo |
| Volta à original depois do ParkPilot | O foco só voltava com todas as leituras de estacionamento em dia | O aviso de fábrica fica por cima e a UI23 volta na mesma tela |
| Queda leva à original | O seletor desligava a UI23 na primeira queda | A UI23 reabre, com limite de 4 quedas em 10 minutos |
| Toques perdidos | A tolerância de movimento era de 12 px, e cada quadro consumia um só evento | A tolerância é de 30 px, e o gesto inteiro é processado de uma vez |
| Tela do antifurto alterada | A UI23 redesenhava a página de código | A página de fábrica voltou, sem alteração |

## Versão 6, software 5548 (2027-01-01)

O HMI foi recompilado com as correções do ParkPilot, as telas novas e a leitura das mensagens do módulo CAN adaptado.

- `ui23.arm`: sha256 `a251734555e7922dc5de7bb236217a98b44faa44992ee604006b06ca2136b1aa`, 26.837.808 bytes.
- `assembly.json`: sha256 `9ffb496c9be145784b8d50e4766c4e2c214f55eedd19c139baefd8cf242e8940`.
- Os 319 símbolos externos e as 14 bibliotecas exigidas são os mesmos da versão 5.

### Como recompilar

`tools/jetta_live/igdt_source/build_hmi23.sh` reúne a receita, antes espalhada em comandos avulsos.

1. `build_hmi23.sh pack PASTA` prepara as fontes e um pacote com código público e deste repositório. Nenhum arquivo do firmware entra nele.
2. Uma máquina Linux, como o Google Colab, compila os objetos com o Zig 0.17.1. Os comandos estão no início do script.
3. `build_hmi23.sh link PASTA` roda no Mac. Gera as tabelas a partir da cópia local da 5532, depois de conferir o SHA-256, compila as seis partes da UI23 e liga o programa.
4. `assemble_ui23.py` reúne o conjunto. Os hashes novos entram em `tools/bundle-native23.sh` e `tools/ui23_pacote/montar.py`, que recusam outro arquivo.

### Pacote

`montar.py` gera UI23 e UI23_REMOVER. `ensaiar.py conferir` compara os dois com a 5532 original: 3740 itens idênticos, cinco alterados (`config.txt`, `opt/stdplus.ini`, os dois scripts e `vipImage.bin`) e três deixados de fora (kernel, bootloader e firmware do Bluetooth). Os detalhes do módulo CAN estão em [tools/vip_climate](../tools/vip_climate/README.md).

## Ensaios anteriores

Na versão 0.28, `igdt_source/test_direct_host.cpp` passou eventos sintéticos pelo `VmfRouter` da [reconstrução pública da 5624](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/README.md), pelo ouvinte, pela fila VMF e pelo núcleo gráfico da UI23. O teste proíbe uma segunda conexão. Verificou a ausência de apresentação sem permissão e a devolução do visor com ré, pedido de estacionamento, proximidade após 32 mensagens pendentes, configuração divergente e perda de comunicação. As cinco permissões vieram do teste. A comparação dos dois TARs continuou sem identificar um aplicativo da 5532 que registrasse a página.

A bancada com serviços de teste passou nas partidas por Rádio, Mídia, Veículo e Rádio já liberado. Os testes verificaram as interrupções da página, o primeiro toque após a retomada e o descarte de eventos atrasados. A bancada não autentica um usuário real.

Na partida ARM passiva, o perfil foi 6RF035187C, quatro sensores por eixo e câmera desativada. O verificador observou a apresentação de quadros e o destino do toque de forma independente. Nos dois ensaios a página ficou preparada e inativa enquanto o antifurto ocupava o visor. As capturas de 4 e 16 segundos coincidiram com a referência fora da área do cursor.

- A [primeira partida](../tools/jetta_live/evidence/ui23-5532/native23/partida.json) teve perda de mensagens VMF.
- A [partida com relógio por instruções](../tools/jetta_live/evidence/ui23-5532/native23/partida-com-relogio-arm.json) passou nas verificações de comunicação, visor e toque durante o bloqueio. A execução completa falhou por uma asserção do GStreamer também registrada na [referência original](../tools/jetta_live/evidence/ui23-5532/stock/logs-pbzmt5ce/report.json).

Não houve entrada de PIN, transferência de foco após autorização real ou gravação na unidade. A validação na 187C ainda precisa cobrir a partida já liberada, o desbloqueio normal, o áudio, o toque e a prioridade dos sensores por ré, botão e proximidade, com retorno à UI23.

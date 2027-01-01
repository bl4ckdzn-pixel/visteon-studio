# Jetta TSI • Leitura de dados da Visteon 5532

**Uso em bancada.** O proprietário confirmou que instalou o pacote 5532 PQ ROW LS do projeto na 6RF035187C, HW 557. O pacote conserva a interface de fábrica. A codificação individual e os sinais efetivamente recebidos pelo Jetta não foram lidos. O carro tem quatro sensores dianteiros e quatro traseiros, sem câmera.

### Leitura direta no Studio 0.28

O núcleo ARM usa o caminho VIP → vgw → VMF da 5532. A integração de código-fonte recebe os eventos do roteador do aplicativo, sem criar outra conexão. Não envia comandos CAN, não traduz mensagens para MQB e não precisa da placa ESP32 ou de um arquivo de registro para ler os eventos. O [MIBridge](https://github.com/VAGbit/VAGbit-MIBridge/blob/9299189feeb8e77e36ff9ed7187fdd5cd1256642/%5BCURRENT%5D%20Version%20V0.5.x/VAGbit_MIBridge_T2CAN_v0_5_COM_Dev/VAGbit_MIBridge_T2CAN_v0_5_COM_Dev.ino#L1969-L1996) serviu como referência para a escala da temperatura PQ e a separação entre ignição e iluminação.

| Informação | Fonte principal | Fonte alternativa | Validade da alternativa |
|---|---|---|---|
| Velocidade | 162/0 | 16/3, seletor 6 | 2,5 s |
| Rotação | 162/0 | 198/0, C0 | 2,5 s |
| Temperatura externa | 162/5 | 198/0, BD | 5 s |
| Acessórios e ignição | 162/3 | 12/4, dois campos de 2 bits | 8 s |

Os [eventos PQ](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L53-L76) são independentes. Uma leitura principal válida tem prioridade, inclusive em zero. Uma falha explícita da principal descarta a alternativa anterior. Em 198/0, o painel requer o registro de 11 bytes com o segundo byte 2. Em 12/4, cada [estado elétrico](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/power-state-messages.md#L20-L30) precisa valer 0 ou 1. A iluminação do visor usa E4 de 0 a 100%. A UI23 trata o byte bruto de temperatura 0 como indisponível por precaução, conforme o [decodificador de referência](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/proxy_decoders.cpp#L297-L309). Zero °C corresponde ao byte 100.

O painel de dados agora usa 32 bits. Os bits 27 a 30 indicam acessórios, ignição, iluminação do visor e relógio. O bit 31 indica que chegou uma declaração 112/1 com os bytes `0C 04 04 00 00`. Uma declaração incompatível ou incompleta mantém a prioridade da tela original. Depois de uma mudança de configuração, a UI23 aguarda novas leituras dos dois eixos. Se nunca houve declaração, continuam necessários ambos os eixos, as duas leituras de ré e a permissão independente do aplicativo.

O ensaio de escala leu 566 amostras públicas de 0x527 do Polo e comparou cada uma a um evento VMF sintético de mesmo valor bruto. Foram 414 leituras de 12,5 °C e 152 de 13 °C. O ensaio de integração usou o roteador da reconstrução pública e permissões simuladas em memória. Nenhum ensaio recebeu sinais de uma 187C instalada. O caminho depende dos serviços disponíveis na própria unidade. Continua sem confirmação a entrega de ar, bancos e memória desde o abastecimento no Jetta.

### Registros VAGbit no Studio 0.27

**Emulador → Dados → Abrir registro…** lê um arquivo local de até 16 MB. O menu **VAGbit · Polo** abre os exemplos do [gravador PQ25](https://github.com/VAGbit/VAGbit-MIBridge/tree/9299189feeb8e77e36ff9ed7187fdd5cd1256642/Research/PQ25_InfotainmentBus_Logger) quando o clone fica ao lado de `visteon-studio`. O painel recebe somente as leituras dos arquivos selecionados. Não abre portas seriais e não escreve no barramento nem na sessão VMF.

Os registros do PQ Event Logger e as linhas PQCSV passam pelas verificações de canal, comprimento e ordem. O leitor exige a versão de dados anunciada pelo módulo antes de classificar os códigos de estacionamento. O cálculo da temperatura usa o sexto byte das mensagens PQ 0x527, conforme o [MIBridge 0.5.9.65](https://github.com/VAGbit/VAGbit-MIBridge/blob/9299189feeb8e77e36ff9ed7187fdd5cd1256642/%5BCURRENT%5D%20Version%20V0.5.x/VAGbit_MIBridge_T2CAN_v0_5_COM_Dev/VAGbit_MIBridge_T2CAN_v0_5_COM_Dev.ino#L1969-L1982).

| Arquivo do Polo | Quadros 0x6DA | Dianteiros | Traseiros | Sem classificação | Amostras de temperatura |
|---|---:|---:|---:|---:|---:|
| 141156 | 70 | 4 | 4 | 0 | 315 |
| 142143 | 22 | 1 | 1 | 0 | 100 |
| 142233 | 33 | 1 | 1 | 2 | 151 |

Os três arquivos declaram DF 3.3. As últimas leituras dos dois eixos contêm quatro códigos FF por eixo. Os registros não estabelecem distâncias ou a versão do módulo do Jetta. O teste com os arquivos originais pode ser repetido com `VAGBIT_LOG_DIR="../VAGbit-MIBridge/Research/PQ25_InfotainmentBus_Logger/logs" swift test -j 1 --filter ParkingCaptureTests`.

### Dados no Studio 0.26

Em **Emulador → Dados**, a versão 0.26 introduziu 27 indicadores de presença. As mensagens `VST-DATA23` não incluem os valores das viagens. Se o leitor parar de informar por dois segundos, o painel volta ao estado de espera. Um valor recebido de zero continua distinto de um campo ausente.

* **Viagens e motor.** A UI23 combinada mostra as duas memórias VMF 198/0 em **Desde a partida** e **Longo tempo**. A tela **Desde o abastecimento** mantém traços quando falta a memória correspondente. O consumo instantâneo depende da unidade recebida. O relógio de óleo exige temperatura válida e ausência de erro.
* **Ar e bancos.** O painel observa onze seletores candidatos de VMF 112/1 por 500 ms, incluindo o pedido de tela 0x4C. Esse pedido não confirma que a tela abriu. A associação dos seletores 0x4F a 0x52 aos bancos do Jetta segue em aberto. A captura de Passat B7 confirmou mudanças de A/C e ventilação naquele veículo. Os testes de aquecimento usaram entradas sintéticas.
* **Estacionamento.** As marcas dos eixos registram os grupos recebidos durante a sessão, inclusive sem obstáculo. A análise local de 0x6DA verifica a versão BAP declarada antes de interpretar os quatro códigos por eixo nos formatos 3.3 e 4.1. Os códigos aparecem em hexadecimal, sem conversão para centímetros. A captura fica separada da emulação e não envia comandos ao veículo.

Os testes de tela usaram permissões de bancada. Os indicadores de presença não autorizam a transferência do visor ou do toque e não alteram a prioridade do aplicativo original.

### Pendrive e cartão SD

O [manual da VW para a família R340G](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=41) não documenta a exportação dos eventos internos pelo usuário. No arquivo LS confirmado, os dois scripts de atualização contêm rotinas para copiar ou restaurar configurações PSS. A chamada de busca na mídia está comentada em ambos. Esses scripts não são coletores de telemetria.

A interface original contém referências a `CopylogtoSDHandler` e a arquivos `STD+6.5_DebugInfo` em cartão SD. Não foi demonstrado que a função esteja acessível ao usuário ou que esses logs guardem eventos de climatização, bancos e viagens. O relatório USB do [aplicativo comunitário](https://github.com/ergosteur/rcd330-noname-mods/blob/main/docs/homebrew-launcher.md#L53-L59) depende de software adicional. Não iniciar uma atualização para tentar coletar dados.

## O que o leitor faz

O cliente em `tools/jetta_live/main.c` recebe mensagens do serviço interno VMF. Ele grava um resumo temporário e uma imagem do painel em memória de trabalho da bancada. O aplicativo original mantém o controle da tela física, toque, câmera e áudio. O cliente não envia comandos ao carro. O hodômetro fica fora do resumo.

Com `VST_TELEMETRY`, o painel auxiliar usa o desenho dos instrumentos da UI23.1. Velocidade e rotação vêm do grupo 162, evento 0. Tensão vem de 12/5, hora de 16/6 e temperatura externa de 162/5. O rodapé usa ignição, luzes, ré e freio de estacionamento. A origem e o comportamento dos sinais ainda precisam ser conferidos na unidade física.

O modo de alimentação permanece válido até a próxima transição ou desconexão. O cliente aceita leituras nos modos RUN, TEMP_ON e IGN_ON. Ao entrar em espera, ele apaga as amostras e ignora leituras tardias. Cada medida tem validade própria. Valor ausente ou vencido aparece como traços. O ponteiro fica oculto quando o dado falta. O visor diferencia uma conexão sem leituras de uma desconexão. A prévia interativa convencional continua em demonstração. O cliente auxiliar não substitui a interface do veículo.

O grupo 52 é apenas contabilizado. O grupo 198 fornece uma segunda leitura de rotação, temperatura externa e ré para conferência. Como os eventos chegam em instantes diferentes, essas leituras ficam separadas das que alimentam os mostradores. Na biblioteca ARM, o mesmo grupo alimenta duas memórias de viagem e a temperatura do óleo no ensaio virtual descrito no fim deste documento. Continuam sem fonte confirmada a climatização, os bancos, a memória desde o abastecimento, a autonomia e a sobrealimentação. Os sensores de estacionamento têm códigos brutos sem escala física confirmada. O perfil de condução da prévia é local.

## Comunicação do Jetta com o rádio

O [esquema do rádio do Jetta 2014, opções 8DM e 8UY](https://portal-diagnostov.com/en/2021/01/24/6654999-vw-jetta-2014-radio-system-8dm-8uy-wiring-diagrams-pin-connector-locat/) identifica as linhas de dados CAN no chicote. O [manual de oficina do Jetta Mk6](https://workshop-manuals.com/volkswagen/jetta-mk6/electrical_system/control_units/description_of_data_bus_diagnostic_interface_j533/) distingue as arquiteturas Low e High. O gateway J533 pode estar no módulo J519 ou ser uma unidade separada. O [programa de treinamento VW 468](https://www.vag-technique.fr/ext_files/ssp/vw/SSP_468_The_Jetta_2011.pdf#page=40) mostra a variante integrada. O gateway faz a comunicação entre redes. Uma medição disponível no diagnóstico do motor não garante que o rádio a receba.

O [catálogo da Volkswagen Brasil para 6RF035187C](https://pecas.vw.com.br/produto/radio-automotivo-vw-6rf035187c/47375) lista Fox, Gol, Saveiro, SpaceFox e Voyage. A adaptação deste Jetta permanece sem esquema específico. Os conectores do [RCD 510](https://workshop-manuals.com/volkswagen/jetta-mk6/electrical_communication/radio/connector_pin_assignment_rcd_510/) e do [Composition Colour](https://workshop-manuals.com/volkswagen/jetta-mk6/electrical_communication/radio/connector_pin_assignment_composition_colour/) usam posições diferentes para o par CAN. Essas referências não determinam a pinagem do chicote adaptado. Os termos High e Low das versões do gateway também não identificam a opção HS ou LS do pacote.

Na bancada PQ LS, o microcontrolador virtual VIP entrega as mensagens a `vgw`. O cliente recebe os eventos internos pelo VMF. A interpretação segue as [notas de comunicação e alimentação da 5532](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/power-state-messages.md) e os resultados das medições do emulador. Os testes usam comandos de alto nível do VIP virtual e nunca conectam um dispositivo CAN.

## Integração verificada no QEMU

A montagem combina os serviços da referência LS e um executável ARM32 independente. O roteiro confere os arquivos do pacote contra os originais, preserva o executável da interface VW e acrescenta a partida do leitor em `opt/launch.sh`. A cópia não tem carregador de inicialização, configuração de atualização ou scripts de instalação. O formato compacto contém os últimos 16.498.268 bytes do atlas da UI23.1. O leitor carrega a ilustração frontal do Jetta e os ícones do menu e da barra.

O programa gera quadros em uma área privada de 800 × 480. Os comandos de teste de coordenadas só selecionam páginas dessa área. O teste distingue a saída da interface original dos quadros do painel auxiliar. A presença de um processo e a existência de um quadro iluminado não validam as funções do periférico.

| Ensaio | Resultado observado na variante PQ LS |
|---|---|
| Desempenho e HOME | 52 km/h, 2.370 rpm, 28 °C e 12,9 V. Segunda leitura de 68 km/h, 2.920 rpm, 23 °C e 13,5 V. O caso parado inclui 0 km/h e 840 rpm. |
| MENU, veículo e estado | Duas páginas de ícones. Navegação por coordenadas até Veículo e Som. Leitura das quatro portas separadamente e em conjunto, faróis e freio de estacionamento. |
| Horário e áudio | 13h40 pelo grupo 16. Volume bruto e mudo pelo grupo 63. O valor inicial 10 coincidiu com o registro do serviço de áudio. O grupo 116 entregou eventos de tecla. Não foi demonstrada a correspondência entre o giro do botão e o volume ouvido. |
| Ré e ParkPilot | As duas leituras de ré acompanharam o acionamento e a retirada. Os dois conjuntos de quatro códigos passaram de 40/30/30/40 para 10/10/10/10 e voltaram a indisponíveis. Nenhum valor foi convertido em distância. |
| Climatização e computador de bordo | O controlador de teste PQ respondeu `ERR MQB_ONLY` para climatização e bancos, autonomia, viagens, perfil de condução, pressão dos pneus e serviço. Esse limite diz respeito ao emulador. O grupo 52 ficou sem amostras. |

Na partida de referência LS, as 29 verificações de estado passaram. Os 12 processos monitorados estavam ativos nas duas conferências. A interface recebeu 2.095 mensagens, das quais interpretou 493. O registro do VIP apontou quatro avisos de fila cheia, sem desconexão VMF registrada. Foram nove capturas do painel auxiliar em sete páginas diferentes. Na transição para acessórios, a alimentação passou de 3 para 6, com ignição desligada e acessórios ligados. O retorno à ignição levou o modo a 3. A leitura de intensidade da iluminação no grupo 198 acompanhou o teste de 0 a 45 e voltou a 0.

Com a mesma imagem LS e o perfil virtual HS, a primeira tentativa não produziu o primeiro quadro do aplicativo VW nos 60 segundos observados. Em uma nova partida, as 30 verificações de estado passaram, incluindo a rejeição de coordenadas inválidas e destinos sem implementação. O VIP registrou três avisos de fila. Esses resultados não identificam a camada elétrica do carro. Nenhuma configuração da central foi alterada.

A ordem dos comandos de portas no controlador virtual difere dos nomes de posição exibidos por sua interface. Os comandos 1, 2, 4 e 8 ativaram respectivamente os campos traseiro esquerdo, traseiro direito, passageiro e motorista no leitor PQ. O teste conserva a ordem do protocolo e verifica cada campo separadamente. A posição de cada porta no veículo ainda precisa de confirmação.

### Visor e comandos no Studio

O ensaio isolado por Python voltou à página 232 de antifurto. O perfil padrão de bancada do Studio chegou ao rádio FM da 5532 no QEMU. Uma das partidas LS voltou à página 232 depois de passar pela 249. O Studio mantém a tela VW quando isso ocorre. O [manual da Volkswagen, página 119](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-gol/Gol_Last_Edition_Manual_de_instrucoes.pdf#page=121) descreve a associação da central ao veículo. O ensaio virtual não autentica uma central física.

A variante **UI23 + 5532** combina o quadro VW recebido pelo QMP com o painel produzido pelo ARM. A janela do Studio assume a apresentação e o encaminhamento dos toques. O painel é opcional e só abre com a página 249 e a imagem de FM reconhecidas, alimentação ativa, duas leituras recentes indicando ré desengatada e sem leituras ativas de estacionamento. O retorno ao rádio após uma sobreposição requer a imagem original da mesma sessão ou uma nova página de FM reconhecida. O Studio descarta imagens atrasadas quando a ré entra, a sessão termina ou o estado deixa de ser válido. Não há abertura de visor físico pelo cliente ARM.

Nos ensaios concluídos com os perfis virtuais HS e LS, o toque abriu Veículo e Estado pelo MENU. O atalho Mídia encaminhou o comando ao programa VW e abriu a página 82. O toque na tela de FM abriu a página 250. O serviço de áudio e o leitor VMF confirmaram o aumento e a redução em 10 → 11 → 10. O comando de mudo abriu a página 199 sem confirmar a mudança no grupo 63. O leitor mostra valores ausentes como `--`.

No ensaio de mídia, o rádio reconheceu a partição USB virtual. A tela VW exibiu a faixa sintética `USB Track 1`, o álbum, o artista e dois segundos transcorridos. A aplicação recebeu eventos de tempo de reprodução. O marcador específico de confirmação de montagem não apareceu. O GStreamer registrou avisos sobre os plugins WMV e de codificação MP3. O teste não mediu som na saída.

Ao engatar a ré durante uma leitura assíncrona do painel, a central abriu a página 223 e apresentou o aviso de manobra e os ícones originais. O vídeo permaneceu preto. O controlador virtual registrou erros de atualização de buffer V4L2. A saída da ré fechou a página e restaurou o rádio. A [arquitetura do emulador](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/architecture.md) descreve um modelo parcial do ADV7182. O ASRC aceita as operações de áudio e descarta amostras. A aprovação do teste de seleção de páginas não comprova imagem da câmera nem som nos alto-falantes.

O ensaio atualizado por Python conferiu 30 estados na referência LS, com 2.206 mensagens, quatro avisos de fila e nenhuma desconexão observada. A captura remota em QEMU tem latência. Nessa variante, o aplicativo do Mac coordena o visor, o toque e a prioridade da câmera. O pacote local de emulação omite os componentes de atualização.

### Visor e toque dentro da máquina virtual ARM

Na variante **5532 · UI23 no ARM**, o QEMU executa dois processos adicionais. O leitor VMF produz a imagem e publica o estado. O cliente de exibição lê o toque calibrado e escreve diretamente no visor virtual de 800 × 480. O Studio exibe a captura do QEMU e envia os eventos dos dispositivos virtuais. A troca de tela ocorre no ARM. O teste verifica que não há conexão de comando VMF com o Mac nem composição de imagem pelo Studio.

O leitor assina as mensagens de alimentação no início da partida. Quando o serviço VMF informa RUN, TEMP_ON ou IGN_ON, o leitor carrega a fonte e as imagens e prepara o menu de 800 × 480 em memória privada. Só o exibidor da bancada exige o quadro FM de referência estável por 1,6 s, alimentação ativa, duas leituras de ré desligada e nenhum aviso de estacionamento. A permissão para exibir a UI23 dura no máximo 1,3 s e vence antes se uma das leituras de ré expirar.

Quando o leitor recebe qualquer um dos sinais de ré ativa ou detecta estacionamento, ele revoga a permissão sem esperar a próxima renderização. O cliente de exibição libera o toque e, ao receber esse aviso, evita gravar a imagem anterior do rádio. O produtor verifica os dados atuais novamente antes de liberar cada quadro. Os programas originais continuam responsáveis pela abertura, vídeo e fechamento da câmera.

**Partida.** Um teste HS anterior parou antes da primeira tela. O registro mostrava o mapeamento do visor, mas faltavam a confirmação de alimentação `WS_RUNNING`, a apresentação de um quadro e a segunda leitura de ré. Esse caso não demonstra um bloqueio por antifurto. A página 232 apareceu inclusive em partidas que prosseguiram para o rádio. A VW orienta procurar uma concessionária quando é necessário associar o rádio a outro veículo no [manual do Composition Touch, p. 119](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-gol/23A.5B1.GOL_66_Manual%20de%20Instru%C3%A7%C3%B5es_Gol.pdf#page=121).

**Ensaio anterior com câmera virtual.** Nesse perfil opcional, os perfis virtuais HS e LS exibiram o rádio original, o MENU, Veículo e Estado. A UI23 saiu antes do início da câmera, permaneceu inativa até o fim da ré e voltou a Estado. O volume bruto foi de 10 para 11 e voltou a 10. Foram comparados os arquivos da câmera, da HMI, do script de início rcS, da biblioteca de vídeo, do gateway e do serviço de alimentação com a referência LS. Cada um estava idêntico. Em cada perfil, duas capturas da ré coincidiram integralmente com o quadro de referência do programa original no QEMU.

A região central de 400 × 190 pixels estava preta em todas as capturas de ré e houve erros V4L2. O [modelo do ADV7182 no QEMU](https://github.com/dmaniaa/qemu-rcd330/blob/f4a2c20c0b7bb38157362218302c1663bdfb6ee9/hw/arm/rcd330.c#L127-L180) implementa os registradores I²C, sem fornecer vídeo da câmera do veículo. Esse ensaio mede apenas a troca de tela. O cliente depende do identificador de inicialização da bancada e do quadro FM específico. O acesso compartilhado à memória de vídeo não fornece exclusão mútua com o programa VW na unidade física.

A execução é parcial. A variante abrange as páginas do leitor de dados. O emulador continua dependendo de um computador para executar o QEMU. A autenticação original foi preservada. Não houve validação de pareamento, tela, som, vídeo ou inicialização no hardware físico. O teste não produz uma atualização para a unidade.

### Perfil do Jetta com ParkPilot

O proprietário confirmou quatro sensores dianteiros, quatro traseiros e ausência de câmera. Os três gatilhos de ParkPilot informados pelo proprietário são engatar a ré, acionar o botão físico e aproximar o carro de um obstáculo. O vídeo dos comandos do ar não comprova esses três acionamentos na 187C. O perfil VW PQ da UI23 ARM no Studio reproduz essa configuração somente no emulador. A configuração explícita fornecida pelo usuário tem precedência.

O programa ARM escuta o serviço original em modo de leitura. A presença de qualquer uma das duas indicações de ré, de uma leitura válida em qualquer dos oito canais ou de uma confirmação de abertura do visor de estacionamento faz a UI23 liberar a tela e o toque. Cada grupo guarda a indicação de atividade mesmo depois de vencer a validade dos valores de distância. Assim, um obstáculo parado continua com prioridade. Para retomar o painel, os dois grupos ativos precisam encerrar as leituras, a janela original precisa ter encerrado se sinalizou abertura, as duas leituras de ré devem estar atuais e negativas e o rádio de referência deve estar visível. A desconexão limpa a sessão e suspende a exibição.

O [projeto rcd330-fw](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/coding.md#L274-L283) documenta o perfil 8K e a confirmação da janela do ParkPilot. A VW também descreve separadamente a [exibição dos sensores e da câmera](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=12). A entrada do QEMU espelha quatro leituras nos dois grupos. Os testes C verificam cada um dos oito canais em separado e a abertura da janela sem obstáculo. Os cenários de botão e aproximação geram dados de estacionamento na bancada. O rádio virtual não mede a distância física de acionamento nem comprova os bipes.

Nos testes integrados em LS e HS, o ParkPilot original abriu e fechou três vezes por perfil. O programa devolveu o visor antes de cada abertura e só voltou à página Estado após o fechamento. A câmera permaneceu fechada. Seis pares de capturas de 800 × 480 foram idênticos entre os perfis após a estabilização da animação. Os três cenários representam eventos virtuais do módulo de estacionamento. O teste de ré também aciona o módulo virtual quando nenhum outro cenário está selecionado.

Na partida do perfil 8K sem o Studio e sem entrada de usuário, o leitor preparou o menu em memória privada. Após 42 segundos, a tela do antifurto estava idêntica à de referência em todos os 384.000 pixels. Nenhum toque foi capturado pela UI23. Esse ensaio terminou na autenticação original e não valida a transição após o PIN na central física.

### Visor físico e toque

O [relato do autor no fórum](https://www.reddit.com/r/RCD_330/comments/1ymmya0/rcd330_visteonnoname_patches_for_album_art_m4a/) identifica uma 187B PQ. O [teste em equipamento real](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/running-homebrew-apps.md) comprova que um aplicativo consegue exibir gráficos e receber toques naquela unidade. O [registro de uma 187C HW 557 SW 5532](https://www.uk-polos.net/viewtopic.php?t=77188) identifica o modelo em outro veículo. Não encontrei demonstração de inicialização automática da UI23 com transferência do visor ao ParkPilot nessa variante.

Na [tabela de componentes do projeto público](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/firmware-packages.md#L39-L50), os primeiros quatro dígitos do MD5 do kernel e da imagem VIP da 5532 são 8184 e 6ab4. Na cópia local 5532 LS são 7aa6 e 7a72. A comparação identifica arquivos diferentes e não autentica nenhuma distribuição.

O cliente de bancada usa a calibração da 5532 LS para a tela 800 × 480. Confirma o toque ao soltar, desde que a página e a permissão continuem válidas. Arrasto acima de 12 pixels em um eixo, perda de sincronismo e múltiplos contatos cancelam a seleção. O cliente segue restrito ao visor virtual. A inicialização em segundo plano do leitor e a entrega do visor na unidade física são etapas distintas.

### Conferência da 6RF035187C e das páginas do visor

O [relato no Team-BHP](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) registra o uso da 5532 na 187C. A [tabela do controlador](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/docs/firmware-reports/5606-skoda.md#L181-L185) inclui a peça 6RF035187C na família 5516/5532. A presença da peça nessa lista não demonstra que o software aceite uma segunda interface com controle do toque.

Na cópia 5532 LS, os scripts de inicialização indicam o visor `/dev/fb0` e a entrada `/dev/event1`. O arquivo `/etc/ts.conf` usa os módulos `mt_input` e `linear`. A calibração de `/etc/pointercal` termina em 800 × 480. Os scripts contêm valores diferentes para `QWS_SIZE`, por isso o cliente consulta a geometria real do dispositivo em tempo de execução. A interface original contém referências a EGL, OpenGL ES, tslib e VMF.

O [levantamento de uma unidade RCD330](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/unit-runtime-reference.md#framebuffers) informa 800 × 960 virtuais em duas páginas de 800 × 480. Essa geometria foi usada como caso de teste, sem atribuí-la à central física do Jetta. O cliente de bancada aceita a primeira e a segunda página completas, com 32 bits por pixel e 3.200 bytes por linha. Ao mudar de página, ele libera o toque e descarta o quadro anterior. Uma nova sessão exige novamente a tela FM de referência estável e permissão atual do leitor. O teste C verifica os limites da segunda página com memória local e confirma que a primeira permanece intacta.

No ensaio de retomada do toque após o ajuste das páginas do visor, a mesma sessão de cada perfil virtual percorreu o botão, a aproximação e duas rés sucessivas. Em cada retorno da tela original foram confirmados três toques até as páginas Menu, Veículo e Estado. Foram oito retornos e 24 toques verificados nos dois perfis em conjunto. O teste não mostrou se o equipamento físico alterna as páginas da memória de vídeo e não valida a inicialização de uma interface adicional na central física.

Na última partida isolada dessa versão, a tela de antifurto continuou com o software de fábrica. A diferença em relação à captura original aos 42 segundos se limitou aos 78 pixels do cursor piscante. O leitor preparou o menu em memória e o cliente não assumiu tela nem toque durante a autenticação.

## Evidências

Duas gravações de diagnóstico do motor deram 53 instantes com velocidade zero. Foram 28 parâmetros e mais uma pressão calculada. A diferença entre as pressões do coletor e do ambiente, em kPa, dividida por 100, deu de −0,75 a −0,04 bar. Para o teste, o adaptador usa apenas valores do mesmo instante. A pressão positiva continua sem amostra. O modo de reprodução OBD só está presente no teste.

A [documentação do Auto-Scan](https://www.ross-tech.com/vag-com/tour/autoscan.html) explica como identificar os módulos presentes. As [notas técnicas PQ](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md) descrevem outro software e exemplos de emulação. As convenções de mensagens usadas no leitor dependem de confirmação no Jetta.

## Repetir as verificações locais

Na raiz do repositório, com Python 3.11 ou superior e compilador C11, os testes sintéticos dispensam arquivos da central.

```sh
python3 tools/test_verify_jetta_5532.py
sh tools/jetta_live/check_telemetry.sh
```

Para repetir a comparação local com os arquivos privados da bancada e reproduzir as amostras, informe os caminhos dos CSVs de diagnóstico do Jetta Painel. O leitor de CSV rejeita gravações identificadas como simulação.

```sh
python3 tools/verify_jetta_5532.py --ui23
sh tools/jetta_live/check_telemetry.sh arquivo1.csv arquivo2.csv
```

O script de comparação abre os TARs só para leitura. Ele verifica a referência 5532 LS por SHA-256, enumera as opções de atualização e identifica referências a serviços nos scripts. Uma referência no conteúdo de um script não comprova que o processo foi executado. A compilação ARM do cliente usou o alvo arm-linux-gnueabi, o conjunto de cabeçalhos UI23 da bancada e as bibliotecas libvmf_client e libz da referência. O teste de compilação não iniciou esse cliente na unidade física.

### Execução com os dois processadores virtuais

Requer a referência 5532 LS e a imagem UI23.1 preservadas, QEMU ARM e RH850 do projeto, Zig e cabeçalhos da UI23.1 com `B8_BYTES` igual a 107446686. A variável `VST_UI23_LAB` pode apontar para a pasta dos cabeçalhos e `VST_5532_STAGE` para a árvore local com as bibliotecas da 5532. Execute em uma pasta de trabalho privada com nomes de saída novos.

```sh
d=$(mktemp -d)
tools/jetta_live/build23.sh "$d/jetta23-vmf"
python3 -B tools/jetta_live/prepare23.py "$d/jetta23-vmf" "$d/5532-VMF-UI23-QEMU-APENAS.tar" --compact
nice -n 13 python3 -Bu tools/jetta_live/bench23.py "$d/5532-VMF-UI23-QEMU-APENAS.tar" "$d/teste"
```

O relatório local `teste/summary.json` registra leituras, disponibilidade dos processos, alertas de fila e resultados das verificações. O teste falha se uma leitura obrigatória divergir, se a saída ficar vazia ou se um dos serviços verificados deixar de executar. Cada partida usa estado descartável e uma cópia do perfil. O padrão é LS. A opção `--profile HS` altera somente a codificação virtual. A referência do software continua a mesma 5532 LS.

A variante local usa o nome `emulator/variants/5532-VMF-UI23-QEMU-APENAS.tar`. Para verificar o roteamento no macOS com a mesma montagem temporária e uma porta de teste disponível, execute separadamente do ensaio anterior.

```sh
VS_TEST_PANEL23=1 VS_TEST_VIP_PORT=4681 VS_TEST_CAN=HS \
  VS_TEST_FIRMWARE="$d/5532-VMF-UI23-QEMU-APENAS.tar" \
  swift test -j 1 --filter VMFPanelTests
```

### Ensaio do cliente ARM de exibição

Com os mesmos recursos locais e uma porta de teste livre, esta sequência monta uma imagem temporária exclusiva do QEMU. A imagem de teste contém os dois executáveis ARM, a fonte e o atlas compacto. O montador do initramfs recusa as variantes antigas que dependiam de um executável externo. Gere novamente essas variantes com o comando abaixo. O teste de encaminhamento registra a falha de vídeo à parte do resultado de navegação. Para conferir a imagem durante a ré em dois instantes, defina `VS_TEST_OEM_RVC` com o caminho da captura PPM de referência da tela original de ré no mesmo emulador.

```sh
d=$(mktemp -d)
sh tools/jetta_live/build_display23.sh
VST_ARM23_DISPLAY=1 sh tools/jetta_live/build23.sh "$d/client"
python3 -B tools/jetta_live/prepare23.py "$d/client" "$d/5532-ARM23-guest-QEMU-APENAS.tar" --compact \
  --display emulator/rcd330-fw/build/arm_gl/arm23-display
VS_TEST_ARM23=1 VS_TEST_VIP_PORT=4681 VS_TEST_CAN=HS \
  VS_TEST_FIRMWARE="$d/5532-ARM23-guest-QEMU-APENAS.tar" \
  swift test -j 1 --filter ARM23Tests
```

### Partida da 5532 sem o Studio

O leitor ARM inicia sem parâmetro de kernel da bancada e sem aguardar arquivo de confirmação do rádio. Ele recebe dados e prepara sete telas, sem abrir os dispositivos de vídeo e toque. O adaptador do QEMU só é iniciado quando a opção de exibição virtual está presente. Ele verifica o formato e a página de vídeo antes de entregar cada quadro. Uma troca de página ou mudança do mapeamento interrompe o toque e descarta a imagem antiga.

Na partida isolada com o perfil virtual PQ LS, sem Studio, adaptador de exibição, comandos ou toques, o leitor publicou o primeiro menu RGB de 1.152.000 bytes antes da primeira página da interface VW. O QEMU continuou mostrando o pedido de código original. A captura aos 42 segundos teve só os 78 pixels do cursor intermitente diferentes da referência sem a UI23. A [VW descreve a codificação antifurto do rádio](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=8). O teste não determina se a central já vinculada ao veículo pedirá o código.

No ensaio anterior com câmera virtual, os testes LS e HS confirmaram a preparação do menu antes da sua apresentação, a navegação por toque, o volume e a devolução da tela à câmera. O vídeo permaneceu preto no QEMU. O [emulador usa uma implementação gráfica própria](https://github.com/dmaniaa/rcd330-fw/blob/main/README.md). Reconhecer o rádio virtual e receber telemetria não comprova que a interface da unidade física concedeu o controle da tela. Ainda falta um mecanismo confirmado de concessão e devolução da tela e do toque na 5532 física.

A montagem compara as entradas com a cópia local da 5532 LS. O conteúdo de 3.743 entradas foi preservado, incluindo a interface original, o programa da câmera e o gerenciador de energia. A alteração no arquivo de partida só vale para a bancada. O arquivo de configuração do instalador, a pasta de atualização e o bootloader ficaram fora da imagem. Essa imagem não serve para instalar na central.

## Validação no veículo e em bancada

1. Identificar os módulos presentes, em especial gateway 19, rádio 56 ou multimídia 5F e climatização 08. Remover chassi e números de série antes de compartilhar qualquer trecho do diagnóstico. Confirmar a variante CAN do rádio por documentação específica da unidade.
2. Comparar os valores recebidos no rádio com medições independentes. Testar cada botão da climatização e dos bancos, combinações de saídas, estados desligados e perda de sinal. Manter essas telas somente para leitura.
3. Integrar a interface aos serviços originais. Verificar as três formas de acionamento do ParkPilot, a sinalização sonora, o retorno à página anterior, volume e áudio, comandos físicos, toque, Bluetooth, suspensão, retomada e desligamento. Confirmar a restauração da unidade em bancada antes de avaliar um instalador.

### Partida sem o parâmetro de exibição da bancada

A imagem ARM23 de SHA-256 `e99c2b31231832e66cd76fef5581a8649338b6831ec4e820d20b693c87147971` foi iniciada em QEMU, com o Studio fechado, em perfil PQ LS, quatro sensores por eixo, câmera ausente, sem comandos de toque e sem o parâmetro de exibição do emulador. O ensaio usou os mesmos bytes da imagem anterior. O leitor produziu um quadro privado do menu em 16,89 s. Em 42,26 s de observação não houve abertura do cliente de visor. A captura final coincidiu com os 384.000 pixels da tela antifurto original. Esses tempos descrevem o processo virtual.

O script da imagem inicia o leitor de dados independentemente do exibidor. O exibidor só é chamado no ambiente de teste e verifica essa condição novamente ao iniciar. Mesmo com o exibidor ativo, a aquisição atual depende de reconhecer uma imagem específica do rádio FM virtual. Não existe nesta versão um evento de concessão de tela da central física. O código antifurto não resolve essa dependência. A imagem testada também não contém a estrutura de atualização da central.

### Critérios para ensaio físico da UI23 na 187C

A sequência abaixo é um plano de engenharia. Nenhum resultado do QEMU conta como aprovação física. O [manual do R 340G](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=8) descreve o rádio de fábrica e a proteção antifurto. O [relato público de integração](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L79-L88) informa que o veículo testado não tinha sensores.

1. Usar uma unidade de teste compatível com 6RF035187C, HW 557 e SW 5532. Confirmar a variante e a disponibilidade de uma compilação de ensaio com integração de visor e toque e possibilidade de restauração. Registrar o comportamento original antes de comparar o mesmo hardware com o candidato.
2. Observar separadamente a alimentação inicial e a retomada após repouso. Sem Studio, sessão remota nem computador fornecendo quadros, verificar a primeira tela útil, resposta ao primeiro toque, ausência de abertura duplicada e retorno após novo ciclo. Interromper a gravação de evidências durante qualquer autenticação. A UI23 deve aguardar o fim da proteção original.
3. Com a central em bancada, verificar centro e quatro cantos com ações identificáveis. Exigir uma ação por toque e nenhuma seleção na tela que ficou em segundo plano. Testar a transferência de foco durante um toque e verificar se a soltura não ativa a tela nova.
4. Reproduzir na bancada os três acionamentos originais do ParkPilot, botão, aproximação e ré. Usar leituras diferentes em cada eixo. Verificar os setores visuais, os bipes, a prioridade sobre a UI23 com obstáculo imóvel e o toque após o encerramento real do gráfico. Repetir a ré duas vezes na mesma partida. Separar o fim do gráfico da retirada da marcha e da desativação dos sensores.
5. Comparar desligamento, entrada em repouso e retomada com a 5532 de referência. Verificar a recuperação da interface original após interrupção do aplicativo em bancada. Registrar os resultados por versão e por identificação do candidato.

### UI23 em memória e controle de foco na 187C

A referência local PQ LS corresponde ao pacote VW_PQ_PSS com CUSTM_PQ 5532. O arquivo `opt/launch.sh` configura LinuxFb e Tslib. A linha de inicialização com `-qws` está comentada. Existem bibliotecas gráficas da Vivante na árvore de trabalho. Não identifiquei um compositor em execução pelos scripts de partida ou uma interface documentada para registrar um aplicativo local e lhe entregar tela e toque. Essa observação se limita à cópia analisada.

O [relato da 187C no Team-BHP](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) registra o uso da 5532 e alterações visuais. O [catálogo VMF do R340](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/r340-analysis/ipc-vmf-and-interfaces.md#L28-L38) descreve a negociação da projeção de celular e usa [a versão 5515 como referência](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/r340-analysis/README.md#L1-L20). Nenhuma dessas referências demonstra a concessão de foco à UI23 local na 5532.

O contrato em `tools/jetta_live/surface23.h` pertence ao projeto. A biblioteca usa a fonte e o atlas compacto da UI23.1. O código executa o desenho em uma superfície RGB de 800 × 480 e processa os eventos de toque já transformados para essa área. A aplicação hospedeira continua responsável por autenticação, composição, entrada e prioridade das telas originais.

1. O hospedeiro envia os informes VMF completos e sinaliza perda de comunicação. A biblioteca começa sem autorização. O estado de marcha à ré e o de alimentação, sozinhos, nunca abrem a UI23.
2. Após a autenticação original, o hospedeiro deve entregar um identificador novo por concessão conjunta de vídeo e toque. Ele precisa verificar esse mesmo identificador e o prazo ao publicar cada quadro.
3. Ao receber uma interrupção da central, o hospedeiro precisa ocultar a camada e suspender o toque imediatamente, mesmo com a biblioteca travada. A biblioteca também cancela gestos pendentes e solicita a devolução em caso de ré, aviso de estacionamento, atividade em um dos bancos de sensores, perda de dados ou vencimento do prazo. A volta exige nova concessão.
4. Falta o componente da central que implemente esses callbacks. O teste fornece um substituto local restrito ao executável de teste. A biblioteca não altera a partida da VW e não inclui o exibidor do QEMU.

Para reproduzir, defina `VST_UI23_LAB` com o diretório de recursos gerados da UI23.1 e execute `sh tools/jetta_live/check_surface23.sh` na raiz do projeto. O script executa testes nativos com eventos sintéticos e compila a biblioteca para ARM32. Compara as versões dos símbolos importados com as bibliotecas da referência 5532 LS. Os ensaios cobrem sete páginas, os dois informes de ré, oito posições de sensores, o aviso sem obstáculo, toques cancelados, falhas de apresentação, expiração durante o desenho, suspensão e reconexão. Permanecem pendentes a partida física, a autorização real, o mapeamento do toque e a retomada do ParkPilot no veículo.

### Partida da biblioteca ARM com os recursos incorporados

O número de versão comercial 5532 aparece em mais de uma família. A cópia de trabalho é PQ LS, `VW_PQ_PSS`, versão de aplicativo 7.5.0.3. A [análise da 5532 para 280B no GitHub](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/diff-5624-vs-5532.md#L1-L15) descreve MQB, `VW_MQB_PSS`, versão 5.7.9.2. A identificação da unidade instalada continua incompleta quanto à variante de barramento. O [ensaio de transferência do visor e do toque em hardware](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/running-homebrew-apps.md#L195-L205) mostra o retorno ao menu do lançador. O [veículo usado na verificação dos dados PQ](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L79-L88) não tinha sensores de estacionamento.

Na referência LS, `etc/rc.d/rcS` reserva 5 MiB para `/tmp`. A compilação com `VST_EMBEDDED23` incorpora a fonte, a imagem frontal e a parte final do atlas da UI23.1. A biblioteca descompacta os recursos em memória usando a zlib da referência. Os 711.895 bytes compactados resultaram em uma biblioteca de 774.436 bytes. Esse valor é o tamanho do arquivo. O espaço livre persistente e o consumo de RAM na central do carro seguem sem medição.

O primeiro ensaio de execução do código ARM revelou uma falha que a verificação dos símbolos importados não detectou. A disposição padrão do vinculador separava as tabelas de relocação com a seção de exceções do ARM. `surface23.ld` mantém as tabelas adjacentes na biblioteca do projeto. O carregador original permanece intacto. A verificação de compilação confere a relação entre REL, RELSZ e JMPREL e a presença das sete funções importadas.

Com `VST_UI23_LAB` definido, execute `VST_TEST_ARM=1 sh tools/jetta_live/check_surface23.sh`. A comparação em computador cobriu 69 quadros completos com e sem recursos incorporados, idênticos nos 79.488.000 bytes. No segundo ensaio, uma sessão ARM isolada executou a biblioteca com o kernel e as bibliotecas da cópia de bancada, em um sistema de arquivos temporário de teste. O teste de 69 quadros passou com as asserções ativas. A sessão usa dados sintéticos de autorização, veículo e toque. O programa original da VW não participa desse teste.

### Retorno ao sistema original e reabertura

O MD5 de `opt/hmi` do arquivo PQ LS local coincide com o do [relatório da 5532](https://github.com/ergosteur/rcd330-noname-mods/blob/main/docs/firmware-reports/5532.md#L220-L222). Os prefixos locais de `kernelImage` e `vipImage.bin` são 7aa6 e 7a72. A [matriz pública](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/firmware-packages.md#L49-L53) registra 8184 e 6ab4. A comparação identifica os arquivos dos pacotes. A central instalada não foi lida.

No [teste do lançador](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/homebrew-launcher.md#L127-L162), o menu comunitário abre por comando do usuário e a interface de fábrica continua em execução. O retorno do aplicativo ao menu testa a troca entre esses dois programas. O ensaio não demonstra que a central conceda automaticamente vídeo e toque após o antifurto.

Na UI23, quatro ciclos de abertura e saída no mesmo processo exercitam a recusa de autorizações e toques de sessões anteriores. Cada nova autorização deve ter um número maior que o último recebido. Se o relógio falhar durante a abertura, a tentativa é descartada. O teste também combina o aviso do ParkPilot com os dois grupos de sensores. Encerrar um desses sinais deixa os demais ativos. Informes prioritários incompletos interrompem a apresentação e a perda de comunicação preserva os avisos de estacionamento já ativos.

A função `ui23_draw_granted` apresenta o primeiro quadro no ciclo de desenho somente com autorização nova do hospedeiro, estado de alimentação válido, duas leituras recentes de ré desligada e ausência de estacionamento. Uma autorização prematura é devolvida, e sua repetição não abre a UI. O hospedeiro precisa conceder outra após a liberação. O código da 5532 que entregaria esses eventos à biblioteca ainda não foi identificado. A biblioteca sozinha não inicia com a central nem toma o controle dos dispositivos. Nenhum pacote de instalação foi criado.

### Pedido de retomada e autorização de tela

O [manual do Composition Touch R 340G, página 6](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=8) descreve a memorização do código antifurto pelo veículo. O [catálogo de mensagens de alimentação](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/r340-analysis/ipc-vmf-and-interfaces.md#L44) identifica o grupo 110, evento 200, como pedido de mudança do estado da interface. O [relato da partida no QEMU](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/hmi-internals.md#L218-L222) separa o pedido de retomada da disponibilidade do menu.

No registro local da 5532 PQ LS original em QEMU (`standalone/stock01.log`), apareceram dois pedidos `WS_RUNNING` nas linhas 482 e 506. O primeiro desenho registrado pelo adaptador gráfico ocorreu na linha 877 e a primeira resposta `wakeState=2` na 880. A ordem observada não comprova que o antifurto terminou nem que a interface original abriu mão do visor e do toque. O [teste de alimentação do lançador comunitário](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/power-state-messages.md#L117-L134) também deixou a retomada após desligar a ignição sem verificação.

Quando o hospedeiro encaminha o evento 110/200, a biblioteca descarta o toque, a autorização atual, a oferta pendente e as leituras antigas. Retém os avisos de estacionamento ativos. Enquanto o último pedido indicar repouso, parada ou estado desconhecido, a UI23 recusa a apresentação. O pedido de retomada permite aguardar novas leituras e autorização explícita. Os testes cobrem também a abertura e o fechamento do ParkPilot entre dois desenhos, quando a oferta ainda está pendente. A biblioteca não se registra no lugar da interface de fábrica e não responde ao serviço de alimentação.

### Leitura da retomada no serviço VMF da 5532 LS

Em um teste anterior, o leitor de `main.c` não assinava o grupo 110. A biblioteca recebia a solicitação de retomada apenas no teste unitário. A inscrição comum em `vmf23.h` passou a incluir o grupo 110 usando o [cliente normal do serviço VMF](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vmf-wire-protocol.md#L26-L41). O cliente e a biblioteca usam o mesmo decodificador de mudança de estado. O programa de ensaio `test_vmf23_guest.c` encaminha as mensagens à biblioteca na ordem em que chegam. O hospedeiro de teste responde sempre sem autorização e falha caso receba um quadro para apresentar. O teste verifica a leitura passiva da partida.

Para reproduzir com o cache da 5532 LS preparado e `VST_UI23_LAB` definido, execute `VST_TEST_VMF23=1 sh tools/jetta_live/check_surface23.sh`. O ensaio usa os processadores ARM e RH850 emulados, com perfil virtual 6RF035187C, PQ LS, oito sensores e câmera desativada. O número de peça é um parâmetro do emulador. Não identifica o hardware físico do Jetta. A montagem de teste usa memória temporária e mantém os programas de fábrica. As solicitações de obstáculo e ré vão exclusivamente para o periférico virtual do QEMU.

Na execução de referência, a tela solicitou o código antifurto mesmo após o registro de `WS_RUNNING`, `wakeState=2` e `ReleaseAppVideo`. Com o leitor, a biblioteca recebeu 110/200 com estados 1 e 2, leituras dos dois canais de ré e avisos de estacionamento. A captura final da tela de PIN foi igual à de referência nos 384.000 pixels. Em outra partida, a comparação com a imagem anterior à aproximação também encontrou zero pixels alterados durante a aproximação virtual, ao afastar o obstáculo, ao engatar a ré e ao sair da ré. O estado `UI23_CLEAR` significa somente que os dados recentes não indicam ré nem estacionamento. Ele ocorreu com a central ainda pedindo o código. O [teste público de navegação](https://github.com/dmaniaa/rcd330-fw/blob/main/tools/tests/test_hmi_car.py) também usa `ReleaseAppVideo` para observar a mudança de página. Essas indicações não autorizam uma aplicação local a assumir o visor e o toque.

Não houve digitação de código, alteração do antifurto ou autorização de tela simulada nesse ensaio. Continuam pendentes a origem da autorização após a autenticação, a apresentação e o toque na unidade física, além da prioridade da tela e dos bipes do ParkPilot por botão, aproximação e ré com a interface personalizada em primeiro plano.

### Ré e obstáculo simultâneos no perfil virtual 187C

O teste integrado agora observa os dados brutos dos dois grupos de sensores e a ré em separado da decisão da UI23. Em dez etapas, o leitor confirmou a chegada de cada mudança. Com os dois sinais ativos, remover apenas a ré manteve a prioridade de estacionamento. Repetir na ordem inversa, afastando o obstáculo enquanto a ré continuava engatada, também manteve a prioridade. A liberação só aconteceu após retirar a segunda condição.

Na comparação com a tela anterior à sequência, cinco capturas foram idênticas e cinco diferiram nos 78 pixels do cursor que pisca no campo de código. A tela de PIN continuou em primeiro plano. O teste não apresentou quadros da UI23 sobre ela. O acionamento por botão sem obstáculo continua coberto apenas por dados sintéticos.

A conferência dos três arquivos de bancada (ARM23, VMF-UI23 e UI23.1) não encontrou o arquivo de configuração de atualização nem os scripts de instalação. A versão ARM23 mantém o programa de tela da VW e só inicia o exibidor auxiliar sob condição do QEMU. Para iniciar a UI23 de forma autônoma ainda falta implementar e testar, na central, o serviço que concede e revoga a apresentação e o toque. A biblioteca integrada cobre sete vistas. Climatização e aquecimento de bancos não estão entre elas.

### Biblioteca ARM ampliada para a 187C

A contagem de sete vistas acima descreve a versão anterior e o protocolo de um dígito do leitor de bancada. A biblioteca em processo agora desenha 16 páginas e duas indicações temporárias. O carregamento embutido começa no ícone de climatização e inclui as fotos do Jetta, as três vistas da cabine e as cenas de perfil. A compilação de referência mediu 5.069.065 bytes compactados e 5.181.540 bytes no arquivo ARM32. Não há medição de espaço livre na unidade instalada.

| Área | O que a biblioteca implementa | Origem e limites |
|---|---|---|
| HOME e Ajustes | Três painéis editáveis com seis opções, troca ao escolher uma opção repetida | Preferências da sessão, descartadas ao encerrar |
| Veículo, Estado e Sport | Portas, capô, porta-malas e indicadores de velocidade, rotação e tensão | Informes VMF com prazo de validade |
| Menu, segunda página e Imagens | Navegação, quatro fotos do Jetta e pedidos de retorno a funções de fábrica | O pedido de uma função externa exige um receptor no programa original |
| Rádio e Mídia | Última sintonia, nome RDS quando válido, origem da mídia, duração, posição e estado | [Sintonia no grupo 111](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/rds-pipeline.md#L99-L126) e [tempo no grupo 42](https://github.com/dmaniaa/rcd330-fw/blob/main/src/hmi/control_logic/subsystem/proxy_decoders.cpp#L143-L162). Não demonstram som nos alto-falantes |
| Som e Balanço - Fader | Volume bruto, mudo e posição na vista da cabine, com cursor somente se os dois eixos forem válidos | [Seletores de áudio](https://github.com/dmaniaa/rcd330-fw/blob/main/src/hmi/display/page/sound/vtonesetupfaderbalance.cpp#L16-L24), grupo 63, evento 0, itens 11 e 12. A unidade original continua responsável pelo ajuste |
| Desde a partida, Desde o abastecimento, Longo tempo e Modo de condução | Mesma escala do Jetta nas três viagens, indicação do perfil recebido | Entradas normalizadas do projeto. A primeira e a terceira viagem também aceitam leituras do grupo 198 da 5532 PQ LS emulada |
| Climatização e bancos | Sete combinações de saída, animações, temperaturas, avisos e bancos independentes, sem comandos de toque | Somente com evento confirmado pelo hospedeiro. Os ensaios usaram dados sintéticos. [Limitação da referência PQ](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L106-L110) |

A API aceita coordenadas locais ou uma sequência de eventos de entrada com calibração por sessão. A segunda opção foi testada com a matriz da cópia PQ LS, sem abrir dispositivos. Uma perda de sincronização revoga o acesso. A conversão RGB para BGRX valida o tamanho da linha e do destino privado. A exibição efetiva e a concessão exclusiva de toque continuam exigindo um hospedeiro da central. Os pedidos de abertura de funções originais têm apenas um receptor de teste. Nenhum deles envia comandos VMF ao veículo.

O leitor mantinha as indicações de estacionamento ao desconectar, mas zerava essas indicações no repouso do grupo 12. Agora o repouso invalida as leituras comuns e preserva o aviso e os dois grupos de sensores. Um aviso novo durante o repouso também bloqueia a retomada. O teste cobre a saída de repouso com o aviso fechado e um dos grupos ainda ativo. A exibição de climatização ou de bancos cancela o toque iniciado na página anterior e some após quatro segundos, salvo interrupção anterior da central.

Na suíte ampliada, 166 quadros passaram no ARM isolado. As duas execuções nativas com recursos externos e internos produziram 191.232.000 bytes idênticos. A habilitação de tela, os toques e as leituras desse teste são artificiais. No teste separado com os serviços da 5532 PQ LS, a primeira execução não observou a segunda entrada de ré em oito segundos na oitava etapa. Na repetição sem alterar o limite, as dez etapas passaram. Não foi determinada a causa da falha intermitente. Nove capturas foram idênticas à referência e uma variou apenas nos 78 pixels do cursor. A tela original permaneceu no antifurto. O observador identificou um informe de sintonia. Não identificou informes válidos de tempo de mídia, balanço ou fader nessa partida. A entrada pelo botão sem obstáculo foi exercitada apenas no ensaio sintético.

**Limite da entrega.** Ainda falta a integração com o processo original que fornece e revoga o foco de vídeo e toque após a autenticação. O Bluetooth registrado em [Conexões](CONEXOES.md) oferece telefonia e mídia. O [manual da VW](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-t-cross/my22/Manual%20R%C3%A1dio%20Composition%20Touch%20340.pdf#page=32) descreve os perfis disponíveis. Não foi identificado um serviço Bluetooth que registre a UI23 na central. A biblioteca não inicia sozinha. Nenhum pacote de instalação foi criado.

### Leitura direta da 5532 PQ LS, viagem e óleo

O adaptador `tools/jetta_live/link23.c` usa a biblioteca `libvmf_client.so` da central de referência. A inscrição é passiva. Cada chamada lê até 32 mensagens e informa se há mais trabalho antes de desenhar ou processar toque. Um pacote truncado, uma falha do cliente, um relógio regressivo ou uma interrupção de 2,5 segundos encerram a sessão. O processo que chamou o adaptador ainda precisa fornecer as quatro funções de `ui23_host`. A biblioteca VMF não concede o visor nem o toque.

O [relato de uso da 5532 na 187C](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) descreve uma atualização de software. A [implementação de uma camada gráfica](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/homebrew-launcher.md#L354-L388) pode cobrir a tela de fábrica. O [ensaio naquele carro](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L91-L110) não tinha sensores de estacionamento. Essas fontes não demonstram uma transferência do visor e toque com devolução automática ao antifurto e ao ParkPilot.

Na referência PQ LS, um ensaio variou os sinais do veículo virtual e observou os eventos 198/0 após o processamento pelo VIP. A [tabela PQ](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L1591-L1613) fornece as posições dos campos. A [documentação de outro aparelho VW](https://github.com/mrnfrancesco/4nsf-devkit/blob/b4530307aa79668cb288eb7db0e57de2f8056990/docs/car/can-signals.md#L166-L202) associa as duas memórias à viagem individual e à total. O [manual do Jetta 2014, página 33 do PDF](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-jetta/my-2014_142-5b1-jbj_66.pdf#page=33) documenta duas memórias automáticas, a individual e a total. Não atribuímos a nenhuma delas a função de registrar a viagem desde o abastecimento.

| Leitura | Seletores de valor, em hexadecimal | Tratamento |
|---|---|---|
| Desde a partida | CD, CE, CF, D0, D1, D2, D3 | Distância, consumo, unidade de consumo, minutos, unidade de distância, unidade de velocidade, velocidade média |
| Longo tempo | D4, D5, D6, D7, D8, D9, DA | Consumo, unidade de consumo, minutos, distância, unidade de distância, velocidade média, unidade de velocidade |
| Temperatura do óleo | DB e DD | [Valor bruto menos 60 °C e sinal de falha](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L1072-L1093). Toque no relógio da direita para alternar tensão e óleo |

O primeiro byte do informe diferencia valor e estado. No perfil ensaiado o segundo byte é 2 e o tamanho do valor é 11 bytes. O leitor descarta um campo quando recebe indicação de indisponibilidade. A distância e a velocidade requerem a indicação métrica. O consumo aceita décimos de l/100 km ou de km/l, com conversão do primeiro para km/l. Unidades não identificadas e valores inválidos ficam em branco com traços. No ensaio da mensagem MFA1, a variação da autonomia não produziu uma leitura de alcance confirmada. A memória do abastecimento continua independente das outras duas.

O ensaio inicial mostrou que as duas leituras de marcha podiam chegar antes dos dois grupos de estacionamento. A biblioteca agora aguarda um informe completo de cada grupo de quatro sensores após partida, repouso, retomada e desconexão. Informes durante o repouso podem registrar uma ocorrência, mas não podem desfazê-la. Um toque com duração de 1,5 segundo ou mais não ativa uma página ao ser solto, mesmo que o hospedeiro continue renovando a exibição. A calibração ainda depende de eventos atribuídos pelo hospedeiro.

#### Resultado dos ensaios da revisão

A comparação dos 185 quadros nativos com e sem recursos embutidos deu imagens idênticas. No ARM emulado, os testes passaram com as autorizações e os toques de ensaio. A verificação da partida com a interface original em primeiro plano completou as dez etapas de aproximação e ré na execução final, com zero pixels alterados nas dez capturas da tela do antifurto. Uma execução anterior perdeu a confirmação de saída de ré em oito segundos. O botão isolado continua testado apenas como evento sintético. Não houve teste de bipes nem transferência física de tela.

As leituras do grupo 16/3 e 162/0 acompanharam 26, 68 e 0 km/h na mesma sessão. A primeira tentativa de decodificar as viagens havia presumido byte 1 igual a zero. A captura mostrou 2 e tamanho 11 na mensagem de valor, e o leitor foi corrigido. Na reprodução local dos 14 valores registrados em uma das sessões, o leitor apresentou 32 km, 1 h 12 min, 43 km/h, 12,5 km/l e 81 °C de óleo. A segunda memória retornou 86 km, 1 h 55 min e 8,6 km/l. Faltaram D9 e DA nessa captura, e a velocidade média permaneceu sem leitura. Outras sessões mostraram variação de D9 e DA. Não se combinaram dados de sessões distintas.

Nas primeiras tentativas, o ensaio integrado de viagem ficou incompleto. Houve avisos de indisponibilidade de envio VMF e uma desconexão na inicialização. A espera do ensaio para a partida a frio é de 120 segundos e o prazo por resposta é de oito segundos.

### Conferência com a 5532 LS indicada pelo proprietário

Antes da partida em QEMU, o teste compara 15 arquivos da área de preparação com o TAR original, incluindo inicialização, interface, calibração do toque, cliente VMF e serviços do veículo. Isso verifica os arquivos de entrada. A codificação de teste e as leituras não foram obtidas da central física.

O observador passou a consultar os campos da própria biblioteca ARM no mesmo ciclo em que ela recebe os eventos, sem manter uma segunda cópia do decodificador de viagens. Uma sessão completa confirmou as duas viagens virtuais (32 km em 72 min, 43 km/h, 12,5 km/l e 86 km em 115 min, 40 km/h, 8,6 km/l), 81 °C de óleo, sinalização de falha do óleo e as três leituras de velocidade. A memória desde o abastecimento e a autonomia ainda não têm fonte confirmada.

O teste de ParkPilot compara, na mesma etapa, os quatro códigos de cada eixo registrados pela aplicação de fábrica e recebidos na biblioteca. São quatro valores distintos por eixo para detectar inversões de posição, com a mesma sequência nos dois eixos virtuais. Dez etapas de aproximação, ré, afastamento e sobreposição passaram com prioridade da tela VW. A ativação exclusiva pelo botão físico continua sem reprodução integrada. O teste não concede o visor nem o toque à UI23.

O proprietário esclareceu que os avisos dos botões físicos do ar e dos bancos apareciam somente no rádio anterior. No vídeo da 187C, aos 29–31 s os dois aquecimentos indicam três barras e o painel de climatização mostra LO. A multimídia continua exibindo mídia. Aos 58 s, durante o ajuste dos bancos, os ajustes do sistema permanecem na tela. O vídeo documenta o comportamento visual. Não contém uma captura da rede CAN.

### Climatronic no Jetta 2014 e na 187C

O proprietário confirmou que o rádio original era o [RCD 510](HISTORICO-MIB2.md#rádio-anterior-do-jetta-highline-tsi-2014). A referência de origem dos estados é o painel Climatronic J255. O [esquema VW 468](https://www.vag-technique.fr/ext_files/ssp/vw/SSP_468_The_Jetta_2011.pdf#page=40) mostra a ligação das redes de conforto e entretenimento pelo gateway J533. O [mapa comunitário PQ35/PQ46](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/pq-ican-dbc-and-rcd330-mapping.md#L128-L134) identifica `BAP_Clima` (0x6DB) no sentido gateway → rádio. O canal `BAP_OPS` (0x6DA) é independente. Ainda não há leitura da rede deste carro para confirmar os identificadores ou a negociação das funções.

O pacote LS contém `CLIMATE_ATTR=TRUE`. Em separado, `python3 -B tools/verify_jetta_5532.py --ui23` compara uma lista candidata em `vipImage.bin` do arquivo original com a [lista de recepção publicada para outra versão PQ](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/pq-ican-dbc-and-rcd330-mapping.md#L60-L95). Os 32 identificadores coincidem. A lista inclui o ParkPilot e não contém 0x6DB nem as quatro mensagens periódicas abaixo. Isso sugere uma limitação de encaminhamento antes da interface. A comparação não determina todos os caminhos do processador, sua configuração persistente ou a versão efetivamente gravada no carro.

Para identificar os eventos recebidos, o leitor acompanha dez campos candidatos do grupo 112/1 em modo de observação. A referência é a [decodificação comunitária da R340](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/proxy_decoders.cpp#L1067-L1103). A [tela de aquecimento reconstruída](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/page/climate/vClimate_seatheater_popup.cpp#L132-L141) trata os quatro índices de forma diferente dos nomes do decodificador. Por isso, nenhum índice foi atribuído ao motorista ou ao passageiro.

O campo diagnóstico `bapClimateCandidates` indica presença recente de temperaturas, saídas, estado geral, sincronização e quatro canais de banco, nessa ordem. Campos inválidos, em repouso ou sem atualização por 500 ms ficam ausentes. O observador de teste acumula apenas a presença dos campos na sessão. Não transforma o recebimento em autorização de tela. As indicações de clima e banco continuam dependendo de eventos confirmados, somente para leitura.

### Resultado da repetição em QEMU

Duas partidas não chegaram à confirmação de prontidão da interface original em 120 segundos. O teste iniciava o RH850 antes de existir o canal de comunicação com o ARM. O teste agora abre primeiro o servidor do ARM, aguarda o socket e inicia o RH850, seguindo a sequência do lançador da bancada. Os scripts de partida da 5532 permanecem intactos.

As duas partidas seguintes completaram os ensaios. Na primeira, a aplicação de fábrica e o leitor da UI23 concordaram nos dois eixos em seis transições de aproximação ou afastamento. Durante as dez etapas de estacionamento, a variação de imagem ficou restrita ao cursor do antifurto. Na segunda, os dois canais de velocidade concordaram em 26, 68 e 0 km/h e os de rotação em 840, 2.370 e 0 rpm. As duas viagens, o óleo e sua falha também passaram no mesmo ensaio.

Nenhum dos dez campos candidatos de climatização e bancos apareceu nessas duas sessões. Elas exercitaram estacionamento e viagens, sem atuação dos botões de climatização. Os testes sintéticos cobrem a interpretação, o descarte e a expiração dos campos. O recebimento na 187C continua sem verificação. O leitor permanece passivo, sem permissão para assumir o visor ou o toque.

### Ensaio de climatização PQ com a 5532 LS

A opção `VST_TEST_CLIMATE23=1` valida também a cópia do processador CAN usada pelo QEMU contra o pacote LS. O teste usa apenas o canal local do emulador. Primeiro envia uma viagem virtual conhecida. Em seguida alterna entre repouso e atividade dos [estados de A/C e bancos](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L303-L334) e da [distribuição e ventilação](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L1443-L1497). Depois reproduz as respostas Klima1 descritas abaixo e confere a chegada de uma temperatura de óleo conhecida.

| Mensagem de referência | ID | Bytes | Período | Campos usados no ensaio |
|---|---|---|---|---|
| mClima_1 | 0x3E1 | 8 | 100 ms | A/C, compressor, vidro traseiro, carga do ventilador |
| mClima_2 | 0x3E3 | 8 | 800 ms | Códigos brutos distintos para os bancos esquerdo e direito |
| mClima_3 | 0x5E1 | 7 | 200 ms | Chave geral, recirculação, desembaçamento e distribuição |
| mClima_4 | 0x5E3 | 8 | 400 ms | Temperaturas medidas e ventilador dianteiro |

Nas duas execuções, a viagem e o óleo chegaram ao leitor. Nenhum dos dez campos candidatos de clima e bancos apareceu. A base PQ inclui mensagens para outros destinatários, como o aquecedor auxiliar e rádios Škoda. O ensaio usa dados sintéticos e não reproduz uma sessão negociada de `BAP_Clima`. Não se deve converter códigos brutos dos bancos em níveis, usar temperaturas medidas como valores selecionados ou preencher sinais ausentes com zero. A integração continua somente para leitura e requer confirmar quais eventos a 187C recebe e encaminha.

### Leitura de respostas Klima1 e resultado na 5532 LS

O [mapa de comunicação de veículos PQ](https://github.com/MIGINC/BAP_RE/blob/f18e1adb17d6d939eab2033b751607a15ea7a9dc/docs/platforms/can-id-map.md#L37) identifica respostas do módulo no ID 0x6DB, por meio do gateway. Esse ID também pode transportar o grupo lógico Klima2. A implementação reconhece apenas Klima1. A presença da opção [CLIMATE_ATTR](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/coding.md#L274) no aplicativo da 5532 não comprova a entrega dessas respostas.

Usamos uma [captura do Passat B7](https://github.com/MIGINC/BAP_RE/blob/f18e1adb17d6d939eab2033b751607a15ea7a9dc/Traces/PQ/README.md#L9) feita na rede de conforto, com [campos Klima1 DF 3.3](https://github.com/MIGINC/BAP_RE/blob/f18e1adb17d6d939eab2033b751607a15ea7a9dc/docs/catalogue/lsg01-klima1-df3.3.md). O arquivo `tools/jetta_live/fixtures/pq33_rx.crtd` contém só as 90 respostas. Os quatro pedidos do rádio foram removidos. A licença e a procedência estão em `fixtures/LICENSE.txt`. O Jetta pode anunciar outra versão e lista de funções.

| Caminho testado | Resultado |
|---|---|
| Respostas entregues diretamente ao leitor | O estado inicial não abre tela. Houve uma mudança de A/C e duas mudanças de ventilação. Os dois bancos permaneceram com código zero na captura. |
| Biblioteca da interface em ARM | O ambiente de teste entregou à biblioteca a inicialização segmentada e as mudanças. O teste incluiu animação do ventilador, avisos de bancos com níveis sintéticos e interrupção por estacionamento. A versão ARM completou 192 quadros com permissão de teste. |
| Respostas entregues ao processador virtual da 5532 LS | A viagem e o óleo usados como controles chegaram. Não houve evento 52/1 nem novo campo candidato em 112/1. Os [dois canais internos](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/ipc-and-vgw.md#L122-L123) têm finalidades distintas. Nenhuma sessão BAP foi negociada com um carro. |
| ParkPilot e acesso | A aplicação VW manteve o visor na sessão com a 5532. O observador não recebeu autorização. Na sessão isolada, a interface devolveu a permissão de teste ao detectar um sensor mesmo com o aviso de banco ativo. |

Na execução combinada, o teste ARM e o do ParkPilot terminaram. A partida seguinte da 5532 para o clima não alcançou a confirmação do aplicativo em 120 s. A repetição isolada com a mesma biblioteca recompilada e um disco temporário novo completou o ensaio e confirmou a ausência de eventos de climatização nos dois canais observados. A partida que falhou não entra na contagem de quadros reproduzidos.

A entrada `ui23_klima33_rx` em `surface23.h` requer que o hospedeiro forneça a trama CAN original, o relógio monotônico e uma autorização vigente. O leitor não envia comandos. Só aceita o formato de inicialização completo da captura. Os sinais periódicos atualizam a referência sem abrir avisos. A alteração de uma propriedade isolada exibe apenas seu aviso, sem inferir temperaturas ou saídas. A referência dos bancos requer a zona do motorista e os quatro códigos individuais por assento em `ui23_heat_codes`. Sem essa calibração o aviso dos bancos permanece desativado. Os ensaios de desembaçadores e dos níveis dos bancos usam dados sintéticos.

A recepção bruta no hospedeiro continua sem fonte comprovada na 187C. A biblioteca não associa pacotes internos desconhecidos a quadros CAN, não altera o microcontrolador original e não assume o visor na inicialização. A experiência separa o teste do leitor do teste de entrega. Não demonstra impossibilidade física de recepção.

Para executar com os recursos privados da bancada, use o diretório do atlas em `VST_UI23_LAB` e o script `tools/jetta_live/check_surface23.sh`. As opções independentes `VST_TEST_ARM=1`, `VST_TEST_VMF23=1`, `VST_TEST_PQ23=1` e `VST_TEST_CLIMATE23=1` habilitam a execução ARM isolada, o estacionamento com o aplicativo de fábrica, as memórias de viagem e o ensaio do ar com a 5532, respectivamente. O teste local do leitor roda também em `sh tools/jetta_live/check_telemetry.sh`. O script não cria mídia de atualização.

### Jetta 2014 TSI com RCD 510 de fábrica

O proprietário confirmou o modelo anterior e a exibição de avisos do ar e dos bancos. O [manual do RCD 510](https://www.vwgolfcommunity.com/download/rcd510.pdf#page=36) descreve o tempo de exibição das alterações do ar em veículos equipados. Há um [relato sobre a troca do rádio no Jetta](https://www.team-bhp.com/forum/car-entertainment/164794-ice-upgrade-vw-jetta-4.html) compatível com a perda dessa indicação. Essas fontes não fornecem uma sequência de mensagens.

Não localizamos uma captura pública identificada como proveniente da rede do rádio de um Jetta 2014 2.0 TSI brasileiro com acionamentos do Climatronic e dos dois bancos. O [jetta-can](https://github.com/fweiss/jetta-can#readme) usa um painel de instrumentos avulso. O [relato no CANhack](https://www.canhack.de/viewtopic.php?t=2128) trata de um Jetta TDI 2013. A [tabela do Jetta A6 da Racelogic](https://www.racelogic.co.uk/_downloads/vbox/Vehicles/Other/Docs/Volkswagen-Jetta%20%28A6%29%202011-2018.pdf#page=4) cobre sinais da rede de 500 kbit/s. Os campos de climatização e bancos não estão nessa tabela.

O verificador do pacote LS encontrou 32 identificadores na lista candidata do VIP. Estão presentes 0x6DA, 0x555, 0x629, 0x62B e 0x62D. Estão ausentes 0x6DB, 0x3E1, 0x3E3, 0x5E1, 0x5E3 e 0x529. A [tabela da rede de entretenimento PQ](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L1944-L1945) separa o estacionamento do ar. A presença de um identificador na lista não comprova a entrega de seus campos ao aplicativo, e a ausência não descarta outra via de recepção.

No HMI `44ccad42…`, os cinco bytes de zona seguem a ordem para-brisa, painel, pés, modo (3 = AUTO) e um quinto byte que a página original nunca lê. O quinto é candidato a ventilador, sem confirmação: a tela Diagnóstico mostra os cinco como chegam. O HMI não recebe o botão do A/C nem a recirculação; eles dependem da [ponte](../tools/jetta_bridge/README.md#climatização).

**O clima inteiro para no módulo CAN (VIP), antes do Linux.** O `vipImage.bin` da 5532 (`a54a6bba…`) tem uma única lista de recepção PQ, em 0x5A274: 32 identificadores em uma tabela de 41 posições. 0x6DB, 0x3E1, 0x5E1 e 0x5E3 não estão nela. 0x555, presente na lista, só ocorre ali no arquivo inteiro, portanto não há uma segunda lista PQ que uma codificação possa ativar. A [análise pública do VIP PQ](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/cluster-integration.md) chega ao mesmo resultado: cinco blocos BAP e nenhum deles é o Climatronic (LSG 0x01). Os campos de clima e banco existem na HMI porque o mesmo programa atende a plataforma MQB. Isso explica por que os avisos da RCD 510 sumiram na 187C, também para temperatura e bancos.

Entre os 32 quadros aceitos, os sinais ligados ao ar são pedidos de corte de carga (0x35B, 0x571), não o estado dos botões. O desembaçador traseiro de 0x470 está no byte 5, e o VIP guarda só os bytes 0 e 1.

Com autorização do proprietário, `tools/vip_climate` cria uma cópia do VIP que entrega cinco dessas mensagens ao Linux, e a UI23 passou a lê-las. O filtro de hardware já as aceitava; só a busca por software as rejeitava. O resultado foi testado no QEMU e entrou no pacote UI23 5548. Nunca foi gravado em central. O VIP também controla energia, CAN e o estado do código antifurto; essas rotinas ficaram iguais. Os limites e o risco de gravação estão no [README da ferramenta](../tools/vip_climate/README.md).

A UI23 assume a página original 0x1f quando a central está ligada e desbloqueada. Com o rádio em espera ou a tela apagada, a página original continua atendendo o pedido, porque ela acende a tela e fecha sozinha.

#### Autonomia e consumo instantâneo

O leitor opcional `ui23_pq_mfa1_rx` em `tools/jetta_live/surface23.h` aceita somente quadros 0x629 de 7 ou 8 bytes entregues pelo hospedeiro autorizado. O [mapa de sinais PQ](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L1581-L1590) e o [registro de interpretação de outra unidade VW](https://github.com/mrnfrancesco/4nsf-devkit/blob/b4530307aa79668cb288eb7db0e57de2f8056990/docs/car/can-signals.md#L156-L202) fundamentam a leitura. A biblioteca não abre o barramento, não envia consultas e não inicia a exibição por conta própria.

| Campo compartilhado entre as três páginas | Critério de exibição |
|---|---|
| Autonomia | Bits 16 a 29 em km, bit 30 ativo e 31 inativo. Zero é válido. 0x3FFE e 0x3FFF apagam a indicação. Expira em 10 s. |
| Consumo atual | Bits 0 a 11 em décimos. Códigos 1, 2 e 8 indicam l/100 km, km/l e l/h. A indicação some após 2,5 s, com unidade desconhecida ou com 0xFFE ou 0xFFF. |

Os campos expiram independentemente e são descartados ao perder o foco. A autonomia atual também pode vir de uma viagem completa confirmada pelo hospedeiro. O leitor não calcula a viagem desde o abastecimento a partir das outras memórias.

O teste isolado em ARM completou 223 quadros com toque, foco e dados de teste. Incluiu expiração, zero, unidades incompatíveis, interrupções pelos sensores e devolução do foco ao hospedeiro de teste. O teste não concede foco na central física.

#### O que a 5532 publicou

Na primeira execução completa com o aplicativo VW, o observador passivo registrou as mudanças de valores do grupo 198/0, com segundo byte 2. A entrada do ensaio foi o processador virtual da 5532 LS. Os quadros abaixo são sintéticos. As duas memórias, as variações de rotação e velocidade e a indicação de falha de óleo funcionaram como controles positivos.

| Ensaio no emulador | Observação |
|---|---|
| 0x629 com 8 bytes, bytes 2 e 3 de FB 41 para C8 40 | O alcance codificado mudou de 507 para 200 km. Nenhum seletor de valor observado acompanhou a mudança. |
| 0x629 com consumo de 80 para 32 e mudança da unidade de alcance | O seletor CA passou de 80 para 32. A unidade do consumo ainda precisa de confirmação independente antes de exibir o valor desse seletor. |
| 0x555 com byte 4 de 32 para 68 e byte 7 fixo | Não apareceu uma mudança correspondente à pressão. Ao alterar o byte 7 de 8E para 90, DB passou de 142 para 144, como esperado para o óleo. |

Uma das sete execuções exploratórias completou a verificação. As outras seis ficaram sem confirmação de partida do aplicativo, sem confirmação dos sensores livres ou sem o controle positivo da primeira viagem. Não usamos tentativas incompletas para concluir que um sinal estava ausente. Os resultados não demonstram a entrega de quadros brutos ao processo da interface nem confirmam potência, pressão relativa do turbo, temperatura do líquido ou níveis reais dos bancos.

### Integração com a 187C 5532 LS após a troca da RCD 510

O proprietário confirma que via os avisos dos botões do climatizador e dos bancos na RCD 510. Eles não aparecem na 187C. Um [relato no tópico do Jetta no Team-BHP](https://www.team-bhp.com/forum/car-entertainment/164794-ice-upgrade-vw-jetta-2.html) descreve uma troca da RCD 510 para a família RCD 330 em um veículo com personalização Škoda com perda da indicação de climatização e preservação do estacionamento. Esse relato ajuda a distinguir os dois canais. Não determina a codificação da 187C brasileira.

#### Consumo no serviço original

No QEMU, com a 5532 LS, o mesmo consumo virtual de 8,0 foi mantido enquanto o código de unidade mudava de 1 para 2 e depois 8. O seletor CC de 198/0 acompanhou a unidade. Com o código 8 fixo, o seletor CA passou de 80 a 8 quando a entrada passou de 8,0 a 0,8. Os códigos e a escala também constam na [documentação de outra implementação VW](https://github.com/mrnfrancesco/4nsf-devkit/blob/b4530307aa79668cb288eb7db0e57de2f8056990/docs/car/can-signals.md#L156-L202).

A biblioteca agora lê esses dois campos diretamente do VMF para as três páginas de viagem. Cada campo expira em 2,5 segundos. A tela mostra l/100 km, km/l ou l/h somente quando recebe o par completo e válido. O código 3, valores reservados e estados de indisponibilidade ocultam a indicação. A entrada opcional de quadro completo 0x629 tem prioridade enquanto recente. O leitor não mistura valor de uma fonte com unidade da outra. A autonomia continua dependendo de um informe separado.

#### Dados EXLAP

O verificador encontrou os oito nomes abaixo no catálogo do pacote LS. A entrada `ui23_exlap_rx` aceita um único elemento XML `Dat` de até 512 bytes, entregue por uma fonte autorizada, com hora monotônica e autorização de tela vigentes. Usa a biblioteca Expat presente na 5532. Não abre conexão nem inicia sessão EXLAP.

| Dados | Comportamento na UI23 |
|---|---|
| `currentOutputPower`, `currentTorque`, `coolantTemperature` | O relógio direito oferece essas opções só com amostras recentes. Se o dado selecionado expirar ou vier com erro, aparecem traços. |
| `absChargingAirPressure`, `relChargingAirPressure` | Pressão absoluta em bar e pressão relativa em porcentagem, conforme a [descrição da VW publicada pelo W3C](https://www.w3.org/submissions/viwi-service-car/). O leitor descarta zero bar absoluto e aceita zero por cento. |
| `cycleConsumptionPrimary` | Média na página desde o abastecimento somente se a fonte confirmar o período. A conversão de 7,9 l/100 km resulta em 12,7 km/l. Não preenche distância, tempo ou velocidade. |
| `seatHeater_zone1`, `seatHeater_zone2` | Requer calibração das duas zonas e dos níveis de cada lado. Uma mudança abre o aviso apenas após um estado inicial válido e com leitura recente dos dois lados. |

A [captura pública MQB](https://github.com/OneB1t/VcMOSTRenderMqb/tree/27ea74abfcd77c16b5a5bdad3a0bfee24f707ab9/RESEARCH/exlapResearch/realdata) serviu para conferir formato e erros. De 28 elementos, 15 passaram na validação de formato e valor antes da calibração. Os outros 13 continham dois erros de disponibilidade e 11 leituras de zero bar absoluto. As duas leituras de banco indicavam aquecimento desligado. Os testes de aquecimento ligado usaram códigos sintéticos. Não há perfil de calibração ativo por padrão. A leitura ao vivo desses sinais no Jetta permanece sem confirmação.

#### Partida, toque e prioridade da aplicação original

O [projeto comunitário para a 5532](https://github.com/ergosteur/rcd330-noname-mods/blob/main/docs/homebrew-launcher.md#L11-L21) abre o menu com um comando manual. Sua [camada de vídeo](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/homebrew-launcher.md#L368-L383) pode cobrir a aplicação de fábrica. No [ensaio em veículo](https://github.com/ergosteur/rcd330-noname-mods/blob/main/re-notes/vehicle-data-bap-vgw.md#L92-L101) não havia sensores de estacionamento. Não há ali uma confirmação para os oito sensores deste carro.

No ensaio em QEMU, a variação de 0x497 não reproduziu uma abertura confirmada do ParkPilot pelo botão. A aplicação VW conserva o visor. A UI23 não interpreta partida, consumo, estado da marcha ou ausência de obstáculos como autorização de acesso. O ensaio com foco de teste confirmou a interrupção do aviso de banco diante de atividade de estacionamento e a exigência de nova permissão. Falta identificar o mecanismo de transferência do visor e do toque após a autenticação e o retorno prioritário ao ParkPilot com ré, botão ou proximidade.

#### Reprodução

Na raiz do projeto, `sh tools/jetta_live/check_telemetry.sh` inclui os testes locais de mensagens e erros. Para repetir a conferência pública, defina `VST_EXLAP_SAMPLE` com o caminho para um arquivo texto contendo apenas os 28 elementos Dat, um por linha, dos oito arquivos de mesmo nome do diretório público citado acima. Não inclua negociação de sessão.

Com `VST_UI23_LAB` definido para o diretório de recursos locais, `VST_TEST_ARM=1 sh tools/jetta_live/check_surface23.sh` exercita o desenho e toque com entradas de teste. A opção `VST_TEST_PQ23=1` testa a entrega dos eventos de viagem no serviço original emulado. Houve partidas incompletas e uma tentativa em que o valor expirou antes da troca de unidade. Com a transmissão virtual mantida até a confirmação, chegaram as cinco combinações de valor e unidade, incluindo a unidade inválida. O teste verifica os eventos decodificados, além do recebimento pelo emulador.

Nenhum desses ensaios escreve na central, disponibiliza um atualizador ou valida o uso em uma 187C física.

### 187C 5532 LS · ligação ARM, toque e prioridade do ParkPilot

#### Compatibilidade da partida

A referência local é o pacote 5532 LS informado pelo proprietário. O [relatório da 5532 ROW](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/docs/firmware-reports/5532.md#L42-L53) identifica AP_VER 5.9.9.9. O arquivo local indica 7.5.0.3. Depois de verificar o SHA-256 do pacote LS, `python3 -B tools/verify_jetta_5532.py --ui23` compara os [identificadores publicados](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/docs/firmware-reports/5532.md#L220-L224). Coincidem `opt/hmi` e `opt/launch.sh`. Difere `vipImage.bin`. A comparação serve para identificar componentes. A compatibilidade do conjunto e o direito de exibir uma camada após o antifurto continuam sem comprovação.

O [relato da 187C no Team-BHP](https://www.team-bhp.com/forum/car-entertainment/216178-vw-rcd330-340-head-unit-firmware-update-modification.html) trata de atualizações. O lançador comunitário citado acima abre por comando manual. Nenhum dos dois demonstra uma entrega conjunta de visor e toque após a autenticação com retomada automática pelo ParkPilot do Jetta.

#### O que foi integrado

- A biblioteca ARM inclui o cliente de eventos VMF da 5532. A cada chamada de `ui23_link_frame`, a biblioteca processa os avisos pendentes antes do toque e do desenho. Com fila ainda cheia, adia ambos. Ao perder a conexão, encerra a sessão e libera a camada.
- O toque repetido na mesma posição funciona se o dispositivo omitir coordenadas que não mudaram. Os eixos só podem ser reutilizados na mesma sessão de foco. Relatórios vencidos ou incompletos são descartados.
- Uma solicitação de exibição do estacionamento ou uma falha de sensor impede o desenho. O retorno depende de liberação e foco válidos. As falhas dianteira e traseira são tratadas separadamente. O pedido de abertura foi testado com mensagens construídas localmente. Falta confirmar o evento do botão físico.
- No ensaio com os processadores emulados, variar o bit 23 de 0x497 fez o campo 162/2 passar de 0 para 1 e retornar a 0. O [catálogo PQ](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/uhv-nar-analysis/catalogs/pq_ican_signals.tsv#L851-L873) associa esse bit a um pedido de atenuação de áudio do estacionamento. A [tabela VMF](https://github.com/dmaniaa/rcd330-fw/blob/main/docs/ipc-and-vgw.md#L117-L122) também relaciona o campo ao estacionamento. O leitor mantém o valor bruto e deixou de mostrá-lo como freio de mão.

#### Limite dos testes

Com `VST_UI23_LAB` apontando para os recursos, execute na raiz do projeto os ensaios separados abaixo.

```sh
VST_TEST_ARM=1 sh tools/jetta_live/check_surface23.sh
VST_TEST_VMF23=1 sh tools/jetta_live/check_surface23.sh
```

O primeiro ensaio apresentou 274 quadros com foco, veículos e toques de teste. O verificador encontrou as 20 importações necessárias nos arquivos da LS. A opção `VST_UI23_COMPONENT` com um caminho de saída novo, apenas no primeiro comando, preserva a biblioteca ARM de laboratório. A biblioteca depende de uma aplicação hospedeira.

No segundo ensaio, a aplicação original e o leitor concordaram nas seis comparações dos oito sensores durante dez transições virtuais de ré, aproximação e afastamento. O observador usa `no_grant` deliberadamente. Assim o teste comprova a leitura passiva e não permite concluir se a 5532 concede ou recusa acesso depois da autenticação. Os testes de estacionamento não confirmam os sinais de climatização ou bancos.

Ainda falta um mecanismo da central que carregue a biblioteca na partida e na retomada, forneça foco e eventos de toque válidos após o antifurto e possa interromper vídeo e toque imediatamente para o ParkPilot por ré, botão ou aproximação. O teste completo requer também o retorno à interface após o estacionamento. Não houve alteração do atualizador, do antifurto ou da aplicação original.

### Partida do lançador residente na 187C LS

No [lançador do GitHub](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/tools/homebrew/hb_launcher.c#L2304-L2316), a opção `--app` inicia uma sessão sem aguardar a combinação de teclas. Ela pressupõe um programa já iniciado. Ao sair de um aplicativo filho, [o processo pai tenta reassumir a tela e o toque](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/tools/homebrew/hb_launcher.c#L2112-L2125). O código aceita uma [camada de vídeo já em uso](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/tools/homebrew/hb_ui.h#L432-L445) e pode continuar se a [reserva do toque falhar](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/tools/homebrew/hb_ui.h#L650-L668). Fechar só o filho numa manobra poderia deixar o menu do pai sobre o ParkPilot. As [notas sobre energia](https://github.com/ergosteur/rcd330-noname-mods/blob/0888b66f2c7e32aaf5c4afd30ccfb1886bf63554/re-notes/power-state-messages.md#L109-L138) tratam de ligar, suspender e desligar. Não documentam uma entrega de visor e toque depois da autenticação.

A adaptação em `tools/jetta_live/launcher23.c` usa uma única sessão com abertura direta no processo que hospeda a UI23. O código de terceiros e os arquivos da VW permaneceram intactos. O leitor inicia com o sistema de teste e descompacta os recursos antes de assinar os grupos VMF. Assim ele começa a esvaziar a fila assim que o serviço confirma a inscrição. Se o serviço ainda estiver indisponível, repete com intervalos de 100 ms a 1 s. Enquanto a VW precisar da tela, a rotina continua lendo os eventos. A abertura ocorre sem atalho quando há tanto uma autorização nova de vídeo e toque quanto os informes necessários do veículo. A calibração é reaplicada a cada concessão e a tela ignora toques anteriores ao primeiro quadro.

O teste local usa a calibração de `etc/pointercal` da LS e um hospedeiro de teste. Abrange inicialização antes do VMF, descarte de toque de uma sessão anterior, aviso de estacionamento atrás de 32 mensagens, sobreposição de ré e obstáculo, retomada, perda de comunicação e recuo do relógio. Uma solicitação do ParkPilot entre pressionar e soltar cancela o gesto.

Em um ensaio de partida no QEMU, o primeiro conjunto de 500 eventos incluiu 2 pedidos de retomada, 10 informes de alimentação e 10 informes dos grupos de sensores. Depois de encerrar a inscrição e reabri-la 300 ms mais tarde, vieram mais 500 eventos. As duas fontes de marcha continuaram transmitindo, mas não se repetiram os informes de alimentação e dos sensores nesse intervalo. Os totais dependem da ordem de partida. O resultado justifica manter o cliente conectado em segundo plano. Uma interrupção real exige novos dados para reabrir.

Na tentativa em que o programa assinou o VMF antes de preparar as imagens, houve erros de envio e uma desconexão após 200 mensagens na segunda sessão. Com os recursos preparados antes da inscrição, o teste terminou sem perda de conexão. Dos primeiros 500 eventos, 11 eram de alimentação e 10 eram dos sensores. Nos 500 após reabrir, essas contagens caíram para zero e as fontes de marcha ainda entregaram 7 e 15 mensagens. A UI23 ficou em espera sem reutilizar os valores antigos. A execução separada de estacionamento confirmou as dez transições virtuais. Os oito sensores coincidiram nas seis comparações com a aplicação VW e a única diferença visual observada na tela de código foi o cursor.

Para repetir com o cache local da LS e `VST_UI23_LAB` definido, use `VST_TEST_VMF23=1 VST_TEST_LATE23=1 sh tools/jetta_live/check_surface23.sh`. A primeira execução exercita o estacionamento. A segunda compara duas janelas de 500 mensagens. Em ambas, o início automático pertence ao sistema temporário de teste do QEMU. O leitor não envia comandos ao veículo.

**Limite da integração física.** O lançador é parte da biblioteca ARM. O programa que a carrega automaticamente no ensaio é exclusivo do QEMU. Ainda falta vincular a partida física e o controle de tela da aplicação VW às funções de apresentação, toque e liberação da UI23. O botão do ParkPilot foi exercitado apenas como mensagem sintética. O observador passivo mantém a autorização desativada durante toda a execução. Ainda não há atualização para instalar.

### Inicialização da aplicação VW e prioridade dos oito sensores

Na cópia LS conferida, `opt/launch.sh` executa `pwr_agent`. A linha que iniciaria diretamente `hmi` com `-qws` está comentada. O programa `pwr_agent` contém duas formas de iniciar a aplicação `hmi`. O próprio executável da interface contém referências às funções de janela, apresentação EGL e leitura de toque com tslib. O verificador `python3 -B tools/verify_jetta_5532.py --ui23` mostra essas referências. Elas não identificam uma função para abrir uma página de terceiros. A [página nativa do Redux](https://github.com/DinTonic/rcd330-noname-redux/blob/main/README.md#L101-L110) tem como alvo a 187B 5614. A análise de compatibilidade com a 187C está em [REDUX-187C.md](REDUX-187C.md).

A UI23 descarta um toque iniciado antes do primeiro quadro visível de uma página, inclusive na volta do ParkPilot. A renovação de um quadro da mesma página preserva o gesto válido. A indicação de estacionamento do programa de bancada mantém a prioridade da VW em caso de falha dos sensores, mesmo sem distância ou janela ativa.

Com `VST_UI23_LAB` definido, `VST_TEST_OPS23=1 sh tools/jetta_live/check_surface23.sh` compara a imagem do processador de rede e 16 arquivos da bancada com o pacote original. Em seguida, reproduz nos dois processadores virtuais apenas as respostas do módulo, preservando os intervalos dos [registros do Passat B7](https://github.com/MIGINC/BAP_RE/blob/f18e1adb17d6d939eab2033b751607a15ea7a9dc/Traces/PQ/README.md). O comando de teste que espelha quatro distâncias nos dois eixos serve de controle positivo separado.

A declaração da quantidade de sensores chega do processador de rede com 14 bytes, completada com zeros. Até o pacote 5547, a UI23 exigia cinco bytes, recusava a declaração e ignorava as distâncias. O Passat declara 4+4+4+4 sensores, arranjo que a UI23 deixa para a tela original; o ensaio envia a declaração 4+4 do Jetta. No registro de partida, as 45 respostas não incluíram grupos ocupados. No segundo, com 311 respostas, o leitor e a aplicação VW reconheceram os 16 conjuntos distintos de quatro distâncias dianteiras e os 22 traseiros com algum obstáculo. A UI23 manteve a indicação de janela ativa entre o pedido de fechamento e a confirmação. Essa indicação é independente das distâncias, da marcha e da autorização para desenhar.

Em uma repetição, o leitor registrou o segundo pedido de retomada mas a aplicação VW só confirmou o primeiro estado de energia dentro dos 120 segundos. O teste parou antes de reproduzir os registros. Esse caso reforça que receber um pedido de retomada não garante que a aplicação tenha concluído a partida. O observador permanece em modo de leitura. Os registros do Passat não identificam o acionamento físico pelo botão do Jetta nem comprovam a transferência de tela e toque após o antifurto.

### Página ARM, textura e foco conjunto na 5532 LS

O novo adaptador em `tools/jetta_live/native23.c` usa a página da aplicação que controla o visor. Quando a fila VMF termina e a prioridade do veículo está livre, ele consulta o foco da página. Uma sessão válida exige a confirmação do desbloqueio, da página em primeiro plano e da entrega do toque à mesma página. O adaptador só aceita uma nova sessão depois de uma interrupção. Não deduz o desbloqueio pelo tempo, pelo número da página ou pela presença de dados da rede.

A aplicação hospedeira deve chamar `ui23_native_start` uma vez e `ui23_native_tick` também em segundo plano. A função `foreground` do contrato local `ui23_page_port` representa a decisão da aplicação. O identificador deve mudar a cada retorno. A publicação exige uma textura RGB privada de 800 × 480. O adaptador carrega os pixels por OpenGL ES 2, restaura o estado do contexto e confere o foco de novo. O dono do visor precisa efetivar a mudança de imagem e de toque na mesma operação e recolher ambos ao expirar o prazo, mesmo se o desenho parar. O adaptador não abre outra janela nem acessa o dispositivo de toque. A aplicação deve chamar `ui23_native_pause` quando perde o primeiro plano. Uma escolha de função original encerra a sessão antes de comunicar o destino à VW.

O toque recebe o identificador de `ui23_native_target` na origem. Esse identificador muda entre páginas, inclusive com duas trocas no mesmo milissegundo. Os eventos iniciados no ParkPilot não passam à página que reaparecer. Enquanto o dedo continuar apoiado, a próxima ação exige soltá-lo e tocar novamente.

**Ensaios separados** com `VST_UI23_LAB` definido na raiz do projeto

```sh
VST_TEST_NATIVE23=1 sh tools/jetta_live/check_surface23.sh
```

1. No ensaio isolado, a aplicação de teste simula foco, eventos de veículo e chamadas gráficas. Foram exercitados início bloqueado, liberação do vídeo sem toque e vice-versa, troca entre páginas, perda de foco durante o envio da textura, recusa de publicação, ré, proximidade, pedido de abertura do estacionamento e retorno à aplicação original.
2. Em seguida, o QEMU carrega `libui23.so` e `libui23page.so` em um processo de teste separado da aplicação VW. Esse processo usa o serviço VMF e as bibliotecas gráficas do pacote LS, inclusive `libGLESv2-fb.so.2.0.0`. A aplicação VW mantém seu próprio ambiente gráfico de emulação. O teste usa `unavailable` para representar a ausência de dono da página nesse processo. As quatro mudanças simuladas de aproximação, afastamento, engate e saída da ré produziram os estados esperados. A comparação das capturas com o quadro inicial não encontrou mudanças fora do cursor.

**Limite** — no segundo ensaio a janela VW continuou na tela de código. O teste comprova que os módulos carregam juntos e acompanham os eventos sem obter foco. Não testa a renderização pela GPU física, o botão físico ou o desbloqueio. A 5532 instalada não incorpora o adaptador. Ainda falta o vínculo com o ciclo de vida e a publicação de uma página na aplicação original. Os objetos compilados não são uma atualização para pendrive.

### Eventos de toque do visor IGDT na 5532 LS

O `opt/hmi` conferido no arquivo LS tem SHA-256 `44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2`. O [projeto público](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/cfw-rootfs.md) identifica esse mesmo executável como referência do [código C++ reconstruído](https://github.com/dmaniaa/rcd330-fw/tree/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi). A correspondência vale apenas para o aplicativo. A reconstrução é parcial e os pacotes completos não são intercambiáveis com base nesse dado.

O adaptador em `igdt23.h` e `igdt23.c` separa o recebimento de eventos do desenho. A aplicação precisa fornecer a identificação do nó atribuído à página, o alvo publicado pelo renderizador e o instante original da amostra. A identificação do alvo deve acompanhar a amostra desde a captura. A [estrutura pública](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/igdt/igdt_touch.h) contém somente coordenadas e ação. O adaptador não tenta descobrir a sessão por esses três campos.

- Na tarefa do visor, `ui23_igdt_route` recebe apenas eventos já distribuídos pelo teste de posição. A fila aceita um produtor e até 60 eventos. A perda de uma amostra invalida a sessão no próximo ciclo de desenho.
- Na tarefa gráfica, `ui23_igdt_pump` substitui a chamada direta de `ui23_native_tick`. Se a leitura do veículo ainda tiver mensagens pendentes, o evento aguarda com o horário e o alvo originais. Ao perder foco, a aplicação deve retirar a tela e o toque imediatamente, mesmo que o desenho pare.
- O gesto cancelado pela troca de página ou pela saída da área não produz clique ao soltar. Um evento de soltura confirmado pelo proprietário durante a retomada pode limpar a espera por um dedo apoiado, sem transmitir coordenadas da página anterior.

Para testar a distribuição de toques com o código de referência, defina `VST_IGDT_SRC` apontando para `src/hmi` daquela revisão ao executar o comando da seção anterior. O teste compila o arquivo público `igdt_touch.cpp` em C++98, percorre a fila em C com nós de ensaio e verifica os contatos recebidos pela tarefa gráfica. O teste ARM usa foco e chamadas de vídeo simulados. O teste com os serviços LS mantém a interface VW em primeiro plano.

`verify_native23.py` verifica os dois sentidos da ligação. A página usa o driver gráfico da 5532. O executável original não tem dependência direta de `libui23page.so` nem importa as funções da página. Não foi identificado um mecanismo de registro para a aplicação original iniciar a página e conceder foco após o desbloqueio. O teste de compatibilidade com a estrutura pública não demonstra essa concessão.

Na primeira execução com a fila atualizada, a aplicação emulada informou `wakeState=1` e não confirmou `wakeState=2` em 120 segundos. Na repetição com `ui23_igdt_pump` também no leitor sem foco, a confirmação chegou. O perfil de oito sensores sem câmera alternou entre estacionamento ativo e inativo com a aproximação e o afastamento simulados e, depois, com a entrada e saída da ré. A tela original permaneceu no antifurto. Esse ensaio não demonstrou o acionamento pelo botão físico nem a retomada após desbloqueio.

### Prioridade da janela durante o carregamento dos módulos

`verify_native23.py` confere o SHA-256 do executável e a [tabela de telas IGDT](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/tools/gen_igdt_tables.py) do próprio pacote. A [página Veículo](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/page/car/vcar_entry_main.h) está na camada 0 e o [ParkPilot](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/page/car/vcar_ops.h) na 25. A inspeção dos 60 caminhos de toque de Veículo encontrou 28 destinos distintos. O [grupo de 800 × 480](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/page/car/vcar_entry_main.cpp#L156) não é um desses destinos. Portanto, usar a posição desse grupo para desenhar não atribui a ele a tela sensível ao toque.

A ligação em código-fonte `ui23_igdt_bind` recebe da aplicação uma página explicitamente designada, a tabela de telas e o objeto de execução do visor. A aplicação deve conservar esse objeto até `ui23_native_stop`, sincronizar o acesso à pilha e avisar a perda de foco mesmo quando não há desenho. O adaptador ARM confere a pilha ao aceitar uma autorização, publicar a textura e encaminhar um contato. Uma janela acima da página ou a substituição da página base invalida a sessão. O fechamento do ParkPilot, por si só, não inicia a interface. Testes adicionais cobrem a abertura por cima do primeiro quadro durante uma fila de 32 mensagens e o cancelamento de um gesto ao perder foco. A soltura sinalizada como cancelada limpa a espera pelo fim do contato sem repassar a posição. Nos testes de camada, a aplicação de ensaio fornece a autorização. A partir desta revisão, o teste C++98 também compila o [gerenciador de camadas de referência](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/igdt/igdt_runtime.cpp).

As bibliotecas de imagem e de compressão da 5532 fornecem a mesma função `uncompress`. Em processo ARM isolado com a glibc 2.13, os dois módulos carregaram juntos e descomprimiram os recursos nas duas ordens de carregamento, com libz 1.2.5 e 1.2.7. A bancada usa um Qt substituto. O pacote LS não inclui o Qt do sistema de base. O executável da VW não foi alterado e ainda não chama a ligação de página.

### Integração em código-fonte e ensaio ARM da página Veículo

O diretório `tools/jetta_live/igdt_source` contém a integração para a [reconstrução pública de opt/hmi](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/README.md). O preparador verifica os arquivos que vai alterar e trabalha em uma cópia nova do código C++ da revisão `b9f86a66`. O executável da 5532 LS conferido tem o mesmo SHA-256 de referência do componente original usado nessa reconstrução. Esse resultado vale apenas para aquele executável.

Os [catálogos técnicos](https://github.com/dmaniaa/rcd330-fw/tree/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/docs/r340-analysis/catalogs) descrevem uma revisão anterior. `catalog_status.py` comparou 10.760 nomes de funções e identificou 378 dos 959 caminhos de arquivos da 5515 na árvore pública. Há funções reunidas em um único método e arquivos novos. A contagem de caminhos não mede a porcentagem de funcionalidade recuperada. A assinatura de `RegisterPage` não especifica como a aplicação original deve carregar uma página externa.

Na reconstrução, a tarefa do visor pode solicitar a página Veículo uma vez por processo a partir da tela principal de rádio ou mídia. O pedido passa pelo gerenciador normal de páginas. O estado do antifurto deve estar explicitamente desbloqueado e os dados do veículo devem estar recentes. A abertura exige que a instância ativa de Veículo tenha assumido a página em `Start` ou `Resume`. A tarefa revalida o foco, a alimentação, os avisos, o toque e a prioridade de estacionamento antes da navegação. A pausa e o encerramento retiram a atribuição. O número de sessão é local e descarta gestos antigos.

A textura privada de 800 × 480 é desenhada na camada de Veículo antes da troca de quadros. Se uma janela cobrir a página, o desenho normal volta a ser usado. O gerenciador pode receber pedidos de rádio, mídia, telefone, som e sistema. Abrir uma página não seleciona uma fonte de áudio. A reconstrução ainda carece da tela conectada do App-Connect e de partes do gerenciamento de avisos, entre outras funções. O [método de verificação da pilha de avisos](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/display/vdisplayproxy.cpp#L645-L651) devolve sempre verdadeiro nessa revisão. A integração usa também os avisos publicados, as camadas do visor, o estado do ParkPilot e os dados recebidos pelo leitor.

Para reproduzir os ensaios, defina `VST_IGDT_SRC` com o caminho de `src/hmi` da revisão pública, `VST_UI23_LAB` com a pasta de recursos da UI23.1 e `VST_IGDT_ARM_LIBS` com o diretório das bibliotecas ARM de bancada `libui23.so` e `libui23page.so`. A última variável habilita a execução da cena no QEMU. O script usa uma pasta temporária e descarta o sistema de arquivos de teste ao terminar.

```sh
sh tools/jetta_live/igdt_source/check_scene.sh
```

O teste integrado executa a lógica de abertura, o gerenciador local da sessão, a fila de toque e o renderizador IGDT em ARM. Usa páginas sintéticas, eventos de teste, chamadas manuais no lugar dos temporizadores Qt e desenho em memória. O ensaio separado de 274 quadros usa autorizações simuladas. Nenhum dos dois demonstra inicialização na central física, garantia de retirada da imagem se o processo travar, passagem pelo antifurto real ou os três acionamentos físicos do ParkPilot. A aplicação original da 5532 LS segue sem importar os módulos. Os programas de teste não são atualizações USB.

### Partida comparada no QEMU da 5532 LS

**Resultado de bancada — reprovado para instalação.** O executável experimental não reproduz a tela inicial de antifurto da unidade. O teste não envia PIN, autorização, toque, marcha à ré ou leituras de distância. A comparação de imagens ocorre depois que os dois processos do QEMU terminam e não autoriza o uso do visor.

`prepare_scene.py --objects-only` permitiu compilar 382 unidades C++ da revisão pública b9f86a66 com a extensão, sem enviar o firmware nem os recursos do carro ao Colab. A ligação local com `link_bench.py` reuniu essas unidades, duas tabelas da 5532 LS e seis módulos C da UI23. O executável de bancada não exige bibliotecas UI23 externas. Passou nas oito verificações públicas de compatibilidade do binário. O Qt disponível no emulador é um substituto 4.8.2.

A primeira conferência das importações indicou que faltava `glIsTexture` na implementação gráfica do emulador. `build_gl_guest.sh` cria uma cópia separada para o QEMU e testa a criação, o uso e o descarte de texturas. Nessa cópia, as 308 importações obrigatórias foram resolvidas. A 5532 original mostrou o mesmo teclado com as duas versões da biblioteca gráfica.

`verify_boot.py` executa a referência por padrão. O ensaio usou o perfil PQ LS, quatro sensores por eixo e câmera desabilitada. Com a mesma biblioteca gráfica de bancada, ambas as aplicações registraram bloqueio e chegada ao estado de alimentação 2. O teste comparou as capturas com o quadro de referência após 4 e 16 segundos.

| Aplicação | 4 s | 16 s | Resultado visual |
| --- | --- | --- | --- |
| 5532 LS original | Teclado antifurto | Teclado antifurto | Coincide com a referência |
| Reconstrução com a UI23 | Rádio FM | Rádio FM | Divergente |

As duas execuções longas também registraram uma falha de asserção do GStreamer no processo de mídia. O verificador mantém essa falha no relatório mesmo quando a comparação visual passa. Não há evidência de desbloqueio, áudio funcional ou operação da nova página no carro. A tela de rádio pertence à reconstrução pública. A geração de uma sessão da UI23 continua condicionada à autorização original.

O ensaio isolado da página e os 274 quadros usam eventos sintéticos. A entrada tardia do leitor de climatização foi verificada com 90 mensagens do Passat B7. Permanecem sem confirmação o recebimento dos sinais do Jetta, a apresentação e o toque depois da autorização legítima e a prioridade do ParkPilot nos acionamentos por ré, botão e proximidade. Nenhuma imagem USB foi gerada.

### Carregamento dos módulos com a aplicação original da 5532 LS

A UI23 agora pode iniciar a leitura passiva do VMF com `ui23_native_prepare` antes de receber uma página. Nessa etapa não há callbacks de apresentação ou toque. A ligação posterior por `ui23_native_start` exige o mesmo contexto e o mesmo relógio. A permissão para desenhar e receber gestos ainda depende do responsável pelo visor. A leitura de distâncias, o tempo de partida e os pixels da tela não concedem essa permissão.

Na integração em código-fonte, o gerenciador verifica novamente a identidade da página, os avisos e o estado dos oito sensores após a consulta de foco. Uma aproximação durante o pedido de abertura adia a tentativa sem consumir o único pedido automático. Os seletores de aviso `0x4b` e `0x59` mantêm estados independentes. Um fechamento em um deles não encerra o outro. A origem física desses avisos no Jetta continua sem confirmação.

As sete unidades C++ afetadas compilaram para ARM com os cabeçalhos Qt 4.7.4. O ensaio da cena com serviços de teste verificou a perda de foco na troca de instância de uma página, a retomada sem reaproveitar o gesto anterior e o retorno à tela original ao perder a autorização. O teste separado da biblioteca ARM apresentou 278 quadros sob permissões simuladas.

No ensaio completo, o observador de bancada roda em outro processo dentro do sistema de arquivos temporário do QEMU. O arquivo de referência manteve o SHA-256 original e 16 componentes da bancada, incluindo `opt/hmi`, conferem byte a byte. O aplicativo VW não importa os módulos da UI23. A comparação de quadros só mede a preservação da tela original, descontando o cursor piscante. Ela não demonstra que a aplicação passará o visor e o toque à nova interface.

Em uma partida a tela coincidiu com a referência aos 4 e 16 segundos. A aplicação VW registrou os oito sensores livres, mas o observador voltou ao estado de espera e a aproximação não produziu a confirmação das distâncias esperadas. Outras partidas pararam no primeiro estado de energia ou geraram um quadro preto. Em uma execução a aplicação esgotou 15 tentativas de abrir o toque. O ensaio ampliado de dez transições de ré e proximidade não passou. Não houve teste físico do botão dos sensores.

O verificador exige a confirmação de ambas as fileiras da HMI e do estado atual do leitor. Uma resposta do emulador ou uma leitura anterior de via livre não basta. `test_vmf23_guest.py` cobre tela preta, falha definitiva do toque, expiração, perda da conexão e as duas fileiras. O teste com os registros da bancada reproduziu a rejeição das falhas de conexão e toque. O carregamento interno pelo aplicativo VW original, o uso da página com o antifurto legitimamente liberado, o som e os três acionamentos do ParkPilot continuam sem validação conjunta. Nenhum pacote de instalação foi produzido.

### Retomada da UI23 e prioridade do ParkPilot 4+4

Na reconstrução, a solicitação de abertura aguarda simultaneamente a liberação do antifurto, a tela ativa, o modo de funcionamento indicado pelo serviço de alimentação e os dados recentes do veículo. O sinal de execução da HMI pode permanecer ativo durante o repouso. A troca para repouso antes da confirmação da abertura deixa o pedido pendente. Ao voltar do estacionamento, o sistema descarta o gesto da sessão anterior e reconhece a soltura já registrada durante a suspensão do toque.

O teste `igdt_source/test_park_touch.cpp` usa as tabelas que o gerador da revisão `b9f86a66` lê de `opt/hmi` da 5532 LS. Compara a camada do ParkPilot isolada com a mesma camada sobre Veículo em todos os pontos de 800 × 480. Os quatro caminhos de toque cobriram 13.693 posições. As outras 370.307 posições tinham destino em Veículo quando o ParkPilot estava ausente. A correção evita que essas posições atinjam a tela coberta e separa os contatos em andamento de uma segunda sequência pendente ao mudar de camada.

A variante local `test_ls_scene.inc` carrega `gresfiles` da 5532 LS no renderizador em memória. A referência vem da camada estática de estacionamento na reconstrução sem atribuição à UI23. A comparação exige que o quadro completo seja idêntico quando a UI23 cede a tela, verifica um toque fora dos comandos e um toque no destino de fechamento. A atribuição de página, os serviços e os eventos de toque são de teste. O ensaio não executa a aplicação VW nem verifica as faixas dinâmicas dos sensores no carro.

Para repetir as verificações, executar `igdt_source/check_scene.sh` com `VST_IGDT_SRC` apontando para a fonte pública, `VST_UI23_LAB` para os recursos da interface, `VST_5532_STAGE` para a extração LS e `VST_IGDT_ARM_LIBS` para o diretório das duas bibliotecas ARM de laboratório. Em `test_parkpilot.py`, a variável opcional `PARKPILOT_LOG` identifica o registro de leituras pareadas. No trecho de bancada com dados de Passat B7, as leituras de 16 amostras dianteiras e 15 traseiras distintas coincidiram. A ré foi simulada e o registro não identifica o botão físico do Jetta.

As nove unidades C++ afetadas compilaram para ARM. O teste isolado da biblioteca apresentou 278 quadros com autorizações de teste. No QEMU completo, os perfis de partida com e sem ignição virtual antecipada não chegaram a `wakeState=2`. O RH850 registrou descartes de mensagens. A variante `verify_vmf23_guest.py --native --sync-vip` inicia o RH850 depois do sinal do console do kernel ARM e configura só a geometria 4+4. Nessa execução não houve descarte registrado, mas o observador perdeu a conexão VMF antes do primeiro quadro da aplicação. O verificador rejeita tanto os descartes quanto a desconexão, mesmo com uma leitura anterior de via livre.

O observador roda em processo separado. O aplicativo original da 5532 LS verificado não importa a página da UI23. A abertura após a liberação do antifurto e a cessão conjunta do visor e do toque ao ParkPilot original permanecem sem comprovação. O arquivo original permaneceu intacto. Nenhum pacote USB foi gerado.

### Passagem do visor e do toque após liberação no ensaio isolado

Na integração da UI23 com a reconstrução, a troca de página aguarda o fim do gesto em andamento e o processamento da soltura pela página anterior. A atribuição só é confirmada quando a instância correta de Veículo aparece ativa. Se o gerenciador descartar o pedido, a interface admite mais uma tentativa enquanto as permissões continuarem válidas. A suspensão do toque ou da tela cancela a sessão. A saída manual preserva a página escolhida pelo usuário.

O teste `igdt_source/test_page_stack.inc` usa 29 métodos de tratamento do temporizador, de páginas, de toques e do aviso de estacionamento da cópia preparada da revisão pública. O script `check_scene.sh` verifica Rádio, Mídia e Veículo em processos separados, localmente e no QEMU ARM. Os três cenários passaram nos dois ambientes. A execução ARM usou 163 recursos gráficos da 5532 LS. Com a tela de estacionamento ativa, só ela recebeu o novo gesto. O primeiro toque após o retorno abriu o Rádio. O teste local de fechamento do aviso na mesma sequência de mensagens VMF e em sequências separadas também passou.

A sinalização de bloqueio, os serviços do veículo e a fábrica de páginas são simulados. O desenho usa memória, sem visor físico. O teste não reproduz o caso em que o aviso de estacionamento chega antes da primeira página principal. A reconstrução registra esse aviso em `m_pending_popup`, sem reenvio confirmado nessa revisão. A UI23 suspende o pedido enquanto o serviço de estacionamento informa o aviso ou uma distância ativa. A apresentação do aviso continua a cargo da central.

Passaram também as 29 verificações em Python e o teste separado de 278 quadros com permissões simuladas. O arquivo original da 5532 LS manteve seu SHA-256 e os 16 componentes conferidos na bancada correspondem ao arquivo original. Nenhum dos ensaios demonstrou o carregamento da UI23 por `opt/hmi` da VW. Permanece a divergência anterior entre o teclado antifurto original e o rádio FM na partida da reconstrução. Não foi produzido firmware para instalação.

### Partida com a aplicação VW preservada e estado inicial já liberado

Na bancada com o aplicativo VW, `verify_vmf23_guest.py --native --observe-at power` inicia o leitor em outro processo quando aparece o serviço de alimentação. A opção `--observe-at hmi` aguarda o processo do visor. O leitor carrega os dois módulos ARM com bibliotecas locais, sem iniciar outra janela. O teste não envia PIN, não registra tentativas de senha e não concede controle com base em imagens ou em mensagens dos sensores. As verificações de início usam o perfil PQ LS, oito sensores, câmera ausente e configuração apenas da geometria antes do primeiro quadro. O ensaio anterior com ignição virtual continua disponível com `--native` sem essas opções.

O primeiro teste com o RH850 sincronizado ao console e o leitor aguardando a aplicação produziu tela preta. Na partida com a sequência de referência, o leitor iniciado junto à aplicação recebeu a conexão depois dos avisos iniciais dos sensores. O teclado coincidiu aos 4 e 16 segundos, mas o leitor permaneceu aguardando. Iniciar a leitura junto ao serviço de alimentação permitiu registrar as duas fileiras. Nessa execução o teclado original permaneceu idêntico nas duas capturas e as dez transições virtuais de ré e proximidade passaram, inclusive a retirada dos sinais em ordens diferentes. As capturas durante essas transições só variaram na área do cursor. O registro de mídia contém uma falha do GStreamer também vista na bancada de referência. O teste não certifica áudio, o acionamento físico pelo botão, o desenho das faixas do ParkPilot após o desbloqueio ou a transferência do visor.

Para repetir a partir dos módulos recompilados, usar `VST_TEST_NATIVE23=1 VST_UI23_OBSERVE_AT=power sh tools/jetta_live/check_surface23.sh` com as variáveis da bancada LS definidas e `VST_UI23_COMPONENT` desativada.

Na reconstrução pública, a [lista de telas implementadas](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/proxy_decoders.cpp#L364-L376) omite as quatro páginas de antifurto do catálogo. O [gerenciador de páginas](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/display/page/base/pagemanager.cpp#L392-L405) ignora pedidos de telas sem implementação. A cópia pública continua inadequada como substituta da aplicação VW.

O código da UI23 na reconstrução agora aguarda o fim da partida e a retirada das janelas protegidas, mesmo quando a leitura inicial indica liberação. Um novo bloqueio confirmado encerra o ciclo anterior. A perda temporária de sinal ou a abertura do ParkPilot não provocam outra solicitação de partida. Os testes isolados em ARM passaram para Rádio já liberado sem teclado, Mídia com estacionamento ativo antes da primeira página e transições simuladas de bloqueio e liberação com Rádio e Veículo. O serviço usado nesses testes é simulado. O aplicativo VW do ensaio completo ainda não registrou a página da UI23 nem cedeu o visor e o toque. Nenhuma imagem de atualização foi criada.

Repeti o ensaio com `VST_UI23_OBSERVE_AT=power` após recompilar os dois módulos. Na segunda execução o registro da VW passou pelas páginas 232, 249 e 232. Os quadros aos 4 e 16 segundos voltaram a coincidir com a referência, e as dez transições passaram novamente sem concessão de toque ou de apresentação à UI23. Houve outra asserção de mídia. O início da leitura no serviço de alimentação resolveu a perda dos primeiros dados nessas duas partidas. O código de instalação e a aplicação original da 5532 não foram modificados.

### Partida, retomada e entrega do primeiro toque na 187C

O leitor VMF e o controle de tela passaram a usar a mesma lista de modos ativos do [serviço de alimentação reconstruído](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/power/vpowerproxy.cpp#L44-L78). O evento 12/1 informa o modo no primeiro byte. A leitura de IGN_ON (12) preserva a confirmação de fechamento do ParkPilot. O estado de alimentação sozinho não autoriza exibir a UI23.

Com a janela dos sensores acima de Rádio, Mídia ou Veículo, a página de fundo não recebe o toque bruto nem a ação do componente gráfico. Se o ParkPilot abrir e fechar entre dois desenhos, a oferta anterior à manobra perde a validade. Uma soltura que já estava na fila só encerra a captura interrompida. A sessão seguinte precisa de outro toque. Um bloqueio confirmado durante o redesenho, mesmo entre dois ciclos do temporizador, permite outra partida depois da liberação. Um estado desconhecido não reinicia a interface.

Na reprodução ARM, o primeiro redesenho nativo após selecionar Rádio durou 197 ms em uma das execuções. A verificação anterior expirou aos 100 ms e o pedido se perdeu. Agora há uma única oportunidade adicional para processar as leituras na mesma página. A navegação exige uma confirmação recente, sem contato em curso, e é descartada após 500 ms ou se houver interrupção. O limite de 100 ms para usar uma leitura permanece.

O teste de cena carrega os dois módulos ARM compartilhados, verifica as funções importadas nos dois executáveis de teste e usa o renderizador em memória somente no sistema de arquivos temporário do QEMU. Os quatro cenários usam serviços de teste e recursos gráficos LS. O teste com a aplicação original continua separado. O processo de observação não possui janela nem recebe eventos de toque.

Na execução final de `check_scene.sh`, os dois executáveis importaram as rotinas de apresentação e toque das bibliotecas ARM. Passaram os casos de partida por Rádio, Mídia e Veículo, incluindo liberação inicial, estacionamento antes da primeira página, desbloqueio posterior e novo bloqueio. As 384.000 posições de tela deram os mesmos destinos com o ParkPilot isolado ou sobre Veículo. Em Mídia, o teste adicional de manter o dedo na tela durante a troca falhou antes da correção e passou ao abrir e ao fechar a janela. O ensaio independente de 278 quadros passou com autorizações simuladas. O verificador de bancada aguarda até 80 segundos pelo resultado do emulador, sem mudar os prazos internos da aplicação.

### Controle com o aplicativo VW após as alterações

A rodada com o aplicativo VW e os dois módulos em processo separado não passou. O observador não tem meio de pedir controle ao `opt/hmi`. O executável original do pacote continua sem dependência direta de `libui23page.so` e sem importações de suas funções. A [reconstrução pública](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/README.md) é um programa de teste alternativo.

Com um núcleo ARM e início junto ao serviço de alimentação, houve perda de mensagens na fila CAN virtual do RH850, inclusive na repetição isolada e no início sincronizado com o console. Com a ignição virtual ligada na partida, o observador perdeu a conexão VMF. Com `--native --smp 2 --observe-at power`, o estado de alimentação chegou a 2 e o log registrou `ReleaseAppVideo` duas vezes. Os 384.000 pixels estavam pretos tanto aos 4 quanto aos 16 segundos. Houve erros de fila e do GStreamer. O observador permaneceu aguardando a página. Nenhuma dessas execuções comprova a transferência após desbloqueio ou a operação do ParkPilot na central física. O diagnóstico vale para o emulador. Não houve gravação no veículo nem geração de arquivo USB.

### Iluminação do visor e ordem de partida na bancada 5532 LS

Na bancada QEMU, a indicação de tela apagada veio do próprio aplicativo. O método `VPowerProxy::onSendDisplayOnToVIP` publicou 5 para apagar a iluminação e 4 para acendê-la. A chegada de `wakeState=2` e de `ReleaseAppVideo` também ocorre com o visor apagado ou com o teclado do antifurto na tela. Esses eventos não autorizam a UI23 a exibir conteúdo nem a receber toques.

O ensaio `verify_vmf23_guest.py --native --spi-start --buffered --pace-arm --observe-at preload --panel-power` usa somente o QEMU. Na abertura do SPI virtual do ARM, o teste inicia o RH850. O controle das filas toma como referência o [init do emulador](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/tools/arm_init/init.c#L594-L600). As alterações nas filas ficam no Linux temporário do ensaio. O observador pode descompactar os recursos gráficos antes de assinar as mensagens do VMF. A assinatura aguarda o serviço de alimentação. O teste falha se detectar perdas no CAN virtual, falha de envio pelo VMF, saturação da fila de recepção do IPCL ou perda da assinatura.

O botão POWER virtual só é usado com `--panel-power`, diante de indicação explícita de iluminação desligada. O ensaio não digita códigos nem concede acesso. Em três partidas com o botão, o quadro aos 4 s já tinha conteúdo, mas diferia da referência. Aos 16 s, os pixels do teclado original coincidiram, exceto pela região reservada ao cursor. Em uma das repetições o observador não confirmou a situação dos sensores, mesmo com os dois grupos presentes no registro do aplicativo.

Ao aguardar as primeiras distâncias dos dois grupos antes de acionar POWER, o teste atingiu o limite de 30 segundos sem receber a primeira leitura dianteira. A versão atual espera a conclusão da partida indicada por `wakeState=2` para consultar a iluminação e simular o botão, sem condicionar o botão a um evento dos sensores. Os prazos de 4 e 16 segundos contam desde a indicação de partida e incluem a duração do toque. A comparação aos 4 segundos continua obrigatória. Se falhar mas a referência for confirmada aos 16 segundos, o ensaio pode obter diagnósticos de estacionamento e ainda assim termina com erro. O observador exige dados próprios pelo VMF.

Os 37 testes locais passaram. No ensaio ARM isolado, a UI23 apresentou 278 quadros com permissões simuladas. O teste incluiu navegação por toque, interrupções e devolução da tela. A conferência do arquivo LS e dos 16 componentes originais passou. Na inspeção do executável `opt/hmi`, não há dependência direta de `libui23page.so` nem importações das suas funções. No ensaio com o software original, quem carrega a biblioteca é o observador separado.

#### Resultado com POWER após a partida

O quadro de 800 × 480 aos 4 s estava preto. Aos 16 s, a comparação com o teclado do antifurto passou. O aplicativo da VW informou as quatro posições dianteiras e as quatro traseiras. O observador permaneceu em `vehicle=waiting` durante a espera de 30 s, sem confirmar todos os dados necessários para passar a `vehicle=clear`. A sequência de manobras não começou. O registro também contém uma falha crítica do GStreamer no serviço de mídia. A verificação agora rejeita esse erro, mesmo se a imagem estiver correta. Os 38 testes locais passaram após incluir essa verificação.

Não houve transferência do visor ou do toque para a UI23 pelo aplicativo VW. O ensaio não comprovou a inicialização automática da UI23 nem a devolução do controle ao ParkPilot na central. O arquivo original permanece intacto e os discos de memória temporários foram removidos. Não foi gerado pacote de instalação.

### 187C LS — recepção de eventos e entrega do toque na reconstrução

O SHA-256 do arquivo `opt/hmi` da 5532 LS é o mesmo da referência binária 5624 usada na reconstrução pública b9f86a66. Isso identifica apenas o executável de referência. A reconstrução continua sem as quatro páginas de antifurto, e o executável original conferido não importa a UI23.

Em uma cópia dos fontes públicos, `prepare_scene.py` registra o ouvinte no cliente VMF existente após a inicialização dos serviços, antes do início das tarefas de exibição e recepção. A fila de leitura guarda o instante de chegada. O desenho e o toque ficam suspensos enquanto há um evento prioritário pendente. Erros de recepção, fila cheia e amostras vencidas interrompem a sessão. O link da bancada verifica as referências no programa principal, no receptor VMF e no controlador de tela para rejeitar objetos antigos.

Na rodada com o aplicativo original, a medição passou a discriminar alimentação, repouso, dois grupos de sensores e duas indicações de ré. O observador pôde confirmar as leituras necessárias e acompanhar dez transições de ré e aproximação. A imagem estava preta aos 4 s e coincidiu com a referência do antifurto aos 16 s. A maior mudança durante as transições foi de 78 pixels. O aplicativo manteve o teclado visível. Não houve concessão de toque, exibição da UI23 nem demonstração da janela de estacionamento desbloqueada. Houve uma falha crítica do GStreamer no serviço de mídia, e a execução completa foi reprovada.

A bancada da reconstrução usa o roteador VMF dos fontes públicos e serviços simulados. Um primeiro desenho de 120 ms excedeu os 100 ms de validade da consulta de foco e foi descartado. O teste exige uma nova consulta antes do toque e mantém o envio periódico das duas indicações de marcha. A simulação com relógio por contagem de instruções passou nos quatro cenários. Esse ensaio verifica a lógica, sem medir desempenho no aparelho. O limite externo de espera pelo processo QEMU passou de 80 para 180 s após um ensaio incompleto. Os prazos da aplicação permanecem iguais.

#### Verificação do menu e do primeiro toque

A UI23 prepara os blocos fixos do menu no próprio buffer de imagem e redesenha a faixa de 42 pixels com os dados atuais. A troca de página, a climatização e a cor de destaque invalidam os blocos. A apresentação continua sujeita à confirmação do controlador da tela. Os 382 objetos da reconstrução foram vinculados com os componentes ARM da UI23 para a bancada.

Passaram os 38 testes em Python, o teste do receptor e os 278 quadros com autorização simulada. No QEMU com o relógio normal, uma execução falhou ao voltar para Rádio na partida já liberada. Houve também uma falha de retomada no teste local executado em paralelo com o QEMU. Na repetição em série, o teste local e o QEMU passaram nos quatro cenários. A execução ARM descartou o quadro inicial vencido, recebeu o primeiro toque após nova consulta, bloqueou o toque ao chegar uma indicação traseira antes da janela e verificou as 384.000 posições na camada dos sensores. A execução separada com `VST_UI23_SCENE_ICOUNT=1` também passou. A variação de temporização continua sem validação física.

O ensaio de cena usa dois executáveis de teste, serviços simulados e 163 recursos gráficos LS. Ele não executa o programa completo vinculado nem comprova que o aplicativo VW carrega a UI23. O SHA-256 do pacote original e os 16 componentes conferidos permaneceram inalterados. Os discos temporários de teste foram removidos. Nenhum pacote USB foi gerado.

### 187C 5532 LS — prioridade do antifurto e troca de janela do ParkPilot

Na cópia de trabalho da [reconstrução pública](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/proxy_decoders.cpp#L364-L376), o gerenciador suspende a UI23 ao receber um pedido de janela protegida, antes de consultar o catálogo de páginas. As quatro páginas estão ausentes nesse catálogo. Se nenhuma instância for criada, o veto permanece. Fechar uma instância antiga ou outra janela não libera a página pendente. A remoção da instância correspondente exige nova consulta de foco, estado original e dados do veículo. O código da UI23 não recebe PIN nem altera a autorização. Isso não implementa o teclado ou a validação original.

O teste local reproduziu 12 falhas ao abrir e fechar a janela dos sensores entre amostras de toque em Rádio, Mídia e Veículo. O gerenciador agora cancela o gesto anterior em cada transição, tanto para as coordenadas quanto para os eventos dos botões. Os 12 casos passaram. O QEMU ARM verificou a interrupção dos dois fluxos, o primeiro toque novo, os pedidos de telas protegidas, quatro cenários de partida e 384.000 posições no mapa do ParkPilot com serviços de teste.

No primeiro ensaio completo, o shell da bancada tentou abrir `/dev/null` antes da montagem de `/dev`. O disco temporário de `verify_boot.py --spi-start --buffered` passou a incluir esse dispositivo, como no ensaio VMF. Na repetição com o mesmo perfil PQ LS, quatro sensores por eixo, sem câmera e com a mesma biblioteca gráfica, ambas as aplicações confirmaram as filas e a ativação do visor. Aos 4 e 16 segundos, a original mostrou o teclado de antifurto e a reconstrução mostrou o rádio FM, com imagem idêntica à do ensaio anterior. Ambas registraram falha crítica do GStreamer. O ensaio passivo não enviou código, toque nem autorização.

Passaram 39 testes em Python. A conferência do SHA-256 do pacote original e dos 16 componentes passou. A aplicação original não carregou a UI23. A inicialização após desbloqueio e a devolução do visor e do toque ao ParkPilot físico continuam sem comprovação. Nenhum pacote USB foi produzido.

### Comparação gráfica do antifurto na partida da 5532 LS

O grupo de janelas foi conferido nos [testes públicos do controlador](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/tests/test_proxies.cpp#L1601-L1604) e na [tabela de avisos](https://github.com/dmaniaa/rcd330-fw/blob/b9f86a6651409a6b3a34aeaa5f08cf507ed4a043/src/hmi/control_logic/subsystem/display/vdisplayproxy.cpp#L32-L45). A camada 15 contém a cena de entrada. A camada 26 contém três cenas de aviso com fundos próprios e texto dinâmico. O catálogo de outra versão não identifica com segurança qual mensagem do serviço corresponde a cada cena da LS.

O modo de bancada `prepare_scene.py --passive-ls` usa as cenas IGDT nativas em uma cópia da reconstrução. Quando a central emulada já informou bloqueio, a cena de entrada aparece antes do primeiro quadro do rádio. Os três avisos possuem a estrutura gráfica, sem mensagens, contadores ou temporizadores inventados. Não há campo editável, captura de dígitos, envio de código ou implementação de validação. O programa continua dependente do controlador original para autorizar qualquer sessão. O modo passivo é exclusivo do ensaio de imagem em RAM.

Na comparação completa, o primeiro quadro de 800 × 480 coincidiu byte por byte com a referência independente da 5532 LS. Aos 4 e 16 segundos, os únicos 78 pixels diferentes eram do cursor, que permanece estático no ensaio. A rodada inicial apresentou perda de mensagens VMF. Na final, as verificações de fila e comunicação passaram. A asserção do GStreamer continuou presente tanto na referência quanto na reconstrução e reprovou o ensaio completo. Os avisos secundários não foram observados na aplicação original.

O ensaio ARM separado usou 217 recursos LS e serviços simulados. Verificou as quatro janelas, a suspensão do toque, o retorno após liberação simulada e os quatro cenários de partida. Corrigido o descarte de toques pendentes quando o ParkPilot abre ou fecha antes da primeira página. O teste cobre as 384.000 posições e a primeira interação seguinte. Os 39 testes em Python passaram. O arquivo LS e os 16 componentes originais conferidos permaneceram íntegros.

A reconstrução é um executável alternativo de bancada. O aplicativo original da 187C continua sem carregar a UI23. A validação real do antifurto e a transferência do visor e do toque após essa validação não foram demonstradas. A inicialização física e a operação do ParkPilot no veículo não foram testadas. Nenhum pacote USB foi produzido.

### Carregamento dos módulos da UI23 e transferência do toque na reconstrução ARM

Em `tools/jetta_live/igdt_source`, a opção `--shared-dir` de `link_bench.py` e `verify_boot.py` permite ensaiar a reconstrução passiva com `libui23.so` e `libui23page.so`. A verificação confere as dependências ARM, as funções importadas e os tipos do emissor e do receptor Qt. O ensaio carrega os módulos pelo vinculador dinâmico no próprio processo da reconstrução em RAM. O executável de fábrica analisado por `verify_native23.py` não tem essas dependências nem importa as funções da página.

A reconstrução só oferece a página quando o dispositivo de toque está configurado, o sinal Qt está conectado e a thread de leitura iniciou. Uma falha de leitura retira o foco da UI23. A retomada requer outra avaliação da página e dos serviços. O evento conserva o instante da leitura e a geração do destino durante a espera na fila Qt. Um toque anterior à troca de página não pode clicar na nova tela. Se a fila do IGDT lotar ao soltar o dedo, o contato antigo é cancelado para que o primeiro toque do ParkPilot chegue ao destino correto.

#### Ensaios em memória

- Na partida com `--spi-start --buffered`, emulação gráfica, quatro sensores por eixo e câmera desativada, o processo confirmou a inscrição no fluxo VMF, a preparação da página e a inicialização do caminho de toque. O antifurto permaneceu em primeiro plano. A UI23 não recebeu o visor e o toque durante esse ensaio. Nenhum código foi enviado.
- A primeira imagem foi idêntica à da execução separada do aplicativo original. Aos 4 e 16 segundos, apenas os 78 pixels do cursor diferiram. A falha de mídia do GStreamer reprovou as duas execuções. Em uma tentativa anterior o driver virtual do toque também falhou na inicialização com erro −22 e a tela permaneceu preta. A execução final reconheceu o controlador T100.
- Nos testes ARM com serviços simulados, passaram a entrada da UI23, a interrupção pelo ParkPilot, o retorno, os toques atrasados, a fila cheia, a perda do leitor e a recuperação. O teste usou 217 recursos gráficos LS e verificou 384.000 posições de toque. Os 43 testes Python passaram. O pacote LS e os 16 componentes conferidos permaneceram íntegros.

#### Limite da integração

A fábrica de páginas da reconstrução pública não fornece as quatro instâncias reais das janelas protegidas. A solicitação de uma janela sem instância mantém a prioridade do sistema. A confirmação de fechamento depende do controlador original. Reproduzir a imagem de partida não demonstra autorização, recepção de dados reais nem entrega do foco. Falta um ponto de integração no aplicativo de fábrica para registrar a UI23, receber a confirmação do sistema e acompanhar a entrada e a saída do ParkPilot. Não foi produzida uma atualização para o veículo.

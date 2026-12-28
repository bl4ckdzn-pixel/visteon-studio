# Jetta UI15 • bancada ARM

O Visteon Studio MIB2 abre no Emulador com a variante UI15 quando ela está disponível no projeto local. Clique em **Iniciar emulação**. A opção **Prévia HTML** abre a interface de navegador separadamente.

## O que está rodando

O pacote local `emulator/variants/5532-passat-b8-UI15-JETTA-BR10-QEMU-APENAS.tar` usa a extensão ARM do Jetta no HMI 5532. SHA-256 da UI15 `ea49bc5edeaf762f026b8a53f6f2a4bbca45223a168973c14abbc9045c886267`. O executável da central e os serviços de projeção continuam os do 5532. O menu é aberto no primeiro quadro reconhecido do rádio. A bancada virtual usa o estado de fábrica já oferecido pelo emulador. Nenhum código antifurto foi digitado ou removido da unidade física.

Em **Sport**, toque no centro de um instrumento de ponteiro para alternar entre três fundos. Toque no nome abaixo para trocar a leitura. A força G mantém sua apresentação própria no ARM. A prévia HTML mostra uma galeria ao tocar no mostrador e permite guardar os fundos. A prévia usa o mostrador, a iluminação, a sombra e os 180 quadros dos ponteiros do 5532 na espera. A hora digital vem do dispositivo. A tela de espera nativa continua a cargo do sistema da Visteon. Não consegui confirmar o relógio na saída de vídeo do emulador.

Os fundos 01750 e 01751, a escala circular 01709 e o ponteiro 01764 vieram dos recursos locais da MIB2 PQ P0478T. A seleção e a composição são deste projeto. A referência local tem modificações de terceiros. As três marcas de projeção na prévia usam os PNGs de estado desconectado do 5532. No ARM são desenhadas pelo aplicativo original. A UI15 altera a cor do fundo da tela de espera do App-Connect e mantém os controles de conexão.

## Resultado USB

O macOS detectou um iPhone 15 Pro físico, disponível e pareado. O QEMU ARM deste projeto não oferece o dispositivo usb-host. Na UI15, o barramento virtual mostrou apenas a raiz USB. O toque no Apple CarPlay manteve o aviso para conectar por USB. O HMI, connect_mgr, carplay_App e uma instância de iap2d estavam ativos. As entradas de carplayd estavam encerradas. A causa do encerramento não foi determinada. Nenhuma sessão com o telefone foi estabelecida. O ensaio anterior de 290 testes de software sem fio foi feito na UI14 com um componente temporário.

## Limites

A UI15 não inclui o HTML como sistema operacional e não tem todos os recursos da prévia. Os dados do veículo na bancada continuam simulados. A primeira partida da UI15 falhou na inicialização do controlador de toque virtual Atmel. A segunda aceitou os toques e a troca de fundos. O backup 5532 permanece separado e inalterado. A UI15 é exclusiva do emulador. Não use como atualização na central.

## Verificação repetível

Execute na raiz do projeto local `VS_B8=1 VS_UI15=1 swift test -j 1 --filter testB8TouchRoutes`. O teste integrado passou em 57,98 segundos, sem falha. Verificou a grade inicial, a seleção de português, a troca de fundos sem troca de página e a entrada no aplicativo nativo de projeção. A validação do navegador também passou, incluindo o rodapé expandido e recolhido. A confirmação de uma sessão CarPlay exige conexão com um receptor real.

O arquivo ZIP do aplicativo para Mac depende das pastas locais do projeto visteon-studio, incluindo a imagem UI15, o QEMU e seus recursos. A imagem ARM permanece no projeto e não está no ZIP. O aplicativo tem assinatura local.

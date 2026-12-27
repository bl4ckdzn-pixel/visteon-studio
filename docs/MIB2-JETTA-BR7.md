# MIB2 para Jetta no Visteon Studio

## Como experimentar

Abra `dist/MIB2-Jetta.html` no Safari ou Chrome. É uma prévia local. Os botões fora da tela permitem ir direto para cada função. No menu, use a seta inferior para ver a segunda página.

- Em **Sport**, toque em cada mostrador para escolher pressão do turbo, temperatura, potência ou força G. As setas superiores alternam entre os instrumentos e o cronômetro.
- Em **Simular**, mude velocidade e carga. Em **Viagem**, acompanhe consumo e distância. Os valores são fictícios.
- Em **Modos**, escolha Eco, Comfort, Normal, Sport ou Individual. Nenhuma dessas escolhas atua no veículo.
- Em **Cores**, escolha uma das dez cores, ajuste o brilho ou acompanhe o perfil automaticamente.
- Em **Abertura**, use as setas para selecionar uma das sete opções. Toque em Visualizar para ampliar. Se o navegador permitir o armazenamento local, o simulador lembra as escolhas visuais.
- Em **Home**, use Trocar disposição para reorganizar as informações.
- Nas páginas marcadas como captura, o painel mostra imagens de referência do 5532 no QEMU. Som, telefone, mídia, rádio, App-Connect e configurações nativas exigem o aplicativo para interação completa. CarPlay sem fio ficou fora desta etapa.

## Verificação

O Colab recebeu um pacote com 12 arquivos de código e recursos do painel, sem o firmware inteiro, registros do carro ou dados do telefone. A execução usou dois processos para o ensaio das telas. O renderizador foi verificado no Linux x86 e em ARM de 32 bits por qemu-arm. Os testes comparam o desenho repetido e as amostras entre arquiteturas. O app SwiftUI e a emulação integrada ARM/RH850 precisam do Mac.

A pasta `docs/b8-lab/colab/br7` guarda as capturas e os resultados da matriz. Para repetir os testes nativos, abra o caderno de desenvolvimento gerado por `tools/b8/colab/notebook.py` no Colab e selecione uma sessão de CPU nova. O código de entrada fica incluído no caderno. Mantenha o arquivo privado.

## Limites

A variante BR7 é exclusiva para o emulador. Os desenhos seguem referências da família MIB2 e não foram validados em todas as variantes de fábrica. A imagem virtual 5532 não é uma atualização para a unidade 6RF035187C com software 5516. Não copie os arquivos da pasta de emulação para a central.

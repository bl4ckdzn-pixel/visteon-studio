# UI23 5547 para a 6RF035187C: sistema completo

Versão 5, feita depois do uso das versões anteriores na central. Esta versão só foi ensaiada no computador. Teste com o carro parado.

## O que mudou da versão 4 para a 5

- **Volume:** com a UI23 na tela, aparece só a faixa da UI23, na cor do tema. Ela também aparece sobre o CarPlay e quando o volume já está no máximo ou no mínimo. Se outro aviso de fábrica estiver aberto, a faixa por cima dele também é a da UI23.
- **ParkPilot:** a tela agora é da UI23, com o seu carro visto de cima, quatro sensores na frente e quatro atrás. Os sensores mantêm as cores de fábrica em todos os temas: vermelho nas duas distâncias mais próximas e âmbar nas demais. Ficaram só os botões de som e de fechar. Os de frenagem de manobra e de câmera foram retirados e não respondem ao toque.
- **Número próprio:** a central mostra **5547** no lugar de 5532. Ao remover a UI23, o número volta para 5532.

A página de fábrica do ParkPilot continua funcionando por baixo: ela decide quando abrir e fechar e cuida do som. A UI23 troca só a imagem. Se a UI23 não puder desenhar, o aviso de fábrica aparece, para você nunca ficar sem ele.

## O que mudou da versão 3 para a 4

- Abrir, fechar e trocar de tela pelas setas é imediato, sem deslizar. Só se movem o arraste com o dedo, as listas, a barra inferior e a barra lateral.
- O desenho foi refeito para caber em 60 quadros por segundo, o ritmo do painel da central. Os mostradores, que pesavam mais, custam cerca de um quarto do que custavam.
- Os ponteiros andam até cada leitura nova, em vez de saltar. O número continua sendo sempre a última leitura.
- A imagem vai para o chip gráfico por um caminho direto do próprio driver da central. Ao abrir, a UI23 confere esse caminho com um desenho de teste. Se algo não bater, ou se ela cair logo ao abrir, usa o caminho comum, mais lento.

Os 60 quadros por segundo são o objetivo. O custo foi medido no emulador, e o ritmo real só se confirma na central. Na tela Imagens, o começo do arraste ainda pode falhar um quadro.

## O que mudou da versão 2 para a 3

- Arraste e listas acompanham o dedo, com quadros mais frequentes.
- O botão físico abre a função direto, sem mostrar o menu antes.
- Ícones do menu redesenhados, nítidos.
- A barra inferior diminui e volta com animação, com os ícones centrados.
- No desempenho, as setas trocam de aba. Com a barra diminuída, os mostradores crescem e as setas somem.
- Na mídia, Fontes abre uma barra lateral. No rádio, a faixa também.
- Arraste para o lado troca foto, e sobre a capa da mídia troca a faixa. Segurar uma memória do rádio grava a estação.

O pacote leva o sistema inteiro: todos os arquivos da 5532 original, mais a UI23. Não é preciso instalar a 5532 antes, nem remover a UI23 anterior. Só quatro itens ficam de fora: kernel, bootloader, controlador do carro (VIP) e firmware do Bluetooth. A central já tem os da 5532, e regravá-los só criaria risco. Por isso, não instale em uma central com outra versão de base.

O número 5547 é só o nome desta versão. O atualizador da 5532 compara outra marca interna e não lê esse número. Outros projetos já usaram números próprios de quatro dígitos. A confirmação final só vem na sua central.

## Antes de instalar

1. Confirme em Ajustes, Informações do sistema da interface original, que o software é **5532**, ou **5547** se esta versão já estiver instalada.
2. Confirme que o rádio está desbloqueado e tenha o PIN à mão.
3. Prepare três pendrives FAT32, cada um com **um só** arquivo `.tar`, sem mudar o nome:
   - A: `UI23/std_plus_pss-6.5inch_5547_VW_PQ_ROW_UI23.tar`
   - B: `UI23_REMOVER/std_plus_pss-6.5inch_5547_VW_PQ_ROW_UI23_REMOVER.tar`
   - C: a 5532 original, `std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar`
4. Depois de copiar, confira os arquivos A e B com `SHA256SUMS`.

## Instalar

1. Abra a interface original. Com a versão 2 instalada, segure os dois botões giratórios e o SETUP por 15 segundos, ou use o arquivo `ui23-desligar`. Com a primeira versão, reinicie a central duas vezes seguidas, antes de 90 segundos de cada partida.
2. Ligue um carregador de bateria ou deixe o motor funcionando em local aberto. A energia não pode cair durante a gravação, que agora demora mais por levar o sistema inteiro.
3. Tire o cartão SD e coloque o pendrive A.
4. Segure **Setup** por 5 a 6 segundos, escolha **Update software** e o arquivo, e confirme.
5. Não toque em nada até a central reiniciar sozinha.
6. Tire o pendrive e leia `ui23-resultado.txt` no computador. A última linha deve ser `UI23 instalada`. Se disser `NAO instalada`, a central ficou com a interface original.

## Trocar entre a UI23 e a original

1. **Botões.** Segure os **dois botões giratórios e o SETUP por 15 segundos**. A central troca de interface e guarda a escolha. O mesmo gesto volta para a UI23. Não aperte nenhum outro botão junto e espere alguns segundos depois da partida. Para trocar de novo, solte tudo antes. Se a central reiniciar antes dos 15 segundos, a troca acontece na partida seguinte, desde que os botões tenham ficado apertados por mais de 4 segundos.
2. **Pendrive ou cartão.** Um arquivo vazio chamado `ui23-desligar` abre a original em alguns segundos. O nome `ui23-ligar` abre a UI23.

O botão de volume é lido pelo controlador do carro e não chega ao sistema. Na prática, a troca reconhece SETUP e o botão de sintonia.

## Se a UI23 fechar ou travar

- Se fechar sozinha, ela abre de novo. Depois de 4 quedas em 10 minutos, a original abre até a próxima partida.
- Depois de 5 partidas seguidas com menos de 30 segundos, a sexta abre a original, só daquela vez.
- Se a imagem congelar sem fechar, use os botões. Eles são lidos por um programa separado.
- As últimas quedas ficam anotadas em `/pss2/ui23/quedas.txt`.
- Depois de uma queda nos primeiros 30 segundos, o arquivo `/pss2/ui23/envio-comum` deixa a UI23 no caminho gráfico comum. Apague-o para tentar o direto de novo.

Para apagar a UI23, volte para a original e instale o pacote B. Para regravar tudo, volte para a original e instale a 5532 (C).

Se nem a interface original abrir, nenhum pendrive resolve por esse caminho. A saída restante seria o console interno da placa, que nunca testamos.

## O que continua sendo a tela original

- **Código antifurto:** a tela e a verificação são as de fábrica. A UI23 só aparece depois da liberação.
- **Outros avisos:** chamadas, Bluetooth, climatização, bateria e temperatura ainda usam o aviso de fábrica. Quando fecham, a UI23 volta na mesma tela.

## O que não funciona na UI23

- **Câmera de ré:** não implementada. Se o carro tiver câmera, a imagem não aparece.
- **Atualização de software:** o botão não faz nada. Atualize pela interface original.
- **Waze e espelhamento:** dependem da ponte ESP32-S3, que ainda não foi montada.
- **Spotify direto na central:** não faz parte deste pacote. O Spotify por Bluetooth faz.

## O que o pacote altera

- Regrava `/opt`, `/etc`, `/usr`, `/mirrorlink` e `/lib/firmware` com os arquivos da 5532.
- `/opt/hmi` vira um seletor. O original é conferido por SHA-256 e guardado em `/opt/ui23/original/hmi`.
- Cria `/opt/ui23` e `/pss2/ui23`.
- A marca interna de versão fica em 7.5.0.4. Sem isso, a central recusaria a 5532 original por ter a mesma versão.
- Kernel, bootloader, controlador do carro, Bluetooth e antifurto não são tocados.

## O que foi ensaiado

Tudo no QEMU, com o kernel da 5532: instalação sobre a UI23 anterior e sobre outra versão, falta de espaço, arquivo danificado, reinstalação, remoção, atalho de botões, teclas presas na partida, reinício no meio do atalho, quedas, partidas curtas e troca por pendrive. Cada arquivo de fábrica do pacote foi comparado com a 5532 original.

A partida completa foi vista uma vez: a tela do código antifurto ficou idêntica à de fábrica. Essa partida mostrou um defeito, já corrigido: o teclado virtual começa com todas as teclas apertadas, e o atalho trocava a interface sozinho. Depois da correção, a interface não caiu nem trocou sozinha em oito partidas, mas a tela virtual ficou preta. A 5532 original também ficou preta na mesma bancada, então o resultado visual não vale para nenhuma das duas.

Não foi ensaiado: o atualizador de fábrica com este pacote, o atalho com os botões reais, a UI23 com a biblioteca Qt da central (o emulador usa uma substituta) e o ParkPilot com sensores reais. A primeira versão mostrou, na central, que a biblioteca real carrega a UI23.

## Montagem e ensaio

```sh
python3 tools/ui23_pacote/montar.py emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar .build/pacote-ui23
```

`ensaio_instalador.sh` e `ensaio_seletor.sh` rodam dentro do QEMU, no lugar do `/init`. O formato do pacote segue as notas do `rcd330-noname-mods` sobre o atualizador da 5532, e a leitura do pendrive segue o `rcd330-noname-redux`.

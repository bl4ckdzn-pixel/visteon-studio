# Jetta UI18 no emulador ARM/QEMU

Use o Visteon Studio MIB2 0.18.0 com a variante local identificada no [histórico](HISTORICO-MIB2.md). O ZIP do app depende da instalação local do QEMU e do arquivo em `emulator/variants`. A variante é exclusiva para emulação. O backup 5532 fica separado.

## Verificação no Mac

1. Pare a emulação anterior e abra o app atualizado. Escolha **Emulador → Jetta UI18 · ARM / QEMU**.
2. Abra **Veículo** e deixe o ponteiro parado por três segundos. O fundo deve acompanhar a barra até os ícones, mantendo as proporções do carro. Mova o ponteiro para reabrir a barra. Um toque na área liberada deve apenas reabrir a barra.
3. Em **Seleção → Treino Think Blue**, confira a legenda única sobre os mostradores e repita o teste da barra.
4. Na segunda página do menu, confira **Manutenção** e **Ajustes**. Cada atalho deve abrir uma tela diferente.
5. Em **Ajustes**, avance uma página e abra o Climatronic. Os quatro botões são Menu, A/C, AUTO e SYNC. Confira os toques com a barra nos dois tamanhos.

O programa ARM controla as telas e os destinos. O app do Mac controla a animação e a correspondência entre os toques e o quadro de 800 × 480. O seletor de cores, a abertura, o relógio em espera, as leituras e o ParkPilot conservam suas áreas de controle. A prévia HTML permanece na UI17.

## Testes

- `swift test -j 1 --filter testCompactDockTouches` confere as coordenadas e as exceções.
- `VS_B8=1 VS_BAR18=1 swift test -j 1 --filter testB8TouchRoutes` inicia uma sessão QEMU com a variante local e verifica os destinos. Os quadros PPM do convidado mostram a barra aberta. O recolhimento ocorre na composição do Mac.

# Jetta UI19 · ARM / QEMU no Mac

O aplicativo 0.19.0 seleciona a variante local UI19. O [histórico](HISTORICO-MIB2.md) separa o material de bancada do backup 5532. O ZIP depende da instalação local do QEMU, dos arquivos do projeto e da variante em `emulator/variants`. A prévia HTML continua na UI17.

## Conferência manual

- Em **Veículo**, aguarde três segundos sem mover o ponteiro. O piso acompanha a barra. Os ícones mantêm espaço acima e abaixo. Um toque no espaço liberado só reabre a barra.
- Em **Seleção → Treino Think Blue**, confira a pontuação, o anel segmentado, a velocidade central e o consumo. A escala de eficiência usa azul e a barra usa a cor do sistema.
- Na segunda página, confira **Manutenção → Pneus**. O destaque acompanha as duas laterais de pneus visíveis na foto. As indicações de saúde são simuladas.
- Em **Cores**, selecione uma cor manual e confira o menu, as barras e os controles. O modo colorido do menu pode ser restaurado em **Tema do menu**. Temperaturas, alertas e emblemas preservam as respectivas cores.
- Em **Ajustes**, arraste a lista verticalmente ou use o trackpad ou a roda do mouse. Cabeçalho e rodapé ficam fora da área rolável. Confira o retorno do Climatronic na mesma posição e as três opções em **Idioma**.
- No Climatronic, teste as duas zonas, o botão ON/OFF, a velocidade e os cinco atalhos inferiores. O último alterna entre frente, pés e vidro.

## Recursos e testes

A partir do atlas UI17 da bancada, rode em sequência `tools/b8/colab/climate19.py` e `tools/b8/colab/flags19.py` no ambiente gráfico do Colab. O segundo usa as bandeiras de Noto Color Emoji. Mantenha juntos o cabeçalho ui_assets.h atualizado e o atlas ampliado. O arquivo extra.bin contém as duas extensões para anexar uma única vez à cópia local do atlas base. O firmware permanece no Mac.

O teste C em `tools/b8/preview16.c` verifica a navegação e as cores com esses recursos. O teste `swift test -j 1 --filter testCompactDockTouches` cobre o mapeamento dos toques. Para verificar o convidado, use `VS_B8=1 VS_BAR18=1 swift test -j 1 --filter testB8TouchRoutes`. Os quadros do convidado têm a barra aberta. O app compõe o recolhimento no Mac.

## Resultado local

O teste completo das rotas selecionadas terminou em 220,6 segundos, com 18 quadros registrados e zero falhas. A primeira partida ficou sem imagem. O emulador reiniciou automaticamente e a segunda chegou ao rádio e à interface ARM. A inicialização na primeira tentativa ainda é intermitente. A trilha percorreu menu, Manutenção, Pneus, rolagem de Ajustes, Climatronic, SYNC, retorno à lista, Estado do veículo, Seleção e Think Blue. A verificação em C incluiu os três idiomas e os 24 tons. O teste separado de eventos no Mac distinguiu clique, arraste e rolagem.

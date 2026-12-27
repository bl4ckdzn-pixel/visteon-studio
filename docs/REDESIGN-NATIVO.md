# Redesign nativo 5532 — somente emulação

## Implementação
A referência local fornecida pelo usuário é o dump MIB2 PQ P0478T, não o firmware ZR P0480T do Passat. Foram utilizadas máscaras semânticas de pictogramas extraídas de skin1, adaptadas para uma composição original da Visteon. Não transplantamos o HMI QNX, telas completas ou o executável de outra plataforma.

- tools/design_native_resources.py: 114 candidatos em três níveis de complexidade; novos cartões, ícones de fontes, reprodução, telefone, rádio, cabeçalho e controles; os estados de indisponibilidade são preservados. Formatos e dimensões de destino permanecem iguais.
- vstudio native-resource-redesign: verifica o hash do firmware original, decodifica e recodifica, testa orçamento de cada descriptor OVG, seleciona a maior qualidade que cabe. Na segunda rodada, 110 recursos redesenhados, 82 recoloridos e 4 logos indisponíveis de App-Connect mantidos intactos.
- tools/build_native_executive_variant.py: verifica identidade de todos os membros não modificados, elimina config.txt, scripts OEM de atualização e u-boot.bin. A variante só-gráfica é 5532-redesign-QEMU-APENAS.tar.
- tools/guest_vehicle/design_style.py e style_render.h: extensão ARM do HMI para aplicar ícones nas telas de ajustes (reconhecimento conservador do título/rótulos em inglês) e bordas nos cartões de App-Connect. Não captura nem altera os toques nesses elementos.
- Variante combinada: 5532-redesign-nativo-QEMU-APENAS.tar. Extensão de veículo de laboratório conservada; os dados não são do carro.
- Registro de associação: emulator/redesign-assets-v2/adaptation.json; resultados reais: docs/redesign-resources-v2.log; hashes: docs/redesign-variant.json.

## Testes
Primeira rodada QEMU só-gráfica: testDefaultEmulatorProfileMenus, 5 menus principais e navegação de submenus reais. Resultado: PASS (109,782 s), docs/redesign-qemu.log. Capturas em docs/redesign-review.
A segunda rodada testa a variante com extensão ARM. Não afirmar instalação no carro, todos os submenus possíveis, dados CAN reais ou CarPlay sem fio.

Segunda rodada QEMU combinada: PASS (112,891 s), docs/redesign-native-qemu.log. Todos os 7 cabeçalhos reconhecidos 32/32 e cartões App-Connect confirmados no log do guest. Foram salvas 11 capturas PNG reais, métricas de diferença e montagem ANTES-DEPOIS.jpg em docs/redesign-review. Somente os cinco menus principais e seis submenus enumerados foram testados. A extensão contextual reconhece texto em inglês; as texturas OVG são independentes do idioma. O botão Veiculo ficou visível no rádio; o teste de navegação dos quatro painéis foi feito na variante anterior.

[Desempenho e condução na variante ARM em português](PERFORMANCE-NATIVA.md)

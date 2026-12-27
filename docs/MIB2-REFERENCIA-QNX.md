# Análise de referência MIB2 e extensão do HMI Visteon

## Origem e escopo
Dump local fornecido pelo usuário: MST2_EU_VW_PQ_P0478T_CM_Milti color_Car_dump, modificado por terceiros. Não é o firmware ZR_P0480T do Passat B8 citado anteriormente. Não foi executado nem instalado. A leitura foi feita offline, em três partições QNX6, sem montar/escrever o dump.

- Inventário: emulator/mib-reference/inventory.json, sem erros de travessia.
- Seleção de arquivos de recursos e SHA-256: emulator/mib-reference/resource-manifest.json.
- 2.382 imagens do skin0 e 1.932 do skin1 decodificadas em PNG; uma rejeitada por checksum.
- 884 entradas no skin1-viewhandler.zip; definições/código de interface não intercambiáveis com a Visteon.
- Diretórios skin0-images-reference-png e skin1-images-reference-png, com index.json.
- Ferramentas: tools/qnx6_inventory.py, tools/extract_mib_reference.py, tools/mcf_reference_inventory.py.
- Os MCF/RES/JXE da MIB2 QNX não são os OVG/ELF da Visteon Linux. O material é referência de arquitetura, não um pacote compatível.

## Variante experimental do guest
A variante 5532-executivo-veiculo-GUEST-QEMU-APENAS.tar contém uma extensão original ARM (tools/guest_vehicle/vehicle.c) e fonte rasterizada. O HMI original continua intacto. A extensão usa o framebuffer e os eventos de toque do guest, não widgets SwiftUI do Studio. O pacote não contém config.txt, scripts OEM de atualização ou u-boot.bin e não deve ser instalado na multimídia física.
- Radio em inglês: botão VEICULO no rodapé. Quatro telas: esporte, consumo, perfis, informação.
- Telemetria e perfis são experimentais/simulados; não enviam comandos à ECU.
- Teste QEMU opt-in GuestVehicleTests/testNativeVehicleGuest: biblioteca ARM carregada, framebuffer 32bpp e fonte, toque abriu painel, navegou nas abas, fechou painel, botão MEDIA voltou à página 82.
- Evidências: docs/guest-vehicle-qemu.log e docs/guest-vehicle-frames/*.png.
- Preset: Emulação > Veículo nativo (pare antes de trocar).
- Nenhuma compatibilidade de gravação com 5516 foi estabelecida. CarPlay sem fio verdadeiro não validado/ativo; requer integração, autenticação e Wi-Fi compatível. Nenhuma alteração na central física.

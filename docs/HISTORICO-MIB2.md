# Jetta · identificação da Visteon e histórico

## SW 5516 é a versão original informada para a central

A [matriz](MATRIZ_COMPATIBILIDADE.md) registra Visteon 6RF035187C, HW 557, SW **5516**, MIB2 STD+ PQ de 6,5″, tela 800 × 480, Bluetooth C210, CarPlay 210.81 e Android Auto 1.3.0. A origem desta ficha é o histórico do projeto. Falta uma leitura atual da unidade do Jetta. O código 5516 sozinho não identifica uma imagem recuperável.

| Material | Uso e procedência |
|---|---|
| 5516 do Jetta | Nenhuma imagem integral da unidade foi identificada. Nenhuma gravação foi feita. |
| Relatórios 5516 e arquivos de terceiros | Referências de análise. O [estudo do backup](ANALISE-MODS-5516.md) aponta que a cópia parcial de aplicativos e codificações deixa de fora a imagem integral. |
| 5532 de laboratório | Arquivo local preservado, variante LS. Documentos antigos que dizem “5532 original” se referem ao arquivo sem modificações. A variante de barramento do carro continua por confirmar. |
| UI14 sobre 5532 | Interface experimental ARM montada localmente para QEMU. Sem instalador para a central. |
| HTML e aplicativo macOS | Simulador independente. O menu Sistema exibe as versões de referência. |

### Identificação por arquivo

- Base local de 223.362.048 bytes, `std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar`, SHA-256 `7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f`.
- Variante local `5532-passat-b8-UI14-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `5ae7fa6233321eb027daffbea7f5941e48ddc8b3e1a0e391bff7ca6e8b3c7bda`.
- Prévia `dist/MIB2-Jetta.html`, SHA-256 `193b2b52aa752fd9337a94c2ceb11c7ccf04c933a32a3cbf28f4184f5fc90d3b`.

Esses valores identificam os arquivos lidos. Não comprovam compatibilidade com a unidade. Os arquivos TAR permanecem fora do Git. Consulte também [hardware](HARDWARE.md) e [análise da atualização](UPDATE-5532-187C.md).

## Antes de testar na central

1. Com o carro parado, fotografar Informações do sistema, com peça, HW e SW visíveis. Ocultar o número de série. Não iniciar atualização.
2. Conferir a identificação, a variante de barramento e a configuração de fábrica com a documentação da unidade. Registrar procedência e hash de uma cópia integral da própria central e validar a restauração em bancada com um especialista.
3. Só então avaliar uma adaptação específica para a base confirmada. Verificar inicialização, retomada, áudio, volume, comandos físicos, toque, Bluetooth, câmera de ré, sensores e desligamento em bancada antes de uso no carro. Nenhum desses testes físicos foi concluído. Não usar o TAR do emulador em USB ou SD na Visteon.

## Como os requisitos evoluíram

Síntese dos trechos acessíveis da [conversa anterior](https://chatgpt.com/c/6b2f5c97-8ea0-83e8-b375-73cff2e37e6e), dos registros do projeto e dos pedidos atuais. O histórico mais antigo ficou em carregamento. Esta síntese não é uma transcrição integral.

1. A meta é usar a Visteon de fábrica do Jetta. O Mac serve para desenvolver e conferir o projeto. A referência de navegação é a MIB2 do Passat B8, com instrumentos inspirados no GLI Mk7. Foram pedidos inicialização sem travar, ícones sem duplicação, resolução uniforme, animação fluida, meta de 60 fps, português do Brasil com outros idiomas e páginas personalizadas.
2. O desenho pedido é o Jetta preto do projeto em estilo Mk6.5, DRL de LED, rodas prata do Passat B8, sem placa com nome, cabine estilo 2016 e volante GTI. A revisão atual prioriza o interior bege e o teto solar fino na parte dianteira, inclusive visto por trás. A arte é ilustrativa. Faróis, rodas e volante não foram validados peça por peça.
3. A [publicação da GHF Garage](https://www.instagram.com/p/CtcQ6qLOspN/) orientou a grade, o seletor de veículo, a estrada, a bússola e o ParkPilot. Foram acessíveis fotos e o início do vídeo. A referência mostra outra instalação. Mantivemos o Jetta do projeto.
4. A tela de inspeção deve destacar peças inteiras em verde e amarelo sobre o carro translúcido, com motor EA888, câmbio e bateria alinhados. A vista lateral em Desde a partida foi ampliada. As posições são esquemáticas e os avisos simulados.
5. O menu abre colorido sobre preto. Em Ajustes → Cores da tela → Tema do menu há 24 tons e retorno ao colorido. A cor altera a multimídia. Climatronic e criação de páginas ficam fora da grade principal. Não há troca de modelo de veículo.
6. A meta de CarPlay sem fio, os dados reais do carro e a equivalência de todas as telas com a unidade física continuam em aberto. Consulte a [verificação por função](VALIDACAO-MIB2.md) e o [inventário](INVENTARIO.md).

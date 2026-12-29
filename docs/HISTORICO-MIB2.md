# Jetta · identificação da Visteon e histórico

## Rádio anterior do Jetta Highline TSI 2014

O proprietário confirmou que o Jetta saiu de fábrica com o **Volkswagen RCD 510**, com tela grande, sem GPS nem tecla NAV. A [tabela brasileira de oferta MY14, página 3](https://pt.scribd.com/document/234701487/Jetta-Diagrama-de-Oferta-MY14-Novo-Layout-21-02-14) lista o RCD 510 de série e o RNS 315 com navegação nos pacotes Exclusive e Premium. O vídeo mostra a central atual. O código da peça anterior permanece desconhecido.

Segundo o proprietário, o rádio antigo mostrava avisos do ar e dos bancos. O [manual brasileiro do Jetta, página 249 do PDF](https://www.vw.com.br/idhub/content/dam/onehub_pkw/importers/br/literatura-de-bordo/manual-jetta/my-2014_142-5b1-jbj_66.pdf#page=249) confirma a exibição temporária de informações do Climatronic no equipamento de fábrica. Na 187C com SW 5532, o proprietário relatou que esses avisos não aparecem. A [verificação dos sinais PQ](TELEMETRIA-5532.md#climatronic-no-jetta-2014-e-na-187c) mantém a origem dos avisos em investigação.

## Jetta com SW 5532 e pacote de referência 5532 LS

O proprietário confirmou que instalou na central do Jetta o **mesmo pacote 5532 PQ ROW LS do projeto**. A [matriz](MATRIZ_COMPATIBILIDADE.md) descreve a configuração anterior com o SW **5516** e registra Visteon 6RF035187C, HW 557, MIB2 STD+ PQ de 6,5″, tela 800 × 480, Bluetooth C210, CarPlay 210.81 e Android Auto 1.3.0. O perfil HS salvo no projeto é uma referência de bancada. A identificação do pacote LS pelo proprietário não mede o barramento físico nem revela as codificações persistentes.

| Material | Uso e procedência |
|---|---|
| 5532 do Jetta | O proprietário identificou o arquivo LS local como o usado na atualização. ParkPilot original com quatro sensores dianteiros e quatro traseiros, sem câmera. |
| 5516 do Jetta | Versão anterior. Nenhuma imagem integral da unidade foi identificada no projeto. |
| Relatórios 5516 e arquivos de terceiros | Referências de análise. O [estudo do backup](ANALISE-MODS-5516.md) aponta que a cópia parcial de aplicativos e codificações deixa de fora a imagem integral. |
| 5532 LS de referência | Pacote de atualização com 3.749 entradas, CODINGS=0 e a interface original `opt/hmi`. Os documentos antigos chamam esse arquivo sem modificações de “5532 original” ou “backup”. A restauração integral da unidade ainda não foi demonstrada. |
| UI23.1 com VMF | [Ensaio com os serviços da 5532 LS](TELEMETRIA-5532.md). O Studio alterna entre a tela VW e os quadros do leitor ARM, encaminha toques e dá prioridade à ré. Essa integração depende do Mac. |
| UI23.1 de testes | [Bancada ARM/QEMU atual](BANCADA-UI23.md). A imagem de 885 entradas executa `opt/vstudio/jetta23`. Ela não inclui `opt/hmi`, `config.txt` nem os scripts de atualização. Ainda não há instalador da UI23.1 para a central. |
| UI21 de testes | [Bancada ARM/QEMU anterior](BANCADA-UI21.md). Monitor de desempenho e volume. |
| UI20 de testes | [Bancada anterior](BANCADA-UI20.md). Aplicativo independente, sem o processo de interface anterior. |
| UI19 sobre 5532 | [Bancada anterior ARM/QEMU](BANCADA-UI19.md). Rolagem, temas e Climatronic. |
| UI18 sobre 5532 | [Bancada anterior ARM/QEMU](BANCADA-UI18.md). Barra retrátil, Climatronic e menu. |
| UI17 sobre 5532 | [Bancada ARM do Mac](BANCADA-UI17.md). A opção HTML interativo usa WebKit e os dados do simulador. |
| UI16 sobre 5532 | [Bancada ARM anterior](BANCADA-UI16.md), instalada apenas no ambiente de teste do Mac. |
| UI14 sobre 5532 | Interface experimental ARM montada localmente para QEMU. Sem instalador para a central. |
| HTML e aplicativo macOS | Simulador independente. O menu Sistema exibe as versões de referência. |

### Identificação por arquivo

- Bancada UI21 `5532-passat-b8-UI21-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `3b087e56c0e6aff741ff638faaec86b8658a5f50d9903d1ef60d4bf3bb834528`. Uso exclusivo no QEMU.
- Bancada anterior UI20 `5532-passat-b8-UI20-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `fd4ba5f6fdcf9c7866943b363ce7a39fa07c084259b199b5984ffe59104ac993`. Uso exclusivo no QEMU.
- Bancada anterior `5532-passat-b8-AC-UI19-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `0546b22795c90ef8f7627f70e6a5679a655685781c521963c107cdb274397703`.
- Bancada anterior `5532-passat-b8-UI18-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `a9f72af6d1aa45f4b2c2e1c8c08b084ed7fe921172a66478f3a0322c3ab3edc3`.
- Bancada anterior `5532-passat-b8-UI17-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `cfbf6cf5a7fdd5766e9c9cd7d9c3b3467c7072fd5a81c72ce626158840a587e3`.
- Bancada anterior `5532-passat-b8-UI16-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `347badba6218327dfe29d432cfe08a432f38991180bc2fe94f9a469c59970f94`.

- Base local de 223.362.048 bytes, `std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar`, SHA-256 `7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f`.
- Variante local `5532-passat-b8-UI14-JETTA-BR10-QEMU-APENAS.tar`, SHA-256 `5ae7fa6233321eb027daffbea7f5941e48ddc8b3e1a0e391bff7ca6e8b3c7bda`.
- Prévia `dist/MIB2-Jetta.html`, SHA-256 `5493c9d6643c0a5a07ed13c88824aaa494447197f8d8e9f583312a06f9f1a7b5`.

Esses valores identificam os arquivos lidos. Não comprovam compatibilidade com a unidade. Os arquivos TAR permanecem fora do Git. Consulte também [hardware](HARDWARE.md) e [análise da atualização](UPDATE-5532-187C.md).

## Antes de testar na central

1. Usar o pacote 5532 LS identificado acima para comparar os serviços e os arquivos da bancada.
2. Verificar a inicialização e a retomada da interface após autorização original da central, a devolução do visor e do toque, o áudio, o volume, os comandos físicos, o Bluetooth e o desligamento.
3. Confirmar a prioridade do ParkPilot pela ré, pelo botão e pela aproximação, incluindo acionamentos simultâneos. A validação física e a recuperação da unidade ainda estão pendentes. Não usar o TAR do emulador em USB ou SD na Visteon.

## Como os requisitos evoluíram

Síntese dos trechos acessíveis da [conversa anterior](https://chatgpt.com/c/6b2f5c97-8ea0-83e8-b375-73cff2e37e6e), dos registros do projeto e dos pedidos atuais. O histórico mais antigo ficou em carregamento. Esta síntese não é uma transcrição integral.

1. A meta é usar a Visteon de fábrica do Jetta. O Mac serve para desenvolver e conferir o projeto. A referência de navegação é a MIB2 do Passat B8, com instrumentos inspirados no GLI Mk7. Foram pedidos inicialização sem travar, ícones sem duplicação, resolução uniforme, animação fluida, meta de 60 fps, português do Brasil com outros idiomas e páginas personalizadas.
2. O desenho pedido é o Jetta preto do projeto em estilo Mk6.5, DRL de LED, rodas prata do Passat B8, sem placa com nome, cabine estilo 2016 e volante GTI. A revisão atual prioriza o interior bege e o teto solar fino na parte dianteira, inclusive visto por trás. A arte é ilustrativa. Faróis, rodas e volante não foram validados peça por peça.
3. A [publicação da GHF Garage](https://www.instagram.com/p/CtcQ6qLOspN/) orientou a grade, o seletor de veículo, a estrada, a bússola e o ParkPilot. Foram acessíveis fotos e o início do vídeo. A referência mostra outra instalação. Mantivemos o Jetta do projeto.
4. A tela de inspeção deve destacar peças inteiras em verde e amarelo sobre o carro translúcido, com motor EA888, câmbio e bateria alinhados. A vista lateral em Desde a partida foi ampliada. As posições são esquemáticas e os avisos simulados.
5. O menu abre colorido sobre preto. Em Ajustes → Cores da tela → Tema do menu há 24 tons e retorno ao colorido. A cor altera a multimídia. Climatronic e criação de páginas ficam fora da grade principal. Não há troca de modelo de veículo.
6. A meta de CarPlay sem fio, os dados reais do carro e a equivalência de todas as telas com a unidade física continuam em aberto. Consulte a [verificação por função](VALIDACAO-MIB2.md) e o [inventário](INVENTARIO.md).

## Teste do CarPlay na UI14

[Resultados no Mac e limitações da versão de bancada](CARPLAY-UI14.md)

## UI15 nativa do Jetta

Consulte a [bancada UI15](BANCADA-UI15.md) para os testes no ARM, a seleção de fundos, o relógio do 5532 e as limitações do USB. A imagem UI15 passou a ser a padrão na edição MIB2 para Mac. A UI14 permanece como referência histórica.


## UI16 do Jetta

A [bancada UI16](BANCADA-UI16.md) substituiu a UI15 como opção padrão no Visteon Studio MIB2. O painel mantém os destinos de Rádio, Mídias, Telefone, Som, Ajustes e App-Connect na extensão do Jetta. O App-Connect mostra as telas de orientação. O ensaio de USB da UI15 não comprova projeção na UI16. As verificações usam dados simulados.

# Visteon Studio

Aplicativo para macOS (Apple Silicon) que analisa firmware, projeta interfaces e simula a multimídia Visteon MIB2 STD+ PQ, peça 6RF035187C.

**O aplicativo não grava na central e não gera pacotes instaláveis.** Todos os dados do simulador são simulados e aparecem marcados assim.

## MIB2 do Jetta

Depois de clonar o repositório, abra [dist/MIB2-Jetta.html](dist/MIB2-Jetta.html) no navegador para usar o simulador local. Consulte o [guia da interface](docs/MIB2-JETTA-BR7.md).

Para montar a versão MIB2 no macOS com o Swift instalado, execute `./make-mib2.sh` e depois `open "dist/Visteon Studio MIB2.app"`. O script verifica a integridade do HTML antes de empacotá-lo.

Os firmwares, as dependências externas em `third_party`, os binários pré-compilados do emulador e as saídas de laboratório ficam fora do repositório. A prévia HTML pode ser aberta sem esses arquivos.

## Usar

```bash
./make-app.sh
```

```bash
open "dist/Visteon Studio.app"
```

Para importar um firmware, use Importar firmware ou arraste o `.tar` para a janela. O arquivo é só lido. Na tela Comparação, o arquivo arrastado entra como pacote modificado.

## O que faz

| Tela | Função |
|---|---|
| Central | Identidade da unidade e auditoria do projeto |
| Editor | Telas, elementos, ícones, cores, tipografia, temas e transições |
| Simulador | Interface interativa com sinais do CAN simulados |
| Inicialização | Tela de abertura, com texto ou imagem |
| Firmware | Análise do pacote e compatibilidade |
| Recursos | Texturas e arquivos, com teste de substituição |
| Comparação | Diferenças entre dois pacotes, com partes críticas marcadas |
| Versões | Cópias do projeto e do firmware, conferidas por SHA-256 |
| Recuperação | Etapas exigidas antes de qualquer gravação real |
| Viabilidade | O que é possível, condicional ou sem evidência |

## Linha de comando

```bash
swift run vstudio analyze pacote.tar
```

```bash
swift run vstudio diff original.tar modificado.tar
```

```bash
swift run vstudio extract pacote.tar pasta_saida --png
```

`extract` grava os arquivos em uma pasta vazia, um `SHA256SUMS.txt` conferível com `shasum -a 256 -c`, um `manifest.json` com o SHA-256 do pacote e de cada arquivo, e, com `--png`, as texturas decodificadas. Ele só escreve na pasta escolhida; nunca toca no pacote nem na central. O mesmo existe no app, em Recursos → Extrair.

`vstudio fixture saida.tar` cria um pacote sintético para testes, sem conteúdo da Volkswagen.

## Desenvolver

```bash
swift test
```

- `Sources/StudioCore`: leitura de tar, texturas, compatibilidade, comparação, sinais, projeto e versões. Não depende da interface.
- `Sources/VisteonStudio`: aplicativo SwiftUI.
- `Sources/vstudio`: linha de comando.
- `docs/DESCOBERTAS.md`: pesquisa, evidências e limitações.

O projeto em edição e as versões ficam em `~/Library/Application Support/Visteon Studio`.

## Limitações

- O leitor de texturas segue o formato documentado, mas só foi testado com arquivos sintéticos.
- Funções originais, como Rádio e Mídia, aparecem no simulador apenas como destino dos botões.
- Os textos e as telas originais de `opt/hmi` ainda não são extraídos.
- As fontes instaladas no Mac servem para a prévia. Usá-las na central exigiria licença própria.

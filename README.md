# Visteon Studio

> **Jetta · Visteon 6RF035187C · HW 557 · SW original informado 5516.** A 5532 é a base de laboratório. Ainda falta confirmar a unidade e validar uma cópia restaurável. Nenhum arquivo desta versão está pronto para instalar no carro.

[Firmware e histórico](docs/HISTORICO-MIB2.md) · [Testes por função](docs/VALIDACAO-MIB2.md) · [Inventário](docs/INVENTARIO.md)

Aplicativo para macOS (Apple Silicon) que analisa firmware, projeta interfaces e simula a multimídia Visteon MIB2 STD+ PQ, peça 6RF035187C.

**O aplicativo não grava na central e não gera pacotes instaláveis.** Todos os dados do simulador são simulados e aparecem marcados assim.

## MIB2 do Jetta

Depois de clonar o repositório, abra [dist/MIB2-Jetta.html](dist/MIB2-Jetta.html) no navegador para usar o simulador local. O [guia BR7](docs/MIB2-JETTA-BR7.md) descreve a versão anterior.

- Em **Home → Personalizar**, toque em cada posição para alternar os conteúdos. **Trocar disposição** gira os três painéis. As setas do rádio mudam a estação sem sair da Home. A rota da Home acompanha a navegação simulada.
- Em **Ajustes → Inicialização → Nome do perfil**, digite até 18 caracteres e salve. O sistema seleciona a saudação personalizada. Use **Visualizar** para conferir.
- Em **Dados da viagem**, deslize para os lados ou use as setas. Em **Som**, arraste os controles de graves, médios e agudos ou use os botões + e −.
- Em **Ajustes → Cores da tela → Tema do menu**, mantenha o padrão colorido ou escolha uma cor entre 24 tons.
- Em **Veículo**, toque no Jetta ou em **Detalhes** para inspecionar motor, câmbio, rodas, freios, bateria e óleo. Toque no carro na tela de componentes para alternar o aviso da peça selecionada. A lupa amplia a região.
- Em **Veículo → Seleção**, escolha Offroad, Dados da viagem, Treino Think Blue, Estado do veículo, Monitor de desempenho ou ParkPilot. Os setores do ParkPilot alternam entre livre, amarelo e vermelho. **Limpar** reinicia todos.
- Em **Navegação → Bússola**, a vista traseira do Jetta acompanha a direção da rota simulada. O mesmo botão fecha a bússola.
- Em **Ajustes → Climatronic**, ajuste as zonas entre 17 e 26 °C. Os extremos aparecem como LOW e HIGH. Os botões de saída alternam entre frente, pés e para-brisa.

A [publicação da GHF Garage](https://www.instagram.com/p/CtcQ6qLOspN/) orientou o desenho. As vistas do Jetta preto com teto solar e interior bege são ilustrações geradas para o simulador com base no veículo do projeto. A vista transparente é esquemática. As posições das peças são aproximadas e não servem como guia de reparo. As leituras, os sensores, a rota e os alertas são simulados. A tela App-Connect demonstra a interface e não conecta um telefone por USB.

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

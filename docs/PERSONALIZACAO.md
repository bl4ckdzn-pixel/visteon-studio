# Personalização gráfica da 6RF035187C (base 5532)

Como o Visteon Studio ajuda a personalizar a interface usando o firmware 5532
**apenas como referência técnica**. Nada é instalado na central. O objetivo é um
pacote de atualização **parcial, só de recursos gráficos**, testado offline.

## O que o 5532 tem (lido do pacote real)

- Executável da interface: **`opt/hmi`** (ELF ARM, 9,8 MB). Contém a tabela de
  descriptors (24 bytes cada) que mapeia cada textura a formato, dimensão e
  orçamento de bytes.
- Recursos gráficos: **`opt/gresfiles/`** — **2649 texturas OVG** decodificadas
  pelo Studio (`*_ovg.bin`, RLE), **50 PNG**, e **3 fontes**
  (`VWThesis MQB Light.ttf`, `VWThesis MQB Regular.ttf`, `FZHT_GB18030.ttf`).
- Convenção de nome: `image_btn_<área>_<elemento>_<estado>_ovg.bin`; animações em
  quadros `..._anim_NN_ovg.bin`; botões em 9 fatias com sufixo
  `_ul/_uc/_ur/_ml/_mc/_mr/_ll/_lc/_lr`; estados `_normal/_press/_disable/_glow`.

## O atualizador aceita um pacote só de gráficos?

O formato VW_PQ é um tar plano com `config.txt`. O `config.txt` tem flags por
componente (`kernel_update`, `bootloader_update`, `vip_update`, `bt_update`,
`middleware_update`) e declara árvores `[file]:[...]`. O gerador do Studio produz
um pacote com **todas as flags em 0** e apenas `[file]:[opt/gresfiles]`, contendo
só as texturas/fontes trocadas.

**Importante (não verificado):** que o atualizador OEM da **5516** aceite um
pacote assim, pulando o gate de versão e aplicando só os gráficos sem reescrever
o resto, **não está comprovado**. É o ponto a validar em bancada, com central
doadora, antes de qualquer central real. O pacote gerado é **artefato de teste
offline**, não um instalável aprovado.

## Compatibilidade 5516 × 5532

Os descriptors (formato/dimensão/orçamento) são lidos do `opt/hmi` de cada versão.
Como o `opt/hmi` **muda entre 5516 e 5532**, uma textura do 5532 só pode ser
trocada na 5516 se o descriptor de mesmo nome tiver **mesma dimensão e formato**.
O Studio compara as duas tabelas:

```
vstudio compat <5516.tar> <5532.tar>
```

Ele classifica cada textura em: igual (trocável 1:1), mudou dimensão/formato, só
na A, só na B. **Ainda não temos o pacote 5516** para rodar essa comparação — ela
fica pronta para quando a 5516 for obtida por meio legítimo. Até lá, trocar
recursos assume risco de incompatibilidade de descriptor.

## O que é só gráfico × o que exige mexer em código

| Personalização | Classificação |
|---|---|
| Trocar ícones do menu (Rádio, Mídia, Telefone, App-Connect, Veículo, Ajustes) | **Só gráfico** — substituir os `image_btn_*_ovg.bin`, mantendo dimensão/formato |
| Ícones grandes/metalizados | **Só gráfico** — nova arte nas mesmas dimensões; sem redimensionar |
| Fundos das telas (rádio, mídia, telefone, App-Connect, veículo) | **Só gráfico** — trocar `img_*_bg_*_ovg.bin` |
| Fontes da interface | **Só gráfico** — trocar os `.ttf` em gresfiles (mesmos nomes); mudar glifos, não o layout |
| Cores do tema (as 4 bolinhas da tela) | **Depende** — se forem texturas tingidas, é gráfico; se forem cores no HMI, é **código** |
| Animações (quadros `_anim_NN`) | **Só gráfico** — trocar os quadros; **não** mudar a quantidade de quadros nem o timing |
| Transições entre telas | **Código** — lógica no `opt/hmi` |
| Telas de inicialização Clássico/Jetta/Sport | **Só gráfico** para a arte de cada opção; a **existência** do seletor é do HMI |
| **Posição/tamanho** de ícones, nova disposição do menu | **Código** — o layout é do `opt/hmi` |
| **Representação 3D do Jetta** (girável/sombreada) | **Código/asset novo** — o 5532 traz imagens estáticas do carro, não um modelo 3D; um 3D de verdade exige o HMI |
| Imagem estática do Jetta TSI preto no menu | **Só gráfico** — trocar a textura do carro pela do Jetta certo, mesma dimensão |
| Novas telas, novos botões, novas funções | **Código** — e some das funções originais; o Studio audita isso |

Regra prática: **trocar pixels dentro das mesmas dimensões/formato = gráfico.**
Mudar **o que aparece, onde, quando ou como responde = código** (no `opt/hmi`), e
substituir o `opt/hmi` **não é gráfico-only** e precisa casar com a 5516.

## Editor e simulador (já no Studio)

- Editor de temas (cores claro/escuro, fonte, raio, transição), tela de boot e
  layout de widgets — em `EditorView`/`PanelView`.
- Simulador interativo 800×480 com todas as telas e dados do veículo simulados —
  `SimulatorView`. Deixa pré-visualizar antes de gerar qualquer pacote.
- Extração e export de todas as texturas para PNG: `vstudio extract <tar> <pasta> --png`.

## Gerador experimental de pacote gráfico-only

`StudioCore/GraphicsPackage.swift` + CLI:

```
vstudio gen-graphics <base.tar> <pasta-saida> [nomeDescriptor=imagem.png ...]
```

- Reencoda cada PNG para o **formato e dimensão originais** do descriptor e
  **recusa** antes de gerar se não couber no orçamento ou se a dimensão diferir.
- Só escreve sob `opt/gresfiles/`. **Recusa** qualquer arquivo crítico
  (`kernelImage`, `u-boot.bin`, `vipImage.bin`, `opt/stdplus.ini`, `script/`,
  `bt_ac_firm/`) e caminhos com `..`.
- Não inclui `opt/stdplus.ini`: a **versão do sistema não muda**.
- Gera `manifest.json` + `SHA256SUMS.txt` (integridade conferível com
  `shasum -a 256 -c`).
- Sem pares, reempacota algumas texturas do próprio base (identidade) para teste.

Verificado offline contra o pacote **real 5532**: gerou um tar com só `config.txt`
+ `opt/gresfiles/*`, todas as flags de componente em 0, integridade conferida.

## Galeria: exportar todos os recursos do 5532 em PNG

```
vstudio export-gallery <5532.tar> <pasta>
```

Exporta **2649 texturas OVG → PNG** + **58 PNG/fontes crus**, organizados por
categoria, com `index.json` (nome, categoria, origem, dimensão, formato, se é arte
de carro) e `galeria.md`. Contagem real do 5532:

| Categoria | Pasta | Qtde |
|---|---|---|
| Menu principal | 01-menu-principal | 20 |
| Rádio | 02-radio | 59 |
| Mídia | 03-midia | 162 |
| Telefone | 04-telefone | 223 |
| App-Connect | 05-appconnect | 139 |
| Veículo | 06-veiculo | 1218 |
| Configurações | 07-configuracoes | 259 |
| Inicialização | 08-inicializacao | Startscreen_* |
| Animações | 09-animacoes | 116 |
| Ícones | 10-icones | 89 |
| Fontes | 11-fontes | VWThesis Light/Regular, FZHT |
| Outros | 99-outros | 366 |

## Real (do firmware) × simulado (design do Studio)

- **REAL (sai do 5532):** todas as texturas OVG, os PNG `Startscreen_*`
  (telas de inicialização: Normal, GTI, R, GTD, GTE, Alltrack, R_Line, Beats,
  Dynaudio, Blue_Motion, E_Golf, Family, Twin_Drive), os `image_*_pureair_car`
  (carro da animação de climatização) e as 3 fontes. A troca pela arte do **Jetta
  TSI preto** é feita nesses arquivos, mantendo dimensão/formato.
- **NÃO está no pacote:** o **logo de boot**/animação de ligar fica no **mtd5**
  (partição de logotipo, 800×480), que o pacote de atualização não traz. Para
  trocá-lo é preciso dump da NAND — não é gráfico-only por pendrive.
- **SIMULADO (design do Studio, não é firmware):** os presets de tema
  (`ThemePreset`: Grafite premium, Azul, Vermelho, Branco, Laranja — mudam só as
  cores do projeto), o seletor de cores, o layout do editor e qualquer render 3D.
  O **3D girável do Jetta** NÃO existe no 5532 (o firmware traz imagens estáticas)
  e não foi fabricado; seria código novo no `opt/hmi`.

## Antes de qualquer instalação física

Nada é gravado nesta etapa, e o Studio **não tem gravador** (`RecoveryPlan.writerAvailable == false`).
Antes de autorizar qualquer gravação é obrigatório cumprir o `RecoveryPlan`
(em `Compatibility.swift`):

1. Ler a identidade completa da central (PACK_TYPE, CANSPEED, HW, versões).
2. Obter a **5516 exata** da central, por meio legítimo.
3. Copiar a **NAND inteira** (inclui bootloader, codificação, logotipo).
4. Ler duas vezes e comparar os hashes.
5. Copiar firmware e DataFlash do **VIP**.
6. Montar bancada com fonte e console serial.
7. Restaurar com sucesso uma **central doadora idêntica** (ensaio).

Só com os 7 passos cumpridos (`RecoveryPlan.isValidated`) e a aceitação do pacote
gráfico comprovada em doadora é que uma instalação real poderia ser cogitada.

## Avisos

- O pacote gerado é **experimental**, para **teste offline**. Não instalar.
- Não substituir `opt/hmi` sem confirmar compatibilidade com a 5516.
- Não alterar versão, kernel, bootloader, VIP, Bluetooth, CarPlay ou codificações.
- Preservar as funções originais: o `audit()` do projeto reprova qualquer design
  que perca Rádio, Mídia, Telefone, App-Connect, Veículo, Som ou Ajustes.

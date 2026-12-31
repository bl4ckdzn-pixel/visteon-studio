# Design — visual b8 no companion (para aprovação)

Status: **proposta, nada construído.** Este doc existe pra você escolher o caminho
antes de eu codar o visual completo.

## Intenção e porquê

Você quer a estética premium da MIB2 do Passat B8 (ícones grandes, acabamento
metálico, fundo grafite, cores personalizáveis) na multimídia, **preservando as
funções originais** e sem brickar. O companion de hoje (`surface23`, binário
`jetta23-vmf`) já renderiza com as MESMAS primitivas e arte b8 (`dp*`,
`arm.raw`), mas tem só 7 vistas próprias + popups (clima, áudio). O dashboard b8
completo (78 páginas, `tools/b8/Dashboard.h`) existe, mas o binário standalone
(`jetta23`) **substitui o HMI e brica** (dropa `opt/hmi`). O desafio é o visual
b8 num app que **coexiste** (aditivo, read-only).

## Metas / não-metas

Metas: identidade b8 consistente (ícones, metálico, grafite); menu de cores da
interface; página de clima cheia; tela de modo de condução (só visual); vistas de
veículo/consumo com dados confirmados. Preservar rádio/mídia/telefone OEM.

Não-metas: substituir o HMI; recriar rádio/mídia/telefone (são apps OEM, o
companion não os toca); escrever no barramento; qualquer coisa que brique.

## Restrições (fixas do projeto)

Coexistência aditiva; read-only; nada gravado na central; sem pacote instalável
até backup+recuperação validados; não apresentar dado simulado como real; só
dados cuja disponibilidade foi confirmada (ou confirmável pelo `klima-probe`).

## Abordagens

**A. Shim b8surface23 completo.** Reimplementar `ui23_start/draw/touch` por cima
do `Dashboard.h` (`bShow/bDraw/bTouch`), apresentar via `link23`, novo binário
`jetta23-vmf-b8`. Traz as 78 páginas. **Contra:** duplica toda a plumbing de
grant/VMF/coexistência do `surface23`; maioria das 78 páginas (rádio/mídia/
telefone) são apps OEM que o companion não deve exibir; esforço alto, risco de
divergir do `surface23` já testado.

**B. Reskin das vistas do companion.** Manter as 7 vistas + popups do `surface23`
e refinar o estilo pra bater com o b8 (já usam `dp*`). **Contra:** não traz as
páginas novas (clima cheio, menu de cores) — é polimento, não expansão.

**C. Híbrido (recomendado).** Manter a arquitetura do `surface23` (coexiste,
testada) e ADICIONAR como novas vistas só as páginas b8 que fazem sentido num
overlay aditivo: página de clima cheia, **menu de cores da interface**
(`colors17`/`VisualOptions` do b8), tela de modo de condução (só visual), vista
de veículo/consumo. Reaproveita `Dashboard.h`/`DiscoverBase.h` por página, não o
binário inteiro. **A favor:** aditivo, sem brick, sem duplicar plumbing, entrega o
que você pediu (cores, clima, modo) sem mexer em rádio/mídia/telefone OEM.
**Contra:** não são "as 78 páginas"; é o subconjunto que um overlay pode mostrar
honestamente.

## Recomendação

**C.** O companion já é b8 no estilo; o valor está nas páginas novas (cores,
clima cheio, modo), não em clonar 78 telas das quais a maioria duplica apps OEM
que o app aditivo não controla. A é o único jeito de ter as 78, mas custa o dobro
e esbarra em funções que não são do companion.

## O que fica pro builder (se você aprovar C)

- Reaproveitar `tools/b8/DiscoverBase.h` + `VisualOptions.h` pro menu de cores
  dentro de uma nova vista do `surface23` (acento → `dpAccent`, já existe).
- Página de clima cheia alimentada pela ponte BAP (`bap_popup23`, já no
  `surface23`) + `klima-probe` pra calibrar banco/AC/ventilador.
- Vista de modo de condução: só UI (botões sem função), trivial.
- Vista de veículo/consumo: `MFA`/`OIL`/trip de `live.h` (já decodificados).
- Sem novo binário; estender o `surface23` existente, aditivo.

## Decisão que preciso de você

Qual abordagem: **C** (híbrido, recomendado), **A** (shim completo das 78, custo
alto) ou **B** (só reskin)? Depois disso escrevo o plano e começo.

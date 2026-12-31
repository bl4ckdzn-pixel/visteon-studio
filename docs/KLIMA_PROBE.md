# klima-probe — sonda read-only de clima/banco na central

Ferramenta para **descobrir, sem CAN tool**, se o seu Jetta publica os sinais de
climatização e aquecimento de banco no barramento que a RCD330 enxerga. Ela só
**lê** o VMF (uma assinatura comum, os mesmos grupos do companion). **Não escreve
nada no barramento, não pede camada de vídeo, não toca na central além de abrir
uma conexão de leitura.** Fonte: `tools/jetta_live/klima_probe23.c`.

## O que ela responde

A `main.c` do companion já decodifica o clima BAP que chega em **VMF 112/1**
(`observe_climate23` em `live.h`): temperatura esq/dir, fluxo, master, sync e os
quatro seletores de banco (`BAP_SEAT_4F..52`). O que ninguém sabe ainda é se o
**seu** carro realmente manda esses dados. A sonda loga, em tempo real, quais
campos aparecem quando você mexe nos botões físicos do ar e do banco.

- Acendeu `[+] CHEGOU clima: temp esq ...` ao girar o ar → o sinal existe e dá
  pra exibir.
- Nunca acende → o carro não publica isso no VMF da RCD330; nenhuma mudança de
  software na unidade exibe o que não chega.

## Build (no Mac deste projeto)

```bash
VST_UI23_LAB="$PWD/emulator/b8-lab/ui23" \
VST_5532_STAGE="$PWD/emulator/rcd330-fw/build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799/stage" \
sh tools/jetta_live/build_probe23.sh out/klima-probe
```

Gera um ELF ARM32 (`arm-linux-gnueabi`, soft-float, cortex-a9), igual ao
companion. Verificado: compila nativo limpo e cross-compila pra ARM.

## Rodar na central (read-only)

1. Faça backup íntegro da central e tenha a recuperação validada antes de copiar
   qualquer binário — regra fixa do projeto.
2. Copie `out/klima-probe` para a unidade (ex. `/opt/vstudio/klima-probe`), via o
   mesmo caminho que você já usa pro companion.
3. Rode alongside os serviços de fábrica (ela não os substitui):
   ```sh
   /opt/vstudio/klima-probe 2>/mnt/sd/klima.log
   ```
4. Com o carro ligado, **mexa nos botões**: ar on/off, temperatura, ventilador,
   desembaçador, aquecimento de banco esq/dir.
5. Leia `klima.log`. Cada `[+] CHEGOU` é um sinal que a central recebe. No fim de
   cada ciclo ela imprime o histograma de grupos VMF vistos e a lista de campos
   de clima/banco/consumo/óleo que apareceram (ou `NENHUM`).

## Interpretar

| Log | Significado |
|-----|-------------|
| `[+] CHEGOU clima: temp esq/dir` | Temperatura do ar chega → exibível |
| `[+] CHEGOU banco 4F/50/51/52` | Estado do aquecimento de banco chega → exibível |
| `[+] CHEGOU consumo/oleo` | Dados do computador de bordo chegam |
| `NENHUM ...` ao desconectar | O carro não manda esses no VMF; não há o que exibir |

Nenhum dado desta sonda sai da central. É só diagnóstico local.

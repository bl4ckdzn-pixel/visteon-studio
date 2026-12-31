# Porte do visual b8 completo para o companion (com dados)

Objetivo (Gabriel, dez/2026): ter o visual b8 completo (dashboard arm23-display +
menu de cor) rodando NA central real, coexistindo com os serviços (hmi, vmf,
pwr_agent), com clima, aquecimento de bancos, App-Connect, consumo, abastecimento
e modos de condução funcionando. O que não vier do VMF PQ, adaptar de MQB.

## Arquitetura (única rota limpa)

Reusar toda a plumbing do companion (decode VMF `live.h`, grant/present `link23.h`,
host `ui23_*`) e trocar o produtor de RGB:

- `b8surface23.c` (novo): implementa `ui23_start/ui23_draw/ui23_receive/ui23_touch`
  por cima do `Dashboard.h` (`bShow/bDraw/bTouch`), entregando o `fb` 800x480 do
  Dashboard ao callback `present()` do host. Substitui `surface23.c` no link do
  companion. Binário novo `jetta23-vmf-b8`, aditivo, NAO toca no hmi (não dropa
  `opt/hmi`, ao contrário do `jetta23` standalone, que brica).
- Interface já confirmada: `struct ui23_host.present(ctx,serial,const uint8_t*rgb,
  until_ms)` recebe RGB 800x480; `ui23_link_open/ui23_link_frame` liga ao grant OEM.

## Escopo travado (Gabriel, dez/2026): só MOSTRAR, não controlar

AC do carro é **manual (por botão)**. Gabriel quer apenas **exibir** o estado na
multimídia (AC ligado/desligado, aquecimento de banco ligado/desligado) — leitura
pura, nada de controlar. Isso é o modelo read-only nativo do companion
(`link23`/`vmf23`/`host_vmf23`: "No VMF writes"). **Não precisa escrever no
barramento**, logo sem risco de bus e **sem o adaptador MQB** antes planejado: o
`live.h` já decodifica clima e banco no caminho PQ nativo.

Modo de condução: **só a tela com botões, sem funcionar** (UI pura).
Monitor de desempenho: **funcionar** (speed/rpm/temp/óleo, já reais).

### Caveat honesto — AC manual pode não emitir sinal
Um AC manual geralmente liga o compressor direto, **sem colocar mensagem digital
no barramento**. Se for o caso, não há o que mostrar: o sinal não existe (limite
físico, não de software). O decode existe (`BAP_TEMP`, `BAP_FLOW`, `BAP_SEAT`), mas
só acende se o carro do Gabriel **emitir** esses BAP ao apertar o botão. Para carro
manual isso é incerto e ele não captura o barramento. Forma de descobrir: o próprio
companion read-only **loga** se esses sinais chegam na central dele — confirmável só
rodando na unidade (após backup+recuperação). Se não chegam, fica "—", sem conserto.

### Viabilidade do porte (spike dez/2026)
`live.h` compila limpo como TU isolado. `Dashboard.h` compila (provado por
`preview23.c` = `preview.c` + `Dashboard.h`). TUs separados → sem colisão de static.
Porte = integração de build (shim `b8surface23` + glue live.h→Dashboard), sem
conflito fundamental.

## Dois caminhos de clima (achado dez/2026) — importante

O companion tem DUAS representações de clima, e elas não são a mesma coisa:

1. **`klima33` (CAN `0x6db`, Klima1 DF 3.3) + `climate23.h`** — o popup rico
   "Climatização" estilo b8 (cabine, A/C, ventilador, desembaçador, temp L/R,
   bancos). Decodificador real, testado (`test_klima33.c`, `test_climate23.c`,
   fixture `fixtures/pq33_rx.crtd`). **PROVADO renderizando nativo**:
   `tools/jetta_live/render_climate23_demo.c` replaya a captura real + um flip de
   A/C e gera o popup. **MAS: nenhum código fora de teste chama `ui23_klima33_rx`.**
   O `main.c` não liga uma fonte viva de `0x6db` — hoje esse popup só é alimentado
   em teste/demo. Para usá-lo no carro seria preciso uma fonte de `0x6db`.

2. **BAP via VMF grupo 198 (`climate_candidates23`, `live.h`)** — este É o caminho
   vivo: `main.c:312` lê `climate_candidates23(&s,now)` dos sinais
   `BAP_TEMP_L100/R100`, `BAP_FLOW_L/R`, `BAP_MASTER`, `BAP_SYNC`, `BAP_SEAT_4F..52`
   (seletores 0x3b/0x3c/0x4f-0x52, grupo 198), e o grupo 198 está subscrito
   (`vmf23.h` `vmf23_subscribe`). Se o carro publicar esses no grupo 198, o
   companion os tem decodificados hoje.

**Incógnita de hardware:** não sabemos, sem olhar o barramento da RCD330, se o
Jetta publica clima/banco no grupo 198 do VMF (nem se o `0x6db` chega). Por isso o
logger read-only `tools/jetta_live/klima_probe23.c` (build ARM:
`build_probe23.sh`): roda na unidade, subscreve o VMF, e loga quais campos de
clima/banco/consumo/óleo realmente aparecem quando o dono mexe nos botões. Se
nenhum acende, o sinal não chega ao rádio e nenhuma mudança de software na unidade
o exibe.

## Dados — classificação

Sinais PQ JA decodificados pelo companion (`live.h`), populam direto:
velocidade, rpm, temp motor, bateria (volts100), portas (5), freio de mão, luzes,
noturno, ré, volante, OPS/ParkPilot (1-8), volume/mute, relógio, rádio (grupo 111).

App-Connect: já funciona (connect_mgr/carplayd/iap2d vivos no bench).

Sinais pedidos que vêm como MQB BAP (modelados em
`emulator/rcd330-fw/tools/tests/test_mqb_bap_engine.c`), CAN `0x17330000|lsg<<8`:
- Clima + aquecedor de banco: LSG 0x03 (ex. 0x03:0x14 Aux Heat), via
  `mqb_bap_set_climate(temp_l,temp_r,fan,bits,...)`.
- Consumo / autonomia / trip: LSG 0x0F (`mqb_bap_set_range`, trip Since Start 0x18,
  StartResult 0x0F:0x11).
- Temperatura externa: LSG 0x0F:0x20 (0.1 C/F), unidade LSG 0x13:0x11.
- Modos de condução: FPA / Fahrprofil (FSG_Setup).
- Abastecimento: derivado do trip/consumo (evento de refuel zera "desde o
  abastecimento").

## Limite honesto (não presumir)

O VIP PQ do emulador (platform=1) REJEITA esses BAP MQB (`ERR MQB_ONLY`;
`test_mqb_car_bap.py`). Logo:
- Offline: testável injetando a engine BAP MQB direto / platform=2 -> páginas b8
  populadas com dado DECODIFICADO (não sintético). Prova o decoder + o porte.
- No carro real: essas páginas só populam SE o barramento do Jetta PQ do Gabriel
  enviar esses BAP. Isso é DESCONHECIDO sem uma captura VMF/CAN da própria central
  (clima ligado, dirigindo). Algumas versões PQ têm; a dele precisa ser confirmada
  por captura. Sem a captura, não afirmar que popula no carro — mostrar placeholder,
  nunca número simulado como real.

## "Adaptar MQB->PQ"

O decoder BAP escuta os grupos onde quer que cheguem no stream VMF/CAN. Em MQB
chegam nos LSG acima; se o PQ do Gabriel mandar em grupo/encoding diferente, a
captura real revela o mapeamento e o decoder ganha uma tabela de tradução
PQ->b8. Construção e validação são offline; a confirmação final depende da captura.

## Passos

1. `b8surface23.c` (shim ui23_* sobre Dashboard.h) + build do `jetta23-vmf-b8`.
2. Decoder BAP (reusa a engine MQB) -> estado do Dashboard.
3. Mapear sinais PQ do `live.h` -> Dashboard.
4. Validar em QEMU (injetando clima/consumo/modos via engine BAP) -> páginas
   populadas com dado decodificado.
5. Captura VMF/CAN da central real -> tabela de tradução PQ->b8 p/ o que divergir.
6. (Depois, e só com backup+recuperação validados) empacotar e instalar.

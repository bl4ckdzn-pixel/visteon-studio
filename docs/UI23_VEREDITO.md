# UI23 — veredito: o que falta para sair de QEMU-only e virar instalável

Avaliação técnica da interface UI23 (programa `jetta23`, estética Passat B8) para a central
Visteon MIB2 STD+ PQ, PN 6RF035187C, HW 557, firmware **5516**. Base disponível localmente:
**5532**. Tudo offline/emulador; nada é gravado na central nesta etapa.

## 1. O que a UI23 é hoje

- **Mockup visual standalone.** O fonte declara, na primeira linha
  (`tools/guest_vehicle/jetta_qemu.c:1`): *"UI21 standalone QEMU display. No dependency on
  the radio process."* O `jetta23` desenha a partir de assets `.raw` locais
  (`b8.raw`/`arm.raw`, `font.raw`, `media5532.raw`, `volume5532.raw`), lendo apenas
  `/dev/fb0` (framebuffer), `/dev/event1` (toque, via `/etc/pointercal`) e `/dev/console`.
- **Não fala com a pilha real.** Nada de VMF-IPC, tuner, Bluetooth, CAN, CarPlay/Android
  Auto ou `pwr_agent`. É uma tela, não um head unit funcional.
- **QEMU-only por construção.** O tar se chama `...-QEMU-APENAS.tar`; o `verify_jetta_5532.py`
  marca `vehicle_installable=False`; o `build_jetta_display.py` recusa qualquer base que não
  seja `5532-redesign-QEMU-APENAS.tar`.
- **Comprovado rodando** (dez/2026): bootou no QEMU e renderizou a home Passat B8 (8 tiles
  Rádio/Mídia/Car-Net/App-Connect/Telefone/Veículo/Navegação/Trânsito, 800×480); log
  `JETTA23: first frame / touch ready`.

## 2. Por que NÃO é instalável como está

- O bench **substitui o hmi**: o `opt/launch.sh` da UI23 é só `mdev` + touchscreen +
  `exec /opt/vstudio/jetta23`. **Não sobe `./vmf` nem `./pwr_agent`** (a base stock sobe os
  dois; o hmi/carplay já vêm comentados na base QEMU). Os binários da pilha
  (`opt/carplayd`, `libCarPlayAudio.so`, `pwr_agent.conf`) ficam no tar, mas ninguém os
  inicia.
- Instalar isso no carro daria: **tela bonita e morta** — sem rádio, mídia, telefone,
  CarPlay/AA — e, sem `pwr_agent` alimentando o keepalive, o VIP não recebe o status do AP
  → risco de **reboot loop / estado protetivo** da unidade.
- Viola as restrições do projeto: *preservar funções originais*, *o app nunca gera pacote
  instalável até compatibilidade e recuperação validadas*, *manter a instalação física
  desabilitada*.

**Conclusão:** a UI23, como substituta do hmi, é um protótipo visual — não um caminho de
instalação.

## 3. Caminhos para "instalável" — classificados

### A. Reskin do hmi (tema/recursos) — **Adaptação tecnicamente viável** (recomendado)
Manter o hmi real (e `vmf`/`pwr_agent`/todas as funções) e injetar o visual da UI23 como
texturas/recursos do hmi em `opt/gresfiles`. Todas as funções originais seguem vivas.
- Limite: fica preso à estrutura/telas do hmi; não é o layout 100% livre do `jetta23`.
- Falta: mapear o formato dos recursos gráficos do hmi **5516**, trocar só texturas,
  verificar hash antes/depois, backup + recuperação validada.

### B. Overlay (modelo Homebrew Launcher) — **Adaptação tecnicamente viável** (complementar)
Rodar partes da UI23 como app/overlay por cima do hmi stock (como o `hb_launcher`), sem
substituir. Ótimo para telas próprias (central de personalização, temas, seletor de
boot/cores), não para virar a home principal.
- Falta: portar o render do `jetta23` para o contrato `hb_ui.h`/app loader; comprovar o tap
  na 5516 (ver `docs/HOMEBREW_LAUNCHER.md`).

### C. Substituição total do hmi — **Incompatível / irreal**
Para a UI23 ser a interface principal mantendo as funções, o `jetta23` teria que
reimplementar toda a pilha: VMF-IPC, keepalive do `pwr_agent`, tuner, BT, CAN, CarPlay/AA.
É reescrever o hmi da Visteon. Fora de escopo e bricka funções.

## 4. O que falta, em qualquer caminho, antes de QUALQUER gravação

1. **Firmware 5516 real** — só temos a 5532 localmente. Não presumir que algo da 5532
   funciona na 5516.
2. **Recuperação validada** — backup completo + procedimento de recuperação testado antes
   de gravar.
3. **Verificação de hash** dos binários/recursos específicos da 5516.
4. **Compatibilidade comprovada no emulador com a 5516**: plataforma PQ, formato dos
   recursos gráficos, pontos de injeção.
5. **`pwr_agent` preservado** — nunca iniciar um boot no hardware sem ele.
6. O Visteon Studio **continua sem gerar pacote instalável** e com **instalação física
   desabilitada** até tudo acima.

## 5. Recomendação

Caminho **A (reskin do hmi)** é o único que preserva funções e pode um dia instalar;
caminho **B (overlay)** complementa com telas próprias. Caminho **C** descartado. Próximo
passo técnico sugerido: mapear o formato dos recursos gráficos do hmi (começando na 5532,
no emulador) e montar um reskin de teste que mantenha `vmf`+`pwr_agent` rodando.

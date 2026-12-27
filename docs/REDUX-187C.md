# Redux / Executivo B8: relatório do laboratório 187C
Data: 27/12/2026. Referência local analisada: 6RF035187C SW5532, **não** SW5516 instalada no veículo.
Upstream: DinTonic/rcd330-noname-redux @ abb0f9c8295afcfa1ef60a131019335d27820b1d, projetado para Noname 6RD035187B SW5614.
## Resultados reproduzíveis
- HMI 5532: SHA-256 44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2.
- Locator upstream: 21 falhas iniciais. Locator de laboratório adaptado: 262 valores localizados, 69 + 1232 guardas, 111 buscas únicas, sem falha; pin candidato em emulator/redux-lab/locator-5532/locator.pin.
- A geração do patch nativo continua bloqueada: quatro ramos MirrorLink diferentes, apenas 88 bytes livres no segmento HMI, 320 problemas no mapeamento do modelo (incluindo 243 kind 8). Não desativei as guardas de segurança nem instalei código HMI.
- Wrapper ARM experimental: preservei os 12 símbolos exportados pela biblioteca 5532; testados dlopen e dlsym dos 12 e CarPlayDeviceGetType (1 tanto no original como no adaptado). Corrigido layout ELF .rel.plt adjacente a .rel.dyn para o loader antigo. Autenticação do iPhone preservada; otimizações opcionais desabilitadas no laboratório. 75 verificações sintéticas, zero falhas. Log: redux-lab/carplay-abi-guards.log.
- Serviço Rust: compilação ARMv7 musl com LLVM lld, sem codecs de produção. Teste de tempo ajustado para libc::time_t. Na primeira execução 275 aprovados, 15 falhas e 4 ignorados. Corrigido ambiente de teste (13 falhas por /dev/random e /dev/urandom ausentes; uma pelo caminho da árvore fonte).
- Repetição completa no QEMU/5532: **289 aprovados, 1 falha, 4 ignorados**, 294 testes. Não se trata de 294 testes ponta a ponta. Falha na primeira rodada, corrigida no teste com inicialização adiada abaixo — prioridade de tráfego IPv6; IPv4 funciona. CONFIG_IPV6=y e a configuração embutida do kernel 5532 é byte a byte igual à config-radio-5614 do Redux, mas o QEMU não expõe /proc/net/if_inet6 nem /proc/sys/net/ipv6; ipv6.disable=0 não resolveu. Logs: redux-lab/wcpd-test-5532.log e redux-lab/wcpd-ipv6-5532.log.
- Studio: tema original Executivo B8, inspirado em centrais executivas, grade de ícones grandes, grafite/azul configurável; preserva ações e IDs do perfil de simulador. É prévia interativa, **não tema HMI instalado**. 27 testes Swift aprovados (incluindo geometria e navegação do layout).
## Impedimentos para entrega final
1. USB Wi-Fi + Bluetooth RTL8821CU, compatível com o Redux (exemplo VID:PID 0bda:c820), necessário para ensaio de rádio/driver. Nenhum detectado na consulta USB do Mac. O Bluetooth interno não confirma Wi-Fi.
2. O QEMU não dispõe do chip de autenticação Apple nem de uma conexão CarPlay real com iPhone (ver docs/testing.md do Redux). Requer bancada, iPhone e hardware compatível; não substituir autenticação.
3. Falta validar driver, codecs, estabilidade de áudio/vídeo, microfone, reconexão/cabo, suspensão e desempenho em hardware. O IPv6 foi validado no QEMU. O suporte na central física continua pendente.
4. Menus Redux nativos e adoção completa do tema não testados; o patch 5614 não é binariamente compatível com 5532.
5. Firmware 5516 original, compatibilidade de recursos, backup NAND e restauração em doadora permanecem pendentes. Nenhum pacote instalável nem gravação no carro. Não confundir os testes de laboratório com aprovação.
## Arquivos
Artefatos técnicos locais em emulator/redux-lab (ignored pelo Git para preservar os binários e firmware do usuário). Código do Studio em Sources, testes em Tests; logs em docs/redux-lab. O app atualizado fica em dist/Visteon Studio.app; somente desenvolvimento/teste.

## Correção do teste IPv6 no QEMU 5532

A suíte isolada iniciava o binário de testes diretamente, antes dos drivers adiados. No laboratório, os dois parâmetros de desativação de IPv6 estavam em zero mas o kernel ainda não tinha registrado a família 10. A partida normal do QEMU registrava a família 10.

Na imagem temporária do ensaio, o inicializador agora conclui a etapa de drivers pendentes e aguarda a disponibilidade da pilha antes de executar o binário sem alterações. A presença da interface de loopback IPv6 e a verificação real de prioridade foram confirmadas. A execução registrada em `emulator/redux-lab/net-deferred-qemu.log` teve **290 aprovados, 0 falhas, 4 ignorados**. Os ignorados são capture_cost, real_loop, real_socket e quickack_measure.

Para reproduzir no Mac com o cache atual, execute `python3 emulator/redux-lab/run-wcpd.py`. A saída fica em `emulator/redux-lab/wcpd-network-final.log`. O programa verifica o resultado e falha se faltar a confirmação do teste IPv6. O sistema original e o arquivo de firmware permanecem intactos. A suíte não valida o emparelhamento com iPhone, autenticação, vídeo, áudio ou reconexão por rádio sem fio.

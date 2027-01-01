# Clima no módulo CAN da 5532

O módulo CAN (VIP, RH850) da 5532 PQ descarta as mensagens do Climatronic. Esta ferramenta cria uma cópia do `vipImage.bin` que as entrega ao Linux. Ela só grava um arquivo no computador.

**Estado: testado apenas no QEMU. Está no pacote [UI23 5548](../ui23_pacote/README.md) e nunca foi gravado em central.** O pacote UI23_REMOVER e a 5532 original levam o módulo de fábrica.

## O que muda

| Local | Alteração |
|---|---|
| 0x29806 (4 bytes) | No fim da busca sem resultado, o código novo verifica cinco identificadores |
| 0x2F234 (4 bytes) | A etapa periódica de telemetria chama o código novo depois da original |
| 0x68000 (342 bytes) | Código novo, em área zerada do aplicativo |
| 0xFFFFC (4 bytes) | Versão 7.5.0.4, no lugar de 7.5.0.3 |
| 0xFFFE0 (1 byte) | Soma da versão, exigida pelo carregador |
| 0x100004 (8 bytes) | Somas do aplicativo e do arquivo |

O carregador, a lista de recepção, o código antifurto, a energia e as rotinas de transmissão ficam iguais ao original. `test_patch_vip.py` confere isso byte a byte. O código novo não transmite nada ao carro.

O filtro de hardware já aceita 0x200 a 0x7FF (regras em 0x5A4FA). Só a busca por software, em 0x5A274, rejeitava estas mensagens:

| Número | Identificador | Conteúdo |
|---:|---|---|
| 0 | 0x3E1 mClima_1 | Tecla A/C, vidro traseiro, carga do ventilador |
| 1 | 0x3E3 mClima_2 | Aquecimento dos bancos |
| 2 | 0x5E1 mClima_3 | Recirculação, desembaçador, saídas de ar, AUTO |
| 3 | 0x5E3 mClima_4 | Repassada, ainda sem uso na tela |
| 4 | 0x6DB BAP_Clima | Propriedades do Climatronic, inclusive a mudança de temperatura |

A interrupção do CAN coloca cada quadro em uma fila de 16 posições na RAM (0xFEE07000, zerada na partida e sem referência no original). A etapa periódica envia no máximo um por vez, e só quando o Linux está pronto para a telemetria original. Com a fila cheia, o quadro novo é descartado.

O Linux recebe VMF 198/0 com 11 bytes: `43`, número, comprimento e oito dados. O `exlap` original trata apenas os tipos 0, 1 e 2 e descarta os demais.

## Partida e gravação

Tudo abaixo foi lido no `vipImage.bin` da 5532 LS e no `/opt/sysupdate` de fábrica.

**Partida.** O chip tem dois programas residentes: o gerenciador de partida (0x0 a 0x7FFF) e o carregador (0x8000 a 0xFFFF). Os dois só iniciam o aplicativo quando a versão em 0xFFFFC não é zero nem apagada e a soma dos seus quatro bytes, em 8 bits, é igual ao byte 0xFFFE0. Na 5532, 7+5+0+3 = 15. Aqui, 7+5+0+4 = 16. Uma versão trocada sem corrigir esse byte deixaria o módulo parado no carregador.

**Por que mudar a versão.** O atualizador compara a versão do pacote com a que o módulo informa e só grava se forem diferentes. Com 7.5.0.4, a UI23 é gravada sobre a 5532, e a 5532 ou o UI23_REMOVER são gravados sobre a UI23.

**Ordem de gravação.** O carregador apaga os 30 blocos de 32 KiB de 0x10000 a 0xFFFFF, começando pelo último, que guarda a versão. Depois grava 1920 páginas de 512 bytes em ordem crescente. A versão é a última coisa a ser escrita. Por isso uma queda de energia deixa o módulo no carregador, à espera, e não num aplicativo pela metade. O gerenciador de partida e o carregador nunca são apagados nem escritos neste caminho.

O limite 0xEFFFF visto no carregador é um deslocamento a partir de 0x10000. O endereço final é 0xFFFFF, e a versão entra na gravação. A nota do `noname-mods` que lê esse número como endereço absoluto não vale para este arquivo.

**Conferência.** No fim, o carregador compara a soma do que recebeu com a soma enviada e responde erro 9 ou 10 se diferirem. A partida não confere essa soma: só a versão e o byte 0xFFFE0. Não desligue a central se o atualizador mostrar erro. Repita a gravação com o mesmo pendrive.

## Uso

```bash
python3 patch_vip.py vipImage.bin vipImage-clima.bin
python3 -B test_patch_vip.py vipImage.bin
VST_TEST_VIP23=1 sh ../jetta_live/check_surface23.sh

# Gravação pelo atualizador e pelo carregador de fábrica, no QEMU. Rode um ensaio por vez.
python3 -B ensaio_atualizacao.py STAGE TRABALHO --installed vipImage.bin --package vipImage-clima.bin \
    --package-version 7.5.0.4 --flag FLAG_UPDATE_VIP
# --cut 300 corta a gravação no meio; --no-mark parte do módulo já parado no carregador.
```

A ferramenta recusa qualquer arquivo que não seja o da 5532 LS (`a54a6bba…`).

## Resultado no QEMU

Gravação, com o atualizador e o carregador de fábrica:

| Ensaio | Resultado |
|---|---|
| Módulo de fábrica para o adaptado | 1920 páginas, área igual ao pacote, módulo responde "concluído" |
| Corte depois de 300 páginas | Carregador intacto, aplicativo sem versão válida |
| Retomada a partir do corte, com o mesmo pacote | 1920 páginas, área igual ao pacote |
| Adaptado de volta para o de fábrica | 1920 páginas, área igual ao original |

Em todos, o carregador ficou igual byte a byte. Ensaios simultâneos, com o computador sem memória livre, pararam no meio: o enlace simulado entre os dois processadores deixou de responder, e o resultado não ficou igual ao pacote. Repetidos um a um, completaram na primeira tentativa. O reinício final do módulo não é simulado.

Funcionamento:

* Quadros do clima: 40 de 40, em ordem e sem alteração.
* ParkPilot: os 16 conjuntos dianteiros e os 22 traseiros da gravação do Passat B7 chegaram iguais à UI23 e ao HMI.
* Computador de bordo, óleo e sensores 4+4: mesmo resultado do módulo original.
* Partida: em alguns ensaios o HMI não conclui o aviso de central acordada (`wakeState=2`). Na série alternada de 20 pares ocorreu 3 vezes com cada módulo. Somando os ensaios daquela fase, foram 7 de 34 com o adaptado e 3 de 34 com o original. Com a versão final, 7.5.0.4, e prazos maiores, uma nova série alternada de 5 pares teve 1 falha com cada módulo. Com os prazos normais e o computador lento, os dois módulos falharam em todas as 4 tentativas de cada um, por falta de tempo. A amostra não exclui uma diferença pequena.

## O que falta confirmar

* **Mensagens do Jetta.** As posições dos bits vêm de uma base pública da rede de entretenimento PQ e de uma gravação de um Passat B7. Falta saber quais delas o gateway deste Jetta entrega ao rádio.
* **Temperatura escolhida.** O código do barramento chega, mas a escala não tem fonte. A tela mostra `-- °C`, e o código bruto aparece no Diagnóstico.
* **Hardware.** O QEMU não reproduz tempos, consumo em repouso nem o despertar da rede.
* **Gravação real.** O QEMU não tem o controlador da memória do chip, o pino de sinal da placa nem o reinício por software. O ensaio troca essas três partes pelo depurador. Os demais programas são os de fábrica, sem alteração.
* **Recuperação.** Retomar depois de um corte funcionou no ensaio. Em central real, nunca foi testado. Como este módulo controla a energia, uma falha pode impedir a atualização por USB e exigir bancada.

## Se a gravação for interrompida

Termine com o **mesmo pacote** e o mesmo pendrive. O atualizador guarda que o módulo ficou pendente. A central só registra a versão nova no fim, então ela ainda tem 7.5.0.3 anotado. Um pacote com essa mesma versão (a 5532 ou o UI23_REMOVER) seria considerado igual ao instalado e o módulo ficaria sem aplicativo. Depois de completar, qualquer um dos dois devolve o módulo de fábrica.

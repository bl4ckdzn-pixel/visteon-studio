# Ponte do Jetta para a UI23

Um ESP32-S3 escuta o CAN de tração do Jetta e entrega turbo, torque, potência, avisos e climatização à central pela porta USB. Ele não usa a tomada OBD e não transmite nada ao carro. Também pode levar uma rede Wi-Fi à central: um ponto de acesso próprio, para o [Waze e o espelhamento](../tela23/README.md), ou a internet do telefone, para o [Spotify na central](../spotify23/README.md).

## Estado

- A lógica foi testada com quadros **sintéticos** em `test_listen.c` e `test_bridge.c`.
- Nada foi ligado ao carro nem à central. Nenhuma placa foi gravada.
- Os sinais e os pinos vêm de fontes públicas e não foram confirmados neste carro. Veja [COMUNICACAO-CARRO-JETTA-2014.md](../../docs/COMUNICACAO-CARRO-JETTA-2014.md).

## Material

| Item | Detalhe |
|---|---|
| Placa ESP32-S3 | Precisa expor a porta USB nativa (GPIO19 e GPIO20), não só a porta serial. |
| Transceptor CAN de 3,3 V | SN65HVD230 ou equivalente. **Retire o resistor de 120 Ω do módulo.** |
| Cabo USB | Da porta nativa da placa até a USB da central. Ele também alimenta a placa. |

## Ligação

| Transceptor | Vai para |
|---|---|
| CAN-H | CAN de tração, H (pino 16 do J533 nas fontes) |
| CAN-L | CAN de tração, L (pino 6 do J533 nas fontes) |
| GND | Terra da placa, e a placa ao terra do carro pelo USB |
| RX (saída, "R" ou "CRX") | GPIO5 |
| TX (entrada, "D" ou "CTX") | **3,3 V, nunca o GPIO4** |

Com o TX preso em 3,3 V, o transceptor não consegue transmitir, mesmo que o programa falhe.

**Aviso de segurança.** O CAN de tração liga motor, câmbio, ABS e direção. Um curto ou uma emenda ruim pode apagar o motor ou desativar o ABS com o carro andando. A ligação deve ser feita por um eletricista automotivo, com a bateria desligada e o esquema elétrico do chassi. Não corte fios: use uma derivação isolada, com menos de 30 cm.

A central tem uma porta USB. Para usar a ponte junto com iPhone ou AI Box é preciso um hub. Isso não foi testado e pode impedir o CarPlay.

## Primeiro uso no carro

1. Com a bateria desligada, faça a derivação e confira a isolação.
2. Com a placa ligada ao Mac pelo USB, ligue a ignição sem dar partida. Nenhuma luz de advertência nova pode acender. Se acender, desligue a ignição e retire a ligação.
3. Mantenha a ignição ligada e o motor parado por 10 s. A ponte aprende a pressão atmosférica.
4. Dê a partida com o carro parado e compare a rotação e o turbo com um leitor OBD.
5. Só então ande com o carro e com a ponte ligada à central.

## Ponto de acesso para o espelhamento, opcional

A ponte cria uma rede WPA2 e a central vê nela uma placa de rede USB. Siga os passos da seção abaixo com este `rede.csv`. A senha precisa de pelo menos 8 caracteres; sem ela a rede não é criada.

```
key,type,encoding,value
jetta,namespace,,
apssid,data,string,NOME
appass,data,string,SENHA
```

Se os quatro valores estiverem gravados, o ponto de acesso tem preferência.

## Internet do telefone, opcional

A ponte entra no ponto de acesso do telefone e aparece na central como placa de rede USB. Ela só repassa os quadros: não tem endereço próprio nem porta aberta. Sem nome e senha gravados, o Wi-Fi fica desligado e a leitura do carro funciona igual.

O nome e a senha ficam na memória da placa, **sem criptografia**. Quem tiver a placa consegue lê-los. Use uma senha só para isso.

1. No iPhone, ligue o Acesso Pessoal e "Maximizar Compatibilidade". O ESP32-S3 só usa 2,4 GHz.
2. Crie o arquivo `rede.csv`, com o nome e a senha do seu ponto de acesso:

```
key,type,encoding,value
jetta,namespace,,
ssid,data,string,NOME
pass,data,string,SENHA
```

3. Gere e grave só essa área, com a placa ligada ao computador:

```bash
python3 $IDF_PATH/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py generate rede.csv rede.bin 0x6000
```

```bash
esptool.py --chip esp32s3 write_flash 0x9000 rede.bin
```

4. Apague `rede.csv` e `rede.bin`. A pressão atmosférica guardada também é apagada e será aprendida de novo.

## Climatização

A ponte envia à central o botão do A/C, o desembaçador traseiro, a carga do ventilador e, conforme a rede, a recirculação.

| Compilação | Rede | O que chega |
|---|---|---|
| Padrão | Tração, 500 kbit/s | Motor, avisos, A/C, ventilador e desembaçador (0x5E0). **Sem recirculação.** |
| `JB_RADIO=1` | Infotainment, 100 kbit/s, atrás do rádio | A/C, ventilador, desembaçador (0x3E1) e recirculação (0x5E1). **Sem turbo, torque e avisos.** |

A placa tem um só controlador CAN, por isso cada uma escuta uma rede. Para a rede de infotainment, CAN-H e CAN-L ficam nos pinos 20 e 10 do J533 segundo fontes públicas; confirme no esquema elétrico do chassi. O TX continua preso em 3,3 V. Essa rede não passa pelo motor nem pelo ABS, mas a mesma regra vale: derivação isolada, bateria desligada, sem cortar fios.

Os campos vêm do `vw_pq.dbc` do opendbc e da tabela `pq_ican_signals.tsv` do dmaniaa/rcd330-fw. Não foram confirmados neste carro. Para conferir, aperte um botão do ar por vez e veja se só aquele item muda na tela Climatização. Sem leitura por 2 s, a tela volta a mostrar só o que a própria central recebe.

## Modo OBD, opcional

Compilado com `JB_OBD=1`, o programa usa a tomada de diagnóstico: pino 6 no CAN-H, pino 14 no CAN-L, pinos 4 e 5 no terra, e TX no GPIO4. **Não use o pino 16 (12 V).** Esse modo lê a lista de falhas de câmbio, freios e gateway por TP 2.0.

`jb_allowed()` contém tudo o que ele pode transmitir. Não existe codificação, login, reset, teste de atuador, apagamento de falhas nem troca de sessão. Os módulos são lidos só com o carro parado, e a ponte se cala se outro equipamento de diagnóstico aparecer. A central não consegue enviar pedidos à ponte.

Nunca grave o modo OBD em uma placa ligada ao CAN de tração.

## Teste e compilação

```bash
cc -std=c11 -Wall -Wextra -Werror tools/jetta_bridge/test_listen.c -o /tmp/test_listen && /tmp/test_listen
```

Com o ESP-IDF 5.3 instalado, dentro desta pasta:

```bash
idf.py build
```

O identificador USB 1209:0001 é reservado para testes particulares.

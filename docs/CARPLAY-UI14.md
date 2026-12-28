# Jetta UI14 • CarPlay no Mac

**Registro histórico.** Este ensaio usou a variante de emulação `5532-passat-b8-UI14-JETTA-BR10-QEMU-APENAS.tar`. SHA-256 conferido `5ae7fa6233321eb027daffbea7f5941e48ddc8b3e1a0e391bff7ca6e8b3c7bda`. O HTML atualizado e o objeto ARM avulso ainda são entregas separadas. Nenhum deles é instalável na central.

## Com fio

Iniciei a UI14 no Mac com QEMU ARM e RH850. O App-Connect abriu pelo botão APP. Toquei em Apple CarPlay, entrei em Info e voltei. A interface continuou pedindo conexão USB. O iPhone apareceu na árvore USB do Mac. Dentro da máquina virtual apareceu apenas o controlador raiz, sem iPhone.

O sistema indicou CARPLAY_ATTR=TRUE. O HMI, connect_mgr, carplay_App e uma instância de iap2d estavam ativos. As três entradas de carplayd estavam em estado Z, encerradas. Não há evidência suficiente para atribuir a causa ao firmware ou ao hardware emulado. Não houve sessão, áudio, Siri nem projeção. É preciso validar o ciclo de vida do serviço com a porta USB de dados e os periféricos da unidade.

## Sem fio

A UI14 como distribuída não traz o serviço wcpd do Redux. Somente a interface de rede interna lo estava disponível. Em uma segunda inicialização, acrescentei à memória do emulador o executável de testes do projeto DinTonic/rcd330-noname-redux (referência local abb0f9c). Mantive o HMI da UI14 em execução. As mensagens de telefone produzidas pela suíte vêm de cenários de teste.

No Mac, 290 testes passaram, nenhum falhou e quatro foram ignorados. O teste capture_on_loopback que falhava no modo de emulação parcial passou com 10 pacotes em lo. A correção foi executar a suíte com o kernel ARM completo. Os quatro testes ignorados pela suíte foram capture_cost, real_loop, real_socket e quickack_measure. A suíte não pareou um telefone. Ainda falta integrar o serviço de produção e validar Bluetooth, Wi-Fi e autenticação da central.

## Backup indicado pelo proprietário

O arquivo local `emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar` tem 223.362.048 bytes e 3.749 entradas. SHA-256 conferido `7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f`. O arquivo de identificação informa CUSTM_PQ=5532, CUSTM_MQB=5532, PACK_TYPE=VW_PQ_PSS e CODINGS=0. O histórico aponta para um pacote de atualização. A ficha anterior registrava SW 5516. A versão hoje instalada e a recuperação integral das codificações continuam sem confirmação.

## Prévia atualizada

Toque no centro de cada instrumento para escolher entre nove leituras. Selecionar uma leitura visível em outra posição troca os dois instrumentos. A tecla P, o botão de energia ou Ajustes → Desligar tela ativam a espera. Um toque volta à tela anterior. O relógio usa a hora local do dispositivo enquanto a tela tem alimentação.

A entrada experimental de leitura recebe amostras pelo método local window.visteonSample. Ela cobre instrumentos, viagens, temperatura externa e níveis dos oito setores de estacionamento. A prévia limita as páginas nessa modalidade e descarta leituras após 2,5 segundos sem amostra. Verifiquei valores artificiais e expiração no navegador. O protocolo do chicote da Visteon permanece sem mapeamento validado. Não usar a prévia como indicação real de manobra ou instrumento do carro.

## Trechos do teste no Mac

```text

BEGIN32
  689 S    hmi
  798 S    connect_mgr
  804 Z    iap2d
  805 Z    carplayd
  806 S    carplay_App
  809 Z    iap2d
  810 S    iap2d
  815 Z    carplayd
  816 Z    carplayd
CARPLAY_ATTR	=TRUE
lo
1-0:1.0  usb1
END32


test translate::hitchlog::tests::capture_cost ... ignored
test translate::hitchlog::tests::capture_on_loopback ... capture on lo: 10 packets, swept in 386 us
test translate::keepawake::tests::real_loop ... ignored
test translate::keepawake::tests::real_socket ... ignored
test translate::media::tests::quickack_measure ... ignored
test result: ok. 290 passed; 0 failed; 4 ignored; 0 measured; 0 filtered out; finished in 48.76s
RESULT32=0
```

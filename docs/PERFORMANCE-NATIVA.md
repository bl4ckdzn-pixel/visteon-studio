# Desempenho no QEMU

A variante roda no ambiente ARM do emulador 5532. O botão Veículo e as quatro telas usam a extensão carregada no processo da interface emulada. Os valores vêm de um modelo local. Alterar o perfil, a carga ou a velocidade afeta apenas a demonstração. O visual é uma adaptação em português inspirada na MIB2.

## Uso no Mac

1. Mantenha a pasta do projeto e os recursos existentes no Mac. Abra `dist/Visteon Studio.app`.
2. Abra **Emulador** e pare a sessão anterior se estiver rodando. Escolha **Desempenho** e **Iniciar emulação**.
3. Aguarde o primeiro quadro da central. Abra **Rádio**. Toque em **Veículo** no rodapé ou use **Abrir veículo** no Studio.
4. Em **Desempenho**, varie velocidade e carga, pause e retome. Em **Consumo**, confira as médias e zere o percurso. Em **Condução**, alterne Eco, Normal e Esporte. Em **Informações**, confira a resposta dos instrumentos.
5. Use **Voltar** para sair do painel. O rádio e as demais teclas voltam a responder aos controles da central.

A escolha do painel não muda o idioma de todos os menus do firmware. Em uma sessão que inicie em inglês, use SETUP e escolha português no menu de idioma.

## Reprodução no ambiente do projeto

A imagem fica em `emulator/variants/5532-performance-nativa-BR-QEMU-APENAS.tar`. O app depende da pasta do emulador no projeto. Para remontar o app use `sh make-app.sh`. Para verificar o desenho com sanitizadores, use `sh tools/guest_vehicle/check_preview.sh`. O script usa as ferramentas Swift e Clang do macOS.

A recompilação ARM usa os recursos da variante 5532-redesign, a toolchain Zig do projeto, o arquivo de ligação em redux-lab e as bibliotecas da imagem em cache 5532-executivo-veiculo-GUEST. Use um nome de saída novo, como `bash tools/guest_vehicle/build_performance.sh BR2`. O script preserva imagens que já existem. O botão Desempenho aponta para a variante BR.

Execute um teste de integração por vez.

```sh
export VS_TEST_FIRMWARE="$PWD/emulator/variants/5532-performance-nativa-BR-QEMU-APENAS.tar"
VS_GUEST_VEHICLE=1 swift test --filter testNativeVehicleGuest
VS_CAPTURE_PT=1 swift test --filter testPortugueseCapture
```

## Alcance

As capturas em `docs/performance-native/qemu/` e o arquivo `navigation.log` documentam a navegação real no processo emulado e o retorno ao rádio. Houve partidas a frio sem imagem dentro do prazo. Se o tempo expirar, pare a sessão antes de tentar novamente. Preserve o boot.log da sessão para investigar.

Esta variante é exclusiva do QEMU. Ela não é uma atualização para a central Visteon 187C com 5516. Não há leitura CAN, intervenção no motor ou câmbio, nem sessão de CarPlay sem fio validada com iPhone.

## Verificação no Mac

- `docs/performance-native/br-warm.log` registra o teste de integração do painel em 108,593 s. Os ajustes de velocidade e carga, a pausa, o consumo, os perfis e o retorno à mídia responderam.
- `docs/performance-native/br-return.log` registra o percurso em português em 159,758 s. A volta das configurações FM restaura a imagem do rádio sem um novo evento ShowPage. O Studio agora verifica o botão Veículo no quadro de 800 × 480 depois da tela 250. O teste confirmou o rádio na página 249 e a lista na 251. As 33 imagens estão em `docs/performance-native/qemu-pt-final/`.
- `docs/performance-native/release-final.log` registra a compilação do aplicativo, a verificação da assinatura local, 34 testes Swift aprovados e 6 opcionais ignorados pela execução padrão. Os dois percursos acima foram ativados separadamente. O teste Python da ponte do emulador também passou.
- SHA-256 da variante de emulação usada nos testes em português — `bd580c84f5c8327df119f0a3926ebf72a7464b7369439a41129531aa9f107e06`.

## Rede do serviço experimental

O serviço do Redux tem uma suíte separada no ambiente ARM 5532. Rode `python3 emulator/redux-lab/run-wcpd.py` a partir do projeto. A variante Desempenho usa a interface App-Connect da imagem base. A suíte de rede não adiciona a ela uma conexão de iPhone.

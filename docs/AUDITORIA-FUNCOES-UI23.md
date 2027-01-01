# UI23: o que funciona e o que ainda depende da central

Auditoria de 31/12/2026, refeita depois da correção dos defeitos e da criação do adaptador de comandos.

**Como foi feita.** Os botões das telas foram tocados um a um pela rota de toque, em dois modos: sem central e com uma central simulada. A imagem foi comparada antes e depois, e cada ordem emitida foi registrada. Não houve travamento nem falha de desenho. O adaptador foi testado à parte, com dublês dos serviços do HMI.

**Limite.** Os comandos foram escritos e testados sobre a reconstrução pública do HMI, para a 5532, que é a versão da central. A versão 2 da UI23 abriu e funciona na central. A versão 3 trouxe correções de uso, e a versão 4 tira as transições ao abrir telas e reduz o custo de cada quadro. A versão 5 desenha o volume e o ParkPilot na própria UI23, mas ignorava as leituras dos sensores 4+4 deste carro. A versão 6 corrige isso e leva o módulo CAN adaptado para o clima. As versões 4, 5 e 6 não foram confirmadas na central. Os comandos não foram conferidos um a um no carro.

**Regra geral.** A tela só mostra o que a central informou. Um toque gera um pedido, e o valor muda quando a central responde. Sem resposta há 3 s, a tela mostra "Sem resposta da central" e nada é pedido. Pedidos com mais de 1,5 s são descartados.

## Quem executa os pedidos

O renderizador não acessa o barramento. Ele enfileira a ordem (`command23.h`), e `igdt_source/ui23_commands.cpp`, dentro do HMI, chama as mesmas funções das telas de fábrica. Esse adaptador só entra na revisão com popups (`prepare_scene.py`). O companheiro autônomo (`jetta23-vmf`) continua somente leitura.

O adaptador não usa funções de antifurto, código de segurança, alarme, ESC ou calibração de pneus. `link_bench.py` recusa símbolos desse tipo e envio direto ao VMF nas unidades `ui23_*`.

## Comanda a central

| Função | O que faz |
|---|---|
| Volume geral | Régua de 0 a 30. Cada toque sobe no máximo 5 pontos, por segurança. |
| Mudo | O toque no número do volume liga e desliga. |
| Equalizador, balanço e fader | Graves, médios, agudos, centralizar, setas e toque no mapa. |
| Configurações de volume | Voz, máximo ao ligar, velocidade, AUX, Bluetooth, estacionamento. |
| Rádio | FM e AM, 15 memórias, busca, varredura, sintonia manual, lista de emissoras, apagar memórias. |
| Mídia | Fontes, tocar, pausar, faixa anterior e próxima, posição, repetir, misturar, subpastas, remover dispositivo. |
| Telefone | Ligar o Bluetooth, visibilidade, buscar, conectar aparelho, discar, atender, desligar. O pareamento é confirmado na tela original. |
| Idioma | Português e espanhol dependem da região configurada na central. |
| Teclado, unidades, som do toque, brilho | Mesmas opções da tela de fábrica. |
| Data e hora | Só quando a central permite o ajuste. |
| Modo de condução | Só perfis que o carro anuncia, e nunca com o bloqueio de condução ativo. |
| Zerar dados de viagem | "Desde a partida" e "longo prazo", com segundo toque e as mesmas condições da tela de fábrica. |
| Restaurar padrão do som | Restauração de fábrica do som inteiro, com aviso e segundo toque. |
| Aquecimento dos bancos | Só com ignição ligada e se o carro anunciar o recurso. |

## Lê da central

- Velocidade, rotação, temperatura externa, tensão da bateria, portas, ré, luzes, ignição e ParkPilot.
- Climatização, a partir da versão 6 e só com o [módulo CAN adaptado](../tools/vip_climate/README.md): ventilador, direção do ar, A/C, recirculação, AUTO, desembaçador e bancos. Depende de o gateway do carro mandar essas mensagens ao rádio, o que não foi confirmado. A temperatura escolhida fica em `-- °C`, porque a escala do código não tem fonte.
- Viagem: partida, abastecimento e longo prazo, com distância, tempo, velocidade e consumo.
- Autonomia, inspeção e troca de óleo.
- Aparelho no USB: tipo, nome e compatibilidade com CarPlay, Android Auto e MirrorLink.
- Perfil de condução atual e perfis disponíveis.
- Estação, memórias, lista de emissoras, título, artista e álbum.
- Aparelhos Bluetooth, chamada, sinal e bateria do telefone.

## Funciona dentro da interface

- Navegação, HOME configurável, cor do tema, páginas personalizadas e mostradores.
- Cronômetro com pausa, volta e zerar. Imagens com giro, zoom e apresentação.
- Tela de inicialização e nome do perfil.
- As preferências (tema, painéis, páginas) são gravadas em um arquivo com verificação de integridade, no caminho dado por `UI23_PREFERENCES_FILE`. Sem essa variável, nada é gravado e as escolhas voltam ao padrão ao desligar. A partida do QEMU aponta para a memória temporária do convidado, então ali elas duram só até desligar. A gravação e a leitura foram verificadas nos testes do adaptador.

## Continua sem função, por falta de fonte ou serviço

| Item | Motivo |
|---|---|
| Turbo, potência, torque | Funcionam com a [ponte](../tools/jetta_bridge/README.md), que escuta o CAN de tração. Sem ela ficam em `--`. |
| Pressão de cada pneu | O carro não tem sensor individual. |
| Manutenção: câmbio, freios, bateria | Avisos de câmbio e freios pela ponte. Lista de falhas só no modo OBD dela. Bateria: tensão. |
| Zerar "desde o abastecimento" | A central não oferece essa função. |
| Android Auto, MirrorLink | A projeção é aberta pela tela original. O CarPlay abre pela UI23, ainda sem ensaio com iPhone na central. |
| Navegação, trânsito, Car-Net | Não há GPS nem serviço on-line. |
| Spotify na central | Montado com o [librespot](../tools/spotify23/README.md). Depende da ponte com internet e de instalação futura. Não testado com conta nem som. |
| Spotify por Bluetooth | Som, faixa, artista, tempo e botões do telefone. As listas só aparecem se o aplicativo as oferecer. A conta é a do aplicativo no telefone. |
| Waze | O aplicativo fica no iPhone e a central mostra a tela dele, sem CarPlay, pelo [receptor](../tools/tela23/README.md). Depende da ponte Wi-Fi e de instalação futura. Não testado com iPhone. |
| Espelhar iPhone | Mesmo receptor do Waze. O toque na central não chega ao telefone. |
| Volume da navegação e silenciar navegação | Dependem da navegação. |
| Transferência de dados móveis | Sem serviço na central. |

A pesquisa sobre o chicote, o CAN e o App-Connect está em [COMUNICACAO-CARRO-JETTA-2014.md](COMUNICACAO-CARRO-JETTA-2014.md).

## Defeitos corrigidos

1. Manutenção mostrava "OK" fixo. Agora usa os dados de serviço e deixa cinza o que não é lido.
2. "Nenhum registro" aparecia sem leitura das portas. Agora aparece "Sem dados".
3. Rodapés de Mídia, Pneus, Manutenção, Telefone, Sport, Cronômetro, Imagens e TV abriam a tela errada.
4. Centralizar, no Balanço, abria a HOME.
5. O cronômetro não andava.
6. Informações do sistema e Direitos autorais não tinham entrada. Estão em Ajustes.
7. As preferências não eram gravadas.
8. A reconstrução do HMI recusava memórias de rádio acima da sexta. O original aceita as 15.

# Verificação da interface do Jetta

**Unidade de destino informada com SW 5516. Testes feitos no Mac e em QEMU 5532.** Consulte a [identificação dos arquivos](HISTORICO-MIB2.md). A versão WebKit acrescenta telas ao desenho compartilhado em C. Um teste WebKit não comprova que o mesmo recurso existe no executável ARM.

| Área | O que foi conferido no simulador | Limite |
|---|---|---|
| Inicialização, Menu e Home | Saída da abertura para a grade, páginas, setas, ícones e retorno. Deslize horizontal e transição de 175 ms entre páginas no WebKit, com preferência por movimento reduzido respeitada. | Tempo de partida e sensibilidade do toque na Visteon pendentes. |
| Cores e personalização | Fundo preto, padrão colorido, 24 tons, volta ao padrão, intensidade, modo automático, idioma, páginas e reabertura. | A escolha do tom persiste no aplicativo Mac. No ARM vale pela sessão. |
| Rádio, Mídias e Som | Sintonia de demonstração, memórias, lista, arquivo local, avançar, repetição, aleatório, equalizador e balanço. | Sem recepção FM nem integração com o amplificador do carro. |
| Telefone, Car-Net e App-Connect | Navegação e tela de chamada simulada. | Sem serviços online, chamadas reais, emparelhamento ou projeção CarPlay e Android Auto. |
| Veículo e serviço | Seleção, estado, perfil maior na viagem, inspeção com lupa, destaques de motor, câmbio e bateria, Think Blue e Offroad. | Geometria aproximada e dados gerados localmente. |
| ParkPilot | Setores, estados e limpeza. | Sem sensores nem imagem de ré da unidade. |
| Navegação e Trânsito | Mapa demonstrativo, bússola e vista traseira. | Sem medição GPS ou trânsito ao vivo. |
| Modos, Sport e desempenho | Individual, três mostradores selecionáveis, carga, velocidade, cronômetro e voltas. | Sem comunicação com ECU, câmbio ou rede CAN. |
| Climatronic | Duas zonas, passos de 0,5 °C entre 17 e 26 °C, LOW e HIGH, sincronização, recirculação, pés e vidro. | Sem comandos para climatização real. |
| Ajustes e Sistema | Idiomas, atalhos, barra retrátil e identificação das versões. | A identificação vem da ficha do projeto. |

## Revisão visual inspirada no Jetta MK7

O [material técnico do Jetta 2019](https://www.vag-technique.fr/ext_files/ssp/vw/SSP_588_The_Jetta_2019.pdf#page=57) apresenta diferentes centrais. A proposta combina o layout de três painéis com as funções do projeto. A [referência de App-Connect em um Golf](https://carnetuk.com/vehicle/name/volkswagen-golf-match-edition-1-5-tsi-evo-dsg/) ajuda a comparar a mensagem USB, os três serviços e a barra superior. Falta uma gravação específica da versão de Jetta desejada para validar igualdade visual e tempos de transição.

- A Home inicia com navegação, rádio e telefone. Também aceita dados da viagem, mídias, veículo e monitor. Cada posição recebe um conteúdo diferente, salvo nas preferências locais. O mapa usa ruas ilustrativas, posição e destino da mesma rota na Home e na tela cheia.
- A inicialização aceita um nome de até 18 caracteres. Salvar seleciona a sétima opção de abertura. Os testes usam um nome com acento e conferem o valor após recarregar.
- As leituras do monitor preservam a precisão dos instrumentos decimais e dispensam zeros de preenchimento. O equalizador mantém os controles graduados em uma superfície escura. A interface respeita a preferência de movimento reduzido.
- O ajuste da altura do Jetta e da sombra na pista alcança também o código C da tela de viagem. O teste local com AddressSanitizer e UndefinedBehaviorSanitizer exercita esse desenho. O pacote ARM UI14 listado na ficha é da etapa anterior. As telas desta revisão foram entregues no HTML e no aplicativo macOS. Nenhum firmware da central foi alterado.

## Barra inferior, viagem e Blender

Na prévia HTML, a barra alterna entre 87 e 52 px sem redimensionar o conteúdo em um único eixo. Valores de viagem ficam em uma coluna ao lado do carro, com a velocidade acima dele. A indicação do câmbio DSG 6 DQ250 vem do proprietário. Texto e ícones do canvas usam 2400 × 1440 na prévia. A base de desenho, os recursos rasterizados e a tela física continuam limitados pela resolução de origem. A unidade alvo é 800 × 480.

O script `tools/b8/colab/jetta_blender.py` usa as vistas do Jetta do projeto para construir uma malha com rodas independentes. O notebook privado prepara o Blender e gera 36 quadros WebP e um arquivo .blend no Colab. O render está pendente. A prévia atual mantém a vista lateral estática. A rotina `assemble_preview.py` aceita o ZIP de quadros como argumento e reaproveita a versão compilada do WebAssembly. Ao integrar novos quadros, conferir o hash, a altura dos pneus e as transições antes de empacotar.

## Ensaios da revisão anterior à barra e ao DSG

- `VS_PREVIEW_BOOT=1 swift test -j 2` concluiu com 43 testes aprovados e 7 opcionais ignorados. A compilação final passou após sincronizar o SHA-256 da prévia com o aplicativo.
- `swift tools/b8/colab/verify12.swift` conferiu interações em WebKit, gerou 55 capturas e recuperou as preferências após recarregar. A medição final foi de 59,67 fps no Mac. A taxa depende da máquina e da carga.
- `./make-mib2.sh` montou o pacote macOS com assinatura local. O HTML dentro do ZIP foi comparado byte a byte com o de dist.
- Com as dependências locais de laboratório, `bash tools/b8/build.sh UI14-JETTA-BR10` montou o ARM. O teste separado `VS_B8=1 swift test --filter PassatB8Tests.testB8TouchRoutes` passou em cerca de 310 segundos. As rotas incluem a paleta, o retorno ao menu e as páginas de veículo. A base 5532 permaneceu com o mesmo SHA-256.

## Comparação com a Volkswagen

A [referência visual](https://www.instagram.com/p/CtcQ6qLOspN/) permite comparar a composição de algumas telas. O [material técnico Volkswagen sobre variantes MIB II](https://static.nhtsa.gov/odi/tsbs/2016/MC-10121137-9999.pdf#page=10) e o [manual Composition e Discover Media](https://www.scribd.com/document/741403231/Composition-Discover-Media-Infotainment-Manual-Edition-19-12-2019) contextualizam os controles. O recolhimento da barra por inatividade é uma aproximação. Não foi confirmada a presença de sensores de proximidade ou gestos no ar na 187C. Falta comparar todas as abas, quadro a quadro, com uma gravação da unidade de destino.

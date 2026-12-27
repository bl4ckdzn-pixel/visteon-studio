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

## Ensaios reproduzíveis

- `VS_PREVIEW_BOOT=1 swift test -j 2` concluiu com 43 testes aprovados e 7 opcionais ignorados. A compilação final passou após sincronizar o SHA-256 da prévia com o aplicativo.
- `swift tools/b8/colab/verify12.swift` conferiu interações em WebKit, gerou 48 capturas e recuperou as preferências após recarregar. A medição final foi de 58,4 fps no Mac. A taxa depende da máquina e da carga.
- `./make-mib2.sh` montou o pacote macOS com assinatura local. O HTML dentro do ZIP foi comparado byte a byte com o de dist.
- Com as dependências locais de laboratório, `bash tools/b8/build.sh UI14-JETTA-BR10` montou o ARM. O teste separado `VS_B8=1 swift test --filter PassatB8Tests.testB8TouchRoutes` passou em cerca de 310 segundos. As rotas incluem a paleta, o retorno ao menu e as páginas de veículo. A base 5532 permaneceu com o mesmo SHA-256.

## Comparação com a Volkswagen

A [referência visual](https://www.instagram.com/p/CtcQ6qLOspN/) permite comparar a composição de algumas telas. O [material técnico Volkswagen sobre variantes MIB II](https://static.nhtsa.gov/odi/tsbs/2016/MC-10121137-9999.pdf#page=10) e o [manual Composition e Discover Media](https://www.scribd.com/document/741403231/Composition-Discover-Media-Infotainment-Manual-Edition-19-12-2019) contextualizam os controles. O recolhimento da barra por inatividade é uma aproximação. Não foi confirmada a presença de sensores de proximidade ou gestos no ar na 187C. Falta comparar todas as abas, quadro a quadro, com uma gravação da unidade de destino.

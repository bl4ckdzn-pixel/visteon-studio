# Visteon Studio B8 no QEMU

## Abrir no Mac
Abra dist/Visteon Studio B8.app. A edição B8 tem preferências próprias e começa em Emulador. Selecione Passat B8 e clique em Iniciar emulação. Aguarde o rádio e a grade. Use MENU para voltar. O botão Português (BR) na grade seleciona o idioma nos menus do 5532, dentro da sessão atual. Aguarde a grade reaparecer antes de continuar.

- Veículo abre o status e o seletor Eco, Comfort, Normal, Sport e Individual.
- Viagem mostra distância e consumo e permite zerar a viagem.
- Sport mostra três instrumentos. Toque em cada um para alternar entre os indicadores. Os valores são simulados.
- Ajustes permite mudar o destaque, a arte do veículo e a simulação de velocidade ou carga. As escolhas de direção e climatização ficam na simulação. Nenhuma ação muda o Jetta.
- Rádio, Mídia, Telefone, App-Connect, Som e Configuração usam o HMI 5532. A decoração conserva a área original de toque, o idioma e os avisos. Telas sem correspondência mantêm o desenho da Visteon.

## Escopo
O painel funciona como código ARM dentro do QEMU a 800 × 480. A arte é uma adaptação de recursos locais do pacote PQ P0478T. O pacote ZR P0480T exato do B8 não foi validado. Não há equivalência visual comprovada em todas as telas. A imagem do sedã é estática. O firmware instalado no carro continua fora deste fluxo.

- Variante de laboratório em emulator/variants/5532-passat-b8-BR4-QEMU-APENAS.tar
- SHA-256 da variante 9778b7ad0e9618d1b2dacd8a621eae3a4acc1f9c825e7d7852268ffc4718aabb
- SHA-256 do 5532 de referência 7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f
- A variante exclui o atualizador OEM. Não use no veículo nem em pendrive de atualização. A unidade 6RF035187C HW557 do carro usa o 5516.

## Reprodução e diagnóstico
Na raiz do projeto, sh make-b8.sh gera o app B8. Para recompilar a extensão a partir dos insumos locais, bash tools/b8/build.sh NOVO gera uma variante nova. O script recusa sobrescrever as existentes. Use VS_B8_IMAGE com o caminho absoluto da variante para selecioná-la no teste.

- swift test executa a suíte padrão.
- VS_B8=1 swift test --filter testB8TouchRoutes inicia o QEMU, valida as rotas e salva os quadros em docs/b8-lab/qemu.
- VS_B8=1 VS_B8_SHORT=1 swift test --filter testB8TouchRoutes testa o atalho de idioma, o equalizador e o retorno à grade em uma sessão nova.
- O painel CarPlay verifica USB, mostra o resultado do laboratório Redux e abre o Device Hub do Xcode. Testar rede executa o serviço em uma máquina ARM de ensaio separada.
- emulator/redux-lab/wcpd-network-final-check.log contém o resultado da rodada da rede. 290 testes passaram, 4 foram ignorados e nenhum falhou. O teste de classe de tráfego IPv6 passou.

## CarPlay
A sessão sem fio não funciona nesta VM. O laboratório não tem o componente Apple de autenticação nem o enlace com o telefone. O serviço de testes foi compilado sem codecs de produção. O módulo nativo do Redux para a 187B 5614 não foi aplicado ao HMI da 187C 5532. Consulte docs/REDUX-187C.md e third_party/rcd330-noname-redux/docs/testing.md. O CarPlay Simulator do Device Hub é um teste separado e pede um iPhone por USB.


## Verificação desta entrega
- BR3, docs/b8-lab/qemu3.log. Percurso de 55 pontos, inclusive rádio, mídia, telefone, App-Connect, som, configurações, mudanças de perfil e retornos. Passou em 176,61 segundos. A inspeção visual identificou a sobreposição no equalizador.
- BR4, docs/b8-lab/shortcut4.log. Corrigida a identificação de listas. Percurso de regressão em sessão limpa, idioma, som, continuidade da escala do equalizador e retorno. Passou em 58,46 segundos. Não foi repetida a bateria completa de 55 pontos nesta revisão.
- docs/b8-lab/release4.log. Suíte padrão com 35 aprovados e 7 testes opcionais ignorados, sem falhas. Aplicativo compilado, assinatura local verificada, arquivo de distribuição local íntegro e abertura no Mac confirmada.
- A navegação não valida reprodução de mídia. O HMI registrou avisos de plug-ins de codecs ausentes. Sem dispositivo externo não se verificaram chamadas, áudio ou projeção de telefone.

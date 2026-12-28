# Visteon 6RF035187C • HW 557 • preparação de bancada

**Não instalar na central.** O 5532 é o backup indicado pelo proprietário. O registro anterior é SW 5516. O pacote 5532 preservado não tem restauração integral confirmada. Veja o [histórico](HISTORICO-MIB2.md).

## Prévia e controles de teste

Na prévia HTML, abra Ajustes → Informações do sistema e toque sete vezes na linha de versão do software. A sessão de desenvolvedor permite ajustar velocidade, carga, sensores, alertas, chamadas, trânsito e frequência da interface. Encerre em Ajustes → Desenvolvedor → Encerrar testes. Reabrir o HTML também desativa o acesso. A prévia continua usando valores de bancada mesmo com esses controles ocultos.

A versão nativa de bancada tem controles próprios. Para acessar os parâmetros, toque sete vezes no título de Ajustes do sistema. Os atalhos diretos foram removidos. A versão nativa não inclui todos os painéis HTML.

## O que foi verificado

- Home com Navegação, Mídias e Telefone. Os testes de geometria cobriram 126 combinações de posição, tipo de painel, idioma e altura de barra.
- O teste nativo de navegação passou no Colab com AddressSanitizer e UndefinedBehaviorSanitizer. O objeto ARM EABI5 foi compilado para a bancada. O arquivo vehicle.o ainda precisa de vinculação e validação em ambiente compatível. Ele não contém uma imagem de sistema.
- [CarPlay na variante UI14](CARPLAY-UI14.md). A suíte temporária no Mac passou em 290 testes, com 4 ignorados. A UI14 não estabeleceu sessão com ou sem fio.
- Áudio. Os cinco toques e o arquivo de teste de fábrica eol_test.wav são idênticos nas duas cópias locais da base 5532. Os seis WAV foram lidos integralmente, com amostras PCM de 16 bits a 48 kHz. Nenhum som foi substituído ou adicionado. Não houve verificação acústica nos alto-falantes do veículo nem comparação com uma imagem 5516. O ParkPilot continua sem áudio na prévia.

## Antes de avaliar instalação

Confirmar a identificação na tela da unidade, a variante de barramento, uma cópia restaurável e o procedimento de recuperação. Confirmar a presença e a compatibilidade da interface Wi-Fi para o teste sem fio. O objeto e o HTML não devem ser enviados ao atualizador da central.

# Layout executivo ao vivo e painel de veículo (QEMU)
 
## Como usar
1. Em Visteon Studio, abra **Emulação real** e selecione **Executivo B8 · MIB2**.
2. Inicie a emulação. Quando a interface do firmware aparecer, mantenha **Layout executivo** ligado.
3. Use os atalhos laterais para Rádio, Mídia, Telefone, App-Connect, Veículo e Ajustes. Os cinco primeiros atalhos de firmware (todos exceto Veículo) enviam os comandos reais ao VIP/QEMU.
4. Em **Veículo**, use Desempenho, Consumo, Perfis e Informações. Ajuste velocidade e carga, pause/retome a demonstração, zere a viagem e altere Eco/Normal/Esporte.
5. Desligue Layout executivo para comparar com o HMI nativo. Use a opção Original antes de iniciar para carregar a tar original sem o tema.
 
## O que é real
- O tema nativo previamente criado altera os recursos gráficos da 5532 em uma variante de laboratório. O menu do QEMU é composto pelos pixels reais do framebuffer 800×480.
- A camada de apresentação transforma regiões validadas conforme o ID de página lido do próprio log do HMI. Rádio, Mídia, Telefone, App-Connect, Ajustes e seis submenus observados têm layouts específicos. Páginas não mapeadas preservam a tela integral em uma área com navegação lateral. O mapa de ida e volta preserva todos os pixels de origem e encaminha toques ao firmware, sem recriar as funções em SwiftUI.
- O painel Veículo é uma extensão **do aplicativo Mac**, no viewport do QEMU, não um menu carregado pelo HMI ARM. A interface é um design executivo próprio, não uma cópia do Passat B8.
- A telemetria é produzida por VehicleLab, que usa o SimulatedBus e a quantização dos sinais conhecidos. Os perfis alteram apenas a dinâmica do cenário virtual; não enviam CAN, não alteram ECU, direção, câmbio ou sistemas de segurança. Consumo de viagem é integrado em distância e litros. Não há leitura real de turbo, óleo ou consumo: a chegada desses sinais ao HMI da 187C não está comprovada.
- CarPlay sem fio não foi ativado nesta entrega. A apresentação não converte a central em uma MIB2 de Passat nem cria compatibilidade de hardware Wi-Fi.
 
## Limites
Mudanças de geometria interna do binário HMI continuam pendentes: tabelas incompletas, erros na interpretação do modelo Redux e falta de referência 5516/557. A composição ao vivo é reversível independente da tar. Não exportar para pendrive; nada foi escrito na central física. Não afirmar que todas as telas possíveis foram validadas. Capturas em docs/emulacao-layout são renderizações da view real usando capturas QEMU; as telas de veículo contêm dados simulados.

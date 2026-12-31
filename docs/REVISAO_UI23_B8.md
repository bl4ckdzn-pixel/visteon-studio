# Revisão UI23 × referência B8 (PDF)

Comparação de cada tela do firmware companion (`tools/jetta_live/`, renderer
surface23) contra `UI23-B8-Referencias-Visual.pdf` (49 páginas, 96 refs,
8 seções). Capturas atuais: harness `render_all23.c`. Referências renderizadas
em `scratchpad/ui23ref/page-NN.png`.

Legenda: **OK** = próximo o bastante · **PARCIAL** = estrutura certa, faltam
detalhes · **DIVERGE** = layout errado ou tela ausente.

## 1. HOME e menu (PDF p4–p8)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| HOME 3 painéis | p4/p5 | OK | layout de 3 slots confere |
| Menu principal | p5 | OK | grade de tiles confere |
| Segunda página (Mais) | p6 | OK | — |
| Personalizar HOME | p7/p8 | PARCIAL | existe, mas é aberto como se fosse a própria aba Ajustes (ver seção 8) |
| Editor de páginas / Minha página | p8 | DIVERGE | tela "Editar página 0/4" com grade de widgets (Rádio FM, Clima, Óleo, Força G…) não existe no companion |

## 2. Tela e cores (PDF p9–p11)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| Cores da tela | p9/p10/p11 | OK | Automático/Manual, 10 swatches, intensidade — recém-feito, confere |
| Paleta de temas (Tema do menu) | p18 | PARCIAL | `choosingTone` existe no handler mas a grade de ~20 tons do tema não foi verificada visualmente |

## 3. Veículo e instrumentos (PDF p12–p19)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| Estado do veículo | p12 | OK | portas + carro; +Consumo/Óleo adicionados |
| ParkPilot | p13 | DIVERGE | tela do ParkPilot (p13) não há no companion (fica com a central) |
| Pressão dos pneus | p22(ref)/p12 | DIVERGE | tela "Pressão dos pneus" com diagrama do carro não existe |
| Perfis de condução | p14 | PARCIAL | `show_profile23` existe; falta a faixa inferior de ícones de modo (Eco/Sport/…) da ref |
| Perfil Individual | p15 | DIVERGE | tela de ajuste Motor/Direção/Climatização Normal não existe |
| Instrumentos off-road | p15 | DIVERGE | não existe |
| Dados de condução (trip) | p16 | OK | confere |
| Think Blue Trainer | p17 | DIVERGE | não existe |
| Cronômetro de voltas (Laptimer) | p17 | DIVERGE | não existe |
| **Monitor Sport** | **p2** | **DIVERGE** | ver abaixo |

**Barra inferior do Sport (reclamação):** a ref p2 tem só uma barra fina com
3 ícones (carro / câmera / engrenagem ⚙) embaixo à direita. O companion desenha
`render_footer` (`panel.h:233`) com Ignição/Luzes/Marcha-à-ré/Modo-noturno — é
o que você não quer. **Correção:** trocar por barra de ícones (ou remover).

**Mostradores do Sport:** ref usa Pressão do turbo / Potência / Força G
(selecionáveis em p36). Companion usa Velocidade / Rotação / Tensão. Falta o
seletor de instrumento (p36) e a barra de funções (p17: Seleção · Mídia · Ajustes⚙).

## 4. Rádio e mídia (PDF p20–p26)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| **Rádio com memórias** | **p20** | **DIVERGE** | companion mostra só "88,3 MHz / JOVEM FM" em texto. Ref: freq grande 94,7 MHz FM + **grade de 6 presets** (mini-ondas + freq), pontos de página, e **barra inferior** Faixa FM · Emissoras · Manual · Memorizar · Ajustes⚙ |
| Sintonia manual | p21 | DIVERGE | escala de sintonia 87,5–108 não existe |
| Emissoras FM (lista) | p21 | DIVERGE | lista de emissoras com checkbox não existe |
| Configurações de FM / avançadas | p22/p23 | DIVERGE | não existem |
| Mídia sem dispositivo | p24 | OK | "Nenhuma mídia disponível" confere |
| Fontes de reprodução | p25 | PARCIAL | lista de fontes (Jukebox/USB/Bluetooth…) simplificada |
| Configurações de mídia | p26 | DIVERGE | não existe |

## 5. Som e volume (PDF p27–p30)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| Configurações de som (lista) | p27 | DIVERGE | ref é lista: Volume · Graves-Médios-Agudos · Balanço-Fader · ☐Som do toque · ☐Silenciar nav. Companion não tem essa lista-índice |
| **Equalizador (Graves/Médios/Agudos)** | **p27** | **DIVERGE** | 3 sliders verticais com +/- e "Restaurar padrão" — **não existe** (reclamação) |
| Balanço - Fader (cabine) | p28 | OK | `show_balance23` confere |
| Volume geral | p28 | PARCIAL | slider 0–?? ; confirmar escala |
| Config/volume de navegação | p29/p30 | DIVERGE | não existem |

## 6. Telefone e conexão (PDF p31–p36)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| Telefone sem conexão | p31 | PARCIAL | `show_phone23` existe; comparar com ícone BT + "Buscar telefone" |
| Bluetooth / aparelhos | p32 | DIVERGE | telas de config Bluetooth não existem |
| App-Connect / CarPlay / Android Auto | p33/p34/p35 | DIVERGE | telas "Conecte via USB" não existem (hoje: handoff "Função indisponível") |
| MirrorLink | p36 | DIVERGE | não existe |

## 7. Navegação, imagens e TV (PDF p37–p42)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| Navegação (mapa demo) | p37 | DIVERGE | handoff à central; sem tela própria |
| Config de navegação / trânsito | p38/p39 | DIVERGE | não existem |
| Visualizador de imagens | p39/p40 | PARCIAL | `show_photo23` existe; comparar com lista + exibição + tempo de slide |
| Config de imagens | p41 | DIVERGE | não existe |
| TV (sem sintonizador) | p42 | DIVERGE | não existe |

## 8. Sistema e preferências (PDF p43–p49)

| Tela | Ref | Status | Gap |
|------|-----|--------|-----|
| **Configurações do sistema** | **p43** | **DIVERGE** | ref é grade 2-col: [Tela \| Personalizar HOME] [Data e hora \| Tela de inicialização] + linhas Idioma / Idiomas teclado / Unidades / ☑Transferência. Companion abre direto em "Personalizar HOME" (reclamação "aba de ajustes não está igual") |
| Conectividade e restauração | p44 | DIVERGE | WLAN/Car-Net/Info/Direitos/Assistente/Mais não existem |
| Data e hora | p45 | DIVERGE | não existe |
| Idioma | p46 | DIVERGE | não existe |
| Mais opções / Unidades | p47/p48 | DIVERGE | não existem |
| Info do sistema / Créditos | p48 | PARCIAL | `all_service` existe; comparar |
| Restauração da bancada / Config de fábrica | p49 | DIVERGE | não existe |

## Comportamentos citados (não são telas)

- **Auto-hide da barra inferior** ("deveria diminuir sem toque"): não há lógica
  de idle/timeout em `panel.h`/`pages23.h`. **Nunca implementado.** Recurso novo:
  esconder/encolher a `footer23`/barra após N s sem toque; reaparecer ao tocar.
- **Animação do clima** (difusor/ventilação/banco ao selecionar): popup é render
  estático. Falta highlight/transição ao mudar seletor. Recurso novo.

## Prioridade sugerida (do mais citado ao menos)

1. **Barra do Sport** — trocar `render_footer` por barra de ícones da ref p2. (pequeno)
2. **Ajustes/Sistema** — grade 2-col da p43 com "Personalizar HOME" como 1 tile. (médio)
3. **Equalizador** — tela Graves/Médios/Agudos (p27) com 3 sliders. (médio)
4. **Rádio com memórias** — grade de presets + barra de funções (p20). (médio-grande)
5. **Auto-hide da barra** — timeout em surface23/panel. (médio, cross-cutting)
6. **Animação do clima** — highlight ao selecionar no popup. (médio)
7. Demais telas ausentes (Perfil Individual, Bluetooth, Nav, TV, Data/hora…): por seção, conforme necessidade.

## Nota de escopo

Igualar 100% do PDF = recriar ~40 telas que hoje não existem (muitas hoje são
handoff à central: Nav, TV, Bluetooth, App-Connect). É um projeto grande, melhor
executado em etapas. Dados mostrados continuam sintéticos/rotulados; nada grava
na central.

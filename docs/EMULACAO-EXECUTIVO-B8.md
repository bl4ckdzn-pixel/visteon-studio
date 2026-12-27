# Tema Executivo B8 dentro da emulação real — 27/12/2026

Emulador → Aparência no QEMU → **Executivo B8 · MIB2** → Iniciar emulação. Pare o QEMU antes de selecionar outro perfil. A preferência fica salva. O botão Tela da central volta ao framebuffer vivo; Menu Executivo reabre o launcher de atalhos. Os botões físicos virtuais continuam acessíveis.

O launcher é uma interface original do Studio inspirada em centrais executivas, renderizada no mesmo viewport 800×480, não código do HMI: Rádio, Mídia, Telefone, App-Connect, Ajustes e Voz encaminham comandos VIP reais. Não abre telas fictícias e não afirma haver CarPlay sem fio. As páginas retornadas são do firmware 5532 com um tema gráfico nativo.

- 105 texturas OVG modificadas (fundo grafite frio, contornos de seleção, painéis e destaques, preservando alpha e contraste); nenhuma excedeu o orçamento. Todos os outros arquivos mantidos byte a byte, exceto arquivos do atualizador removidos para evitar uso como atualização.
- Kernel, VIP, opt/hmi, scripts de execução e recursos do carro originais. Não há menus novos implementados nativamente nem uma cópia exata do Passat; posição/tamanho dos widgets nas páginas originais dependem do HMI.
- A variante exclusiva para emulador fica em emulator/variants/5532-executivo-b8-QEMU-APENAS.tar. **Não instalar no veículo.** O firmware 5516 físico permanece intocado. Nenhum arquivo foi escrito no pendrive nem no carro.
- SHA-256 do original: 7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f; variante: 18aeb466f39febab9e6a7c4fc53da84994e5df620ddcb28aee82ee615a22397b. Manifesto: native-executive-manifest.json.
- QEMU: boot real, comandos Rádio, Mídia, Telefone, App-Connect, Ajustes e navegação de submenus; teste passou em 109,375 s. Todos os 5 comandos tiveram mudança de framebuffer e mudança de página registrada. Capturas: emulacao-executivo/. Não comprova áudio, conexão de telefone ou CarPlay real.
- Teste não interrompeu a sessão original do usuário: porta local de laboratório 4457 distinta de 4444.
- A integração SwiftUI foi compilada; o teste de navegação usa o mesmo EmulatorEngine e comandos que os botões do launcher, não um teste de clique de interface do launcher.

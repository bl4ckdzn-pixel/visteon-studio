# Auditoria do build_dumper.py

Data: 26/12/2026. Alvo: `tools/build_dumper.py` de [dmaniaa/rcd330-fw](https://github.com/dmaniaa/rcd330-fw), commit `06d3cc3c`. Central: Visteon 6RF035187C, hardware 557, software 5516.

## Decisão

**Reprovado para esta central. Nenhum pacote foi gerado.** As duas condições exigidas não foram atendidas:

| Condição | Resultado |
|---|---|
| Compatibilidade com 5516/557 | Não confirmada. O repositório não cita nenhum dos dois |
| Ausência de escrita na memória interna | Falsa. O fluxo de atualização grava na memória interna |

Nada foi executado na multimídia e nada foi gravado no pendrive.

## Como a ferramenta funciona

Ela não lê a central de fora. Gera um `.tar` que se apresenta como atualização. O atualizador original (`opt/sysupdate`) o aceita, reinicia em modo de atualização e executa `script/before_app_update.sh` com acesso total. O script copia os arquivos para o USB.

## Escritas na memória interna

O cabeçalho afirma que nada é modificado. Isso só descreve a intenção do script, não o caminho completo.

| Escrita | Origem | Evidência |
|---|---|---|
| Extração de `config.txt`, `opt/stdplus.ini` e `script/` em `/sysupdate/system/` | Atualizador | Documentada no repositório |
| `/sysupdate/flag.ini` com `FLAG_UPDATE_HOST` | Atualizador | Documentada no repositório |
| Raiz `/` remontada para leitura e escrita durante todo o processo | `rcS` | Documentada no repositório |
| Versões em `/opt/stdplus.ini` | Atualizador | Registrada em outra central. Não se sabe se ocorreria neste fluxo |
| `/pss1/stdplus.ini`, que guarda chaves de codificação | Atualizador | O autor diz que é poupado. Não verificável |
| Despejo inteiro na memória interna | Script | Reproduzida em simulação, abaixo |

O pacote não pede gravação de bootloader, kernel, processador veicular nem Bluetooth: essas opções estão em `0`. A leitura das partições pelo script não as altera.

## Falhas do script

1. **Grave: não confere se o USB está montado.** O script testa apenas se `/sysupdate/mntPoint` existe e aceita escrita. Se o USB não estiver montado, essa pasta fica na memória interna. Em simulação, o script gravou tudo nela, terminou com código 0 e registrou sucesso. No exemplar documentado restavam cerca de 51 MB livres na raiz, e o despejo é bem maior.
2. **Grave: não confere espaço livre.** Em um volume simulado de 1 MB, o despejo ficou truncado e o script terminou com código 0.
3. **Sucesso não significa cópia íntegra.** `DONE.txt` é criado mesmo com erros, e não há hashes. No teste do USB cheio, ele ficou com 0 byte.
4. **A cópia não serve para restauração completa.** Faltam a imagem bruta de `mtd2`, as pastas da raiz como `/bin` e `/sbin`, e o processador veicular (firmware e DataFlash).
5. **Formato incerto das partições.** `nanddump` é chamado sem definir o tratamento de OOB e blocos defeituosos, que varia com a versão instalada.
6. **O padrão omite `VW_PQ_PSS_HS`.** São gerados quatro pacotes, sem a variante PQ de 500 kbps. A variante desta central ainda é desconhecida.
7. **Dados pessoais.** `/pss1`, `/pss2` e `/etc` podem conter dados de pareamento, estado do código de segurança e hashes de senha. O despejo não deve ser publicado.

Há ainda o risco de energia: o processo exige reinício em modo de atualização, com a raiz em leitura e escrita. Uma queda nesse intervalo pode deixar a central em recuperação ou com arquivos corrompidos, e não há procedimento de recuperação validado para ela.

## Compatibilidade

**A favor:** o repositório informa que `opt/sysupdate` é idêntico na 5515 e na 5624. Como a 5516 fica entre as duas, é provável que use o mesmo atualizador.

**Contra:**

- O script cita funções descompiladas da 5624 e da 5606 como prova (`0x1363c`, `0x144f0` e outras). Esses arquivos não foram publicados no repositório, então as afirmações não puderam ser conferidas.
- O único uso registrado foi em outra central: uma "RCD 360 Pro 2" de reposição com a 5606 Škoda.
- Não há binário, pacote ou relato de uso da ferramenta na 5516 com hardware 557.

## Pendrive

Na auditoria, o `MIB2BACKUP` era uma partição FAT12 de 1 MB em um disco GPT, ao lado de um instalador do Windows.

Em 26/12/2026, com autorização do dono, o pendrive inteiro foi apagado e formatado de novo: esquema MBR, uma partição FAT32 chamada `MIB2BACKUP`, 8,0 GB livres, verificação do sistema de arquivos sem erros. Isso resolve o espaço, mas não muda a decisão acima.

## O que permitiria aprovar

1. Obter legitimamente o pacote 5516 PQ, que normalmente contém `opt/sysupdate`.
2. Descompilar esse atualizador e conferir cada escrita em `/opt`, `/pss1` e `/sysupdate`.
3. Corrigir o script: exigir USB realmente montado, conferir espaço, parar no primeiro erro e gerar SHA-256.
4. Executar o fluxo completo no emulador, comparando a memória antes e depois.
5. Ler a variante e a velocidade do CAN desta central.
6. Ter um procedimento de recuperação validado.

O despejo só é realmente de leitura por acesso externo à NAND ou por console serial com a raiz montada em somente leitura. Os dois exigem abrir a central e têm riscos próprios.

## Método

- Leitura completa do script e da documentação do atualizador.
- Execução do script de extração em pastas falsas no Mac, com todos os caminhos redirecionados. Dois cenários: USB não montado e volume FAT de 1 MB.
- Leitura do pendrive com `diskutil` e `ls`.

A simulação usou o `sh` do macOS, não o BusyBox da central. Ela prova a lógica do script, não o comportamento do atualizador.

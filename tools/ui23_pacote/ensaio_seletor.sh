# Rehearsal of the selector in the factory 5532 kernel (QEMU, RAM only).
b=/busybox-t; chmod 755 $b /teclas23
ok() { if [ "$2" = "$3" ]; then echo "OK $1"; else echo "FALHA $1: '$2' != '$3'"; fi; }
D=/s; P=/sp; K=/k; L=/tmp/telas; mkdir -p $D/original; cp $b $D/busybox; cp /seletor.sh $D/; cp /teclas23 $D/
$b mkfifo $K; exec 9<>$K
prog() { printf '#!/bin/sh\necho %s >> /tmp/telas\n%s\n' "$2" "$3" > $1; chmod 755 $1; }
stay='exec sleep 300'
prog $D/original/hmi FABRICA "$stay"
start() { : > $L; UI23_DIR=$D UI23_STATE=$P UI23_GOOD=${GOOD:-5} UI23_HOLD=6 UI23_MOUNTS=/m UI23_KEYS=$K $D/busybox sh $D/seletor.sh -a & q=$!; }
halt() { kill -9 $q; $b pkill -9 -f seletor.sh; $b pkill -9 -f "sleep 300"; $b pkill -9 teclas23; sleep 1; }
key() { printf "\\0\\0\\0\\0\\0\\0\\0\\0\\001\\0\\00$1\\0\\00$2\\0\\0\\0" >&9; }
seen() { $b tr '\n' ' ' < $L; }
: > /m
prog $D/hmi UI23 "$stay"
# The first keypad scan of the QEMU bench reports keys 1 to 6 as down.
start; for i in 1 2 3 4 5 6; do key $i 1; done; sleep 10; ok "teclas presas na partida nao trocam" "$(seen)" "UI23 "
key 5 0; key 6 0; key 3 0; key 3 1; key 5 1; key 6 1; sleep 8; ok "outro botao junto nao troca" "$(seen)" "UI23 "
key 3 0; sleep 9; ok "depois de soltar, o atalho funciona" "$(seen)" "UI23 FABRICA "; for i in 1 2 3 4 5 6; do key $i 0; done; halt; rm -rf $P
start; sleep 3; key 5 1; sleep 7; ok "so SETUP nao troca" "$(seen)" "UI23 "
key 6 1; sleep 3; key 6 0; sleep 4; ok "solto antes nao troca" "$(seen)" "UI23 "; ok "marca apagada" "$(ls $P/atalho 2>/dev/null)" ""
key 6 1; sleep 10; ok "botoes abrem a original" "$(seen)" "UI23 FABRICA "; ok "escolha guardada" "$(ls $P/desligada)" "$P/desligada"
key 6 0; key 5 0; sleep 1; key 5 1; key 6 1; sleep 10; ok "botoes voltam a UI23" "$(seen)" "UI23 FABRICA UI23 "; ok "escolha apagada" "$(ls $P/desligada 2>/dev/null)" ""
key 5 0; key 6 0; sleep 1; key 5 1; key 6 1; sleep 5; halt; ok "reinicio no meio deixa a marca" "$(ls $P/atalho)" "$P/atalho"
key 5 0; key 6 0; start; sleep 3; ok "partida seguinte abre a original" "$(seen)" "FABRICA "; ok "marca usada" "$(ls $P/atalho 2>/dev/null)" ""; halt
start; sleep 3; ok "original continua na outra partida" "$(seen)" "FABRICA "; halt
rm -rf $P; prog $D/hmi UI23 'exit 7'; start; sleep 9; ok "queda reabre a UI23, com limite" "$(seen)" "UI23 UI23 UI23 UI23 FABRICA "; ok "limite nao desliga de vez" "$(ls $P/desligada 2>/dev/null)" ""; $b tail -n 1 $P/quedas.txt; halt
prog $D/hmi UI23 "$stay"; start; sleep 2; ok "partida seguinte tenta a UI23" "$(seen)" "UI23 "; halt
rm -rf $P; for i in 1 2 3 4 5; do GOOD=60 start; sleep 1; halt; done; ok "cinco partidas curtas" "$(cat $P/tentativas)" 5
start; sleep 2; ok "sexta abre a original" "$(seen)" "FABRICA "; halt; start; sleep 8; ok "setima volta a UI23" "$(seen)" "UI23 "; ok "partida longa zera" "$(ls $P/tentativas 2>/dev/null)" ""; halt
mkdir -p /card; : > /card/ui23-desligar; echo "/dev/sda1 /card vfat rw 0 0" > /m; start; sleep 11; ok "cartao desliga" "$(seen)" "UI23 FABRICA "; ok "cartao guardado" "$(ls $P/desligada)" "$P/desligada"
rm /card/ui23-desligar; : > /card/ui23-ligar; sleep 9; ok "cartao liga" "$(seen)" "UI23 FABRICA UI23 "; halt
rm -rf $P; : > $P; start 2>/dev/null; sleep 2; ok "sem gravacao abre a fabrica" "$(seen)" "FABRICA "; halt
# The direct path to the graphics chip is given up after a crash right after opening, and after a short start.
: > /m; rm -rf $P; prog $D/hmi 'UI23-$UI23_GPU' "$stay"; start; sleep 8; ok "envio direto na partida normal" "$(seen)" "UI23- "; halt
rm -rf $P; GOOD=60 start; sleep 1; halt; start; sleep 2; ok "depois de partida curta, envio comum" "$(seen)" "UI23-0 "; sleep 7; halt
start; sleep 2; ok "depois de partida longa, envio direto" "$(seen)" "UI23- "; halt
rm -rf $P; prog $D/hmi 'UI23-$UI23_GPU' 'kill -11 $$'; start; sleep 4; ok "queda ao abrir passa ao envio comum" "$(seen | $b cut -c1-13)" "UI23- UI23-0 "; halt
rm -f $P/tentativas; prog $D/hmi 'UI23-$UI23_GPU' "$stay"; start; sleep 2; ok "e continua assim" "$(seen)" "UI23-0 "; halt

#!/bin/sh
# n13.sh (run_app): save rapido x intervalo entre os dois botoes (GAP ms), atalho SELECT (HOT 97, hotkey 1) e MENU (HOT 1, hotkey 0). 5 apertos cada (impar: se virou troca de telas, a foto mostra)
D=/mnt/SDCARD/drastic_teste; cd $D; export LIB=s5 MT=mt2 DUR=16
APERTA="# =R2 .8 =R2 .8 =R2 .8 =R2 .8 =R2 .8 #"; export APERTA
for c in 97:1:0 97:1:10 97:1:30 97:1:70 1:0:0 1:0:30 1:0:70; do
    export HOT=${c%%:*} GAP=${c##*:}; x=${c%:*}; export HK=${x#*:}
    NOME=n13_${HOT}_$GAP SO="04" sh volta20.sh; [ -e volta_bak ] && exit 1
done

#!/bin/sh
# n5.sh (run_app): t5 (translucido + efeitos) conferida em todos os saves; s2 (= t5 + faixas iguais) conferida em todos e nas jogadas gravadas; tempos
D=/mnt/SDCARD/drastic_teste; cd $D; T="01 02 03 04 05 06 07 09 10 11 12 13 14 15 16 17 18 19 21 23 24"
DSFAST_L2X=2 NOME=n5l LIB=t5 DUR=10 SO="$T" sh volta20.sh; [ -e volta_bak ] && exit 1
DSFAST_K2D=2 NOME=n5k LIB=t5 DUR=10 SO="$T" sh volta20.sh; [ -e volta_bak ] && exit 1
sed -i 's/LIB=s1/LIB=s2/; s/NOVA=s1 VELHA=t3/NOVA=s2 VELHA=t5/' sm1.sh; cp "sm64/Super Mario 64 DS_0.dss" sm64/inicio.dss
sh sm1.sh

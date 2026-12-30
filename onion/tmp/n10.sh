#!/bin/sh
# n10.sh (run_app): s5 com save/carga rapida, menu e troca de resolucao no meio do jogo (SAME=2 confere); cobertura em BAIXA (HID=2) em todos os saves
D=/mnt/SDCARD/drastic_teste; cd $D
APERTA="# +R2 .25 # .15 +L2 .25 # .10 +L2 .15 +L2 .15 M .3 b .10 M 3d # a .5 b .20 # M 3d a .5 b .20 # +L2 .30 #" DSFAST_SAME=2 NOME=n10a LIB=s5 DUR=36 SO="01 02 04 10 11 14 19" sh volta20.sh; [ -e volta_bak ] && exit 1
DSFAST_HID=2 ALTA=0 NOME=n10b LIB=s5 DUR=8 SO="01 02 03 04 05 06 07 09 10 11 12 13 14 16 17 19 21 23 24" sh volta20.sh

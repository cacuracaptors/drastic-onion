#!/bin/sh
# x1.sh (run_app): k1 = s5 + texturas iguais nao sao convertidas de novo. 1) conferencia (TEXKEEP=2, SAME=2) em todos os saves; 2) tempo s5 x k1
D=/mnt/SDCARD/drastic_teste; cd $D
DSFAST_TEXKEEP=2 DSFAST_SAME=2 NOME=x1 LIB=k1 DUR=12 SO="01 02 03 04 05 06 07 09 10 11 12 13 14 16 17 18 19 21 23 24" sh volta20.sh; [ -e volta_bak ] && exit 1
export DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 DSFAST_NO_PAIR30=1 CONF="DSFAST_TEXKEEP=2" FILTRO="textures asked" NOVA=k1 VELHA=s5 COMGRAV=1 SW0="b1 c1"
PRIMEIRO=1 LETRA=a J1="Contra 4" J2="Mario & Luigi - Bowser's Inside Story" J3="Grand Theft Auto - Chinatown Wars" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Castlevania - Dawn of Sorrow" J2="New Super Mario Bros" J3="Mario Kart DS" sh tr.sh

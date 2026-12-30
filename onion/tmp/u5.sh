#!/bin/sh
# u5.sh (run_app): r2 = r1 + a tabela de texturas sabe quais o DraStic soltou. MK com a pista a vista: conferencia longa, tempo contra a c5; depois os saves com a OUTRA tela
D=/mnt/SDCARD/drastic_teste; cd $D; mkdir -p logs/u5
[ -f u5_bak/completo ] && { sh u5j.sh; exit 0; }
j() { T=$1 JOGO="$2" SAVE="$3" IR="$4" DSV="$5" SWAP=$6 QUEM="$7" DUR=$8 sh u5j.sh; [ -e u5_bak ] && exit 1; }
export CLK0=1800
export DSFAST_SAME=2; j mkc "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" 0 "2:r2" 85; unset DSFAST_SAME
j mk "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" 0 "2:c5 2:r2 2:r2 2:c5 1:c5 1:r2" 40
DSFAST_SAME=2 OUTRA=1 NOME=u5v LIB=r2 DUR=14 SO="01 02 03 04 05 06 07 09 10 11 12 13 14 16 17 18 19 21 23 24" sh volta20.sh

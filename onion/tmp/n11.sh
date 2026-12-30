#!/bin/sh
# n11.sh (run_app): a parte 1 da n10 de novo, com o atalho certo
D=/mnt/SDCARD/drastic_teste; cd $D
APERTA="# +R2 .25 # .15 +L2 .15 # .10 +L2 .15 +L2 .15 M # .3 b .10 M 3d # a .5 b .20 # M 3d a .5 b .20 # +L2 .20 #" DSFAST_SAME=2 NOME=n11 LIB=s5 DUR=38 SO="${1:-01 02 04 10 11 14 19}" sh volta20.sh

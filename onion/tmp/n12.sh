#!/bin/sh
# n12.sh (run_app): quantos saves rapidos pegam? 8 apertos: botoes no mesmo instante (+) e SELECT antes (=). Depois: troca alta/baixa pelo menu (pagina 3D)
D=/mnt/SDCARD/drastic_teste; cd $D; export LIB=s5 MT=mt2
APERTA="+R2 .15 +R2 .15 +R2 .15 +R2 .15 +R2 .15 +R2 .15 +R2 .15 +R2 .15 #" NOME=n12a DUR=30 SO="04 10 11" sh volta20.sh; [ -e volta_bak ] && exit 1
APERTA="=R2 .15 =R2 .15 =R2 .15 =R2 .15 =R2 .15 =R2 .15 =R2 .15 =R2 .15 #" NOME=n12b DUR=30 SO="04 10 11" sh volta20.sh; [ -e volta_bak ] && exit 1
APERTA="M R R # a # .3 b .25 # M R R a .3 b .25 # M R R a .3 b .15 M R R a .3 b .20 #" DSFAST_SAME=2 NOME=n12c DUR=30 SO="01 04 10 14 19" sh volta20.sh

#!/bin/sh
# q5.sh (run_app): com as jogadas do Regis. Castlevania (luta) e NSMB (fase): tempos; depois o perfil da l2 na jogada inteira de 12 cenas. Tela: a do drastic.cfg dele (0)
D=/mnt/SDCARD/drastic_teste; cd $D; mkdir -p logs/q1
fim() { echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor; sync; }
[ -f q1_bak/completo ] && { sh q1j.sh; fim; exit 0; }
for f in l2 r2 c1 c2; do [ -f libdsfast_$f.so ] || exit 1; done
export CLK0=1600 CLKS=1600 DSFAST_AUTO=0 PRIMEIRO=1
j() { ds=$5; [ -n "$ds" ] && [ ! -f "$ds" ] && ds=; T=$1 JOGO="$2" SAVE="$3" IR="$4" DSV="$ds" SWAP=0 QUEM="$6" DUR=$7 sh q1j.sh; PRIMEIRO=; [ -e q1_bak ] && { fim; exit 1; }; }
v() { V=$D/videos/$1; j $2 "$(cat $V/jogo.txt)" $V/inicio.dss $V/regis.ir $V/inicio.dsv "$3" $4; }
v 08 cas "0:l2 0:c1 0:c2 0:c2 0:c1 0:l2" 13
v 01 nsmb "0:rc1 0:r2 0:l2 0:c1 0:c1 0:l2 0:r2 0:rc1" 54
P=0:l2:hh
v 08 pcas $P 28; v 01 pnsmb $P 54; v 03 psm64 $P 54; v 04 plego $P 54; v 06 ppoke $P 54; v 07 pphan $P 54
j pgta "Grand Theft Auto - Chinatown Wars" $D/GTA_carro.dss $D/gta_carro.ir "" $P 54
j pmk "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" $P 54
j ptm "TrackMania DS" $D/tm/inicio.dss $D/tm/regis.ir $D/tm/inicio.dsv $P 54
j pusm "Ultimate Spider-Man" $D/usm/inicio.dss $D/usm/regis.ir $D/usm/inicio.dsv $P 54
j pvila "Legend of Zelda, The - Spirit Tracks" $D/st/inicio.dss $D/st/regis.ir $D/st/inicio.dsv $P 54
j pabre "Legend of Zelda, The - Spirit Tracks" $D/auto_st.dss "" "" $P 54
cp logs/q1.txt logs/q5.txt; echo "PRONTO $(date)" >> logs/q5.txt; fim

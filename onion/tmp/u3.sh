#!/bin/sh
# u3.sh (run_app): ritmo com frameskip FIXO em 1 (f1) contra o automatico (f2), alta, 1800 e so USM/TM tambem a 1600; jogadas gravadas onde ha
D=/mnt/SDCARD/drastic_teste; cd $D; rm -rf logs/u3 logs/u3.txt; mkdir -p logs/u3
[ -f u3_bak/completo ] && { sh u3j.sh; exit 0; }
j() { T=$1 JOGO="$2" SAVE="$3" IR="$4" DSV="$5" SWAP=$6 DUR=26 sh u3j.sh; [ -e u3_bak ] && exit 1; }
export CLK0=1800
j usm "Ultimate Spider-Man" $D/usm/inicio.dss $D/usm/regis.ir $D/usm/inicio.dsv 0
j tm "TrackMania DS" $D/tm/inicio.dss $D/tm/regis.ir $D/tm/inicio.dsv 0
j mk "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" 1
j gta "Grand Theft Auto - Chinatown Wars" $D/GTA_carro.dss $D/gta_carro.ir "" 0
j cas "Castlevania - Dawn of Sorrow" "$D/jogos/Castlevania - Dawn of Sorrow_10.dss" "" "" 0
j st "Legend of Zelda, The - Spirit Tracks" "$D/jogos/Legend of Zelda, The - Spirit Tracks_10.dss" "" "" 0
j ac "Animal Crossing - Wild World" $D/ac/inicio.dss $D/ac/regis.ir $D/ac/inicio.dsv 0
export CLK0=1600
j usm16 "Ultimate Spider-Man" $D/usm/inicio.dss $D/usm/regis.ir $D/usm/inicio.dsv 0
j tm16 "TrackMania DS" $D/tm/inicio.dss $D/tm/regis.ir $D/tm/inicio.dsv 0

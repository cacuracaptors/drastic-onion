#!/bin/sh
# u4.sh (run_app): r1 = a frequencia da tela medida tambem com trocas de 2 e 3 atualizacoes; contra a s5 instalada. f1 = frameskip fixo 1, f2 = automatico
D=/mnt/SDCARD/drastic_teste; cd $D; mkdir -p logs/u4
[ -f u4_bak/completo ] && { sh u4j.sh; exit 0; }
j() { T=$1 JOGO="$2" SAVE="$3" IR="$4" DSV="$5" SWAP=$6 QUEM="$7" DUR=26 sh u4j.sh; [ -e u4_bak ] && exit 1; }
export CLK0=1800; F="1:s5 1:r1 1:r1 1:s5"; A="2:s5 2:r1 2:r1 2:s5"
j usm "Ultimate Spider-Man" $D/usm/inicio.dss $D/usm/regis.ir $D/usm/inicio.dsv 0 "1:s5 1:r1 1:r1 1:s5 2:r1"
j cas "Castlevania - Dawn of Sorrow" "$D/jogos/Castlevania - Dawn of Sorrow_10.dss" "" "" 0 "$F"
j st "Legend of Zelda, The - Spirit Tracks" "$D/jogos/Legend of Zelda, The - Spirit Tracks_10.dss" "" "" 0 "$A 1:r1"
j mk "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" 0 "1:s5 1:r1 2:s5 2:r1"
j gta "Grand Theft Auto - Chinatown Wars" $D/GTA_carro.dss $D/gta_carro.ir "" 0 "$A 1:r1"

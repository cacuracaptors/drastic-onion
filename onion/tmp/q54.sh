#!/bin/sh
# q54: custo das instrucoes do ARM9 (porcento) e o ritmo das imagens 3D
D=/mnt/SDCARD/drastic_teste; cd $D; mkdir -p logs/q1
fim() { echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor; sync; }
[ -f q1_bak/completo ] && { sh q1j.sh; fim; exit 0; }
for f in w9; do [ -f libdsfast_$f.so ] || exit 1; done
export CLK0=1600 CLKS=1600 DSFAST_AUTO=0 PRIMEIRO=1
j() { ds=$5; [ -n "$ds" ] && [ ! -f "$ds" ] && ds=; T=$1 JOGO="$2" SAVE="$3" IR="$4" DSV="$ds" SWAP=0 QUEM="$6" DUR=$7 sh q1j.sh; PRIMEIRO=; [ -e q1_bak ] && { fim; exit 1; }; }
v() { V=$D/videos/$1; G=$(cat $V/jogo.txt); RTCDE="$V/config/$G.cfg"; [ -f "$RTCDE" ] || RTCDE=$V/config/drastic.cfg; export RTCDE; j $2 "$(cat $V/jogo.txt)" $V/inicio.dss $V/regis.ir $V/inicio.dsv "$3" $4; RTCDE=; }
rm -f bateria_fraca som_travado
j hmk "Mario Kart DS" $D/MKDS_10_backup.dss $D/mkds_regis_1911.ir "" "0:w9:int" 42
v 03 hsm "0:w9:int" 40
v 01 hns "0:w9:int" 45
v 08 hca "0:w9:int" 30
v 04 hle "0:w9:int" 45
cp logs/q1.txt logs/q54.txt; echo "PRONTO $(date)" >> logs/q54.txt; fim

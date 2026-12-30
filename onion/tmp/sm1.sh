#!/bin/sh
# sm1.sh (run_app): faixas do 3D iguais (s1). 1) conferencia em todos os saves; 2) conferencia e tempo nas jogadas gravadas, em movimento; 3) tempo nos jogos parados e nos que nao ganham nada
D=/mnt/SDCARD/drastic_teste; cd $D
DSFAST_SAME=2 NOME=sm LIB=s1 sh volta20.sh; [ -e volta_bak ] && exit 1
for x in "tm/regis.ir|TrackMania DS" "ac/regis.ir|Animal Crossing - Wild World" "mkds_regis_1911.ir|Mario Kart DS" "gta_carro.ir|Grand Theft Auto - Chinatown Wars" "sm64/regis.ir|Super Mario 64 DS"; do cp "${x%%|*}" "grav_${x##*|}.ir"; done
cp ac/inicio.dss "estado_Animal Crossing - Wild World.dss"; cp MKDS_10_backup.dss "estado_Mario Kart DS.dss"; cp GTA_carro.dss "estado_Grand Theft Auto - Chinatown Wars.dss"; [ -f sm64/inicio.dss ] && cp sm64/inicio.dss "estado_Super Mario 64 DS.dss"
export NOVA=s1 VELHA=t3 DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 CONF="DSFAST_SAME=2" FILTRO="3D bins the same"
export COMGRAV=1 SW0="a2" 
PRIMEIRO=1 LETRA=a J1="TrackMania DS" J2="Animal Crossing - Wild World" J3="Mario Kart DS" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Grand Theft Auto - Chinatown Wars" J2="Super Mario 64 DS" J3="Contra 4" sh tr.sh; [ -e tr_bak ] && exit 1
unset COMGRAV; export SW0="c3"
LETRA=c J1="3 in 1 - Solitaire Mahjong Tangram" J2="Mario & Luigi - Bowser's Inside Story" J3="Castlevania - Dawn of Sorrow" sh tr.sh

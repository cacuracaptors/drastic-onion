#!/bin/sh
# n7.sh (run_app): s4 (faixas iguais, acorda de novo) sobre a c5 instalada
D=/mnt/SDCARD/drastic_teste; cd $D
DSFAST_SAME=2 NOME=n7s LIB=s4 DUR=12 sh volta20.sh; [ -e volta_bak ] && exit 1
export DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 DSFAST_NO_PAIR30=1
export CONF="DSFAST_SAME=2" FILTRO="3D bins the same" NOVA=s4 VELHA=c5 COMGRAV=1 SW0="b2 c1 d2"
cp tm/inicio.dsv "dsv_TrackMania DS.dsv"; cp ac/inicio.dsv "dsv_Animal Crossing - Wild World.dsv"
PRIMEIRO=1 LETRA=a J1="New Super Mario Bros" J2="Contra 4" J3="Mario & Luigi - Bowser's Inside Story" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Mario Kart DS" J2="Castlevania - Dawn of Sorrow" J3="LEGO Batman - The Videogame" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=c J1="Animal Crossing - Wild World" J2="Grand Theft Auto - Chinatown Wars" J3="New Super Mario Bros" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=d VELHA=v17c J1="TrackMania DS" J2="Legend of Zelda, The - Spirit Tracks" J3="TrackMania DS" sh tr.sh

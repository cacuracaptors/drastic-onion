#!/bin/sh
# n6.sh (run_app): s3 (faixas iguais, textura pelo conteudo) e c5 (cobertura pelas bordas) sobre a t5 instalada
D=/mnt/SDCARD/drastic_teste; cd $D
DSFAST_SAME=2 NOME=n6s LIB=s3 DUR=15 sh volta20.sh; [ -e volta_bak ] && exit 1
DSFAST_HID=2 NOME=n6c LIB=c5 DUR=10 SO="03 05 06 07 09 10 11 12 14 16 21 24" sh volta20.sh; [ -e volta_bak ] && exit 1
export DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 DSFAST_NO_PAIR30=1
export CONF="DSFAST_SAME=2" FILTRO="3D bins the same" NOVA=s3 VELHA=t5 COMGRAV=1 SW0="a3 c1"
PRIMEIRO=1 LETRA=a J1="Contra 4" J2="TrackMania DS" J3="Animal Crossing - Wild World" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Mario & Luigi - Bowser's Inside Story" J2="Mario Kart DS" J3="Metal Slug 7" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=c J1="Castlevania - Dawn of Sorrow" J2="New Super Mario Bros" J3="Super Mario 64 DS" sh tr.sh; [ -e tr_bak ] && exit 1
export CONF="DSFAST_HID=2" FILTRO="polygons behind" NOVA=c5 SW0="d3"
LETRA=d J1="TrackMania DS" J2="Mario Kart DS" J3="Legend of Zelda, The - Spirit Tracks" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=e J1="Grand Theft Auto - Chinatown Wars" J2="Pokémon - Black Version" J3="LEGO Batman 2 - DC Super Heroes" sh tr.sh

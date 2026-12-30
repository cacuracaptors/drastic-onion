#!/bin/sh
# n8.sh (run_app): a corrida do TrackMania e a mesma nas duas versoes? fotos nos mesmos instantes; e s5 (olha cada vez menos) contra c5 em NSMB e Castlevania
D=/mnt/SDCARD/drastic_teste; cd $D
export DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 DSFAST_NO_PAIR30=1 CONF="DSFAST_SAME=2" FILTRO="3D bins the same" NOVA=s5 COMGRAV=1 SEMCONF=1
FOTOS="9:a 6:b 6:c 6:d" PRIMEIRO=1 LETRA=a VELHA=v17c SO1=1 J1="TrackMania DS" J2="TrackMania DS" J3="TrackMania DS" sh tr.sh; [ -e tr_bak ] && exit 1
SW0="b2" LETRA=b VELHA=c5 J1="New Super Mario Bros" J2="Castlevania - Dawn of Sorrow" J3="New Super Mario Bros" sh tr.sh

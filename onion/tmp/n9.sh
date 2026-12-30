#!/bin/sh
# n9.sh (run_app): a corrida do TrackMania com a PISTA a vista (screen_swap 0): v17c x s5, fotos nos mesmos instantes
D=/mnt/SDCARD/drastic_teste; cd $D
export DSFAST_AUTO=0 DSFAST_ASYNCCPU=0 DSFAST_NO_PAIR30=1 CONF="DSFAST_SAME=2" FILTRO="3D bins the same" NOVA=s5 COMGRAV=1
FOTOS="9:a 6:b 6:c 6:d" PRIMEIRO=1 SW0="a1" LETRA=a VELHA=v17c SO1=1 J1="TrackMania DS" J2="TrackMania DS" J3="TrackMania DS" sh tr.sh

#!/bin/sh
# tr2.sh (run_app): t3 (3D translucido + efeitos) contra a v17 com o tempo de processador no registro
D=/mnt/SDCARD/drastic_teste; cd $D; export NOVA=${NOVA:-t3} VELHA=${VELHA:-v17c} SW0="b1 b3 c1" DSFAST_AUTO=0
s="Tom Clancy's Splinter Cell - Chaos Theory"
PRIMEIRO=1 LETRA=a J1="$s" J2="LEGO Batman - The Videogame" J3="TrackMania DS" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Animal Crossing - Wild World" J2="New Super Mario Bros" J3="Phoenix Wright - Ace Attorney" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=c J1="Legend of Zelda, The - Spirit Tracks" J2="Super Mario 64 DS" J3="Mario Kart DS" sh tr.sh

#!/bin/sh
# tr1.sh (run_app): linhas com 3D translucido (NOVA) contra a v17, nos jogos que o esc.sh apontou; depois o Pokemon Black v17 x v22 sem o ritmo dos pares
D=/mnt/SDCARD/drastic_teste; cd $D; export NOVA=${NOVA:-t1} SW0="a3 b1 b3" DSFAST_AUTO=0
s="Tom Clancy's Splinter Cell - Chaos Theory"; cp sc_inicio.dss "estado_$s.dss"; cp tm/inicio.dss "estado_TrackMania DS.dss"
PRIMEIRO=1 LETRA=a J1="$s" J2="TrackMania DS" J3="Phoenix Wright - Ace Attorney" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="Animal Crossing - Wild World" J2="New Super Mario Bros" J3="Legend of Zelda, The - Spirit Tracks" sh tr.sh; [ -e tr_bak ] && exit 1
[ -n "$SEMPK" ] && exit 0
export DSFAST_NO_PAIR30=1; p="Pokémon - Black Version"
LETRA=c NOVA=v22 J1="$p" J2="$p" J3="$p" SO1=1 sh tr.sh

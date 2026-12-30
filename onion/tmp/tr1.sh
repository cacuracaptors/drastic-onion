#!/bin/sh
# tr1.sh (run_app): linhas com 3D translucido (NOVA) contra a v17; depois o Pokemon Black v17 x v22 sem o ritmo dos pares
cd /mnt/SDCARD/drastic_teste; export NOVA=${NOVA:-t1} SW0="a3 b3"
s="Tom Clancy's Splinter Cell - Chaos Theory"; [ -f "estado_$s.dss" ] || cp sc_inicio.dss "estado_$s.dss"
PRIMEIRO=1 LETRA=a J1="$s" J2="Legend of Zelda, The - Spirit Tracks" J3="Legend of Zelda, The - Phantom Hourglass" sh tr.sh; [ -e tr_bak ] && exit 1
LETRA=b J1="LEGO Batman 2 - DC Super Heroes" J2="Castlevania - Dawn of Sorrow" J3="Prince of Persia - The Forgotten Sands" sh tr.sh; [ -e tr_bak ] && exit 1
export DSFAST_NO_PAIR30=1; p="Pokémon - Black Version"
LETRA=c SO2=1 NOVA=v22 J1="$p" J2="$p" J3="$p" SO1=1 sh tr.sh

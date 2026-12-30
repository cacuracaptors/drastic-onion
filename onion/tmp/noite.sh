#!/bin/sh
cd /mnt/SDCARD/drastic_teste; export SW0="a3 b2 b3"; sh sc.sh; [ -e sc_bak ] && exit 1
PRIMEIRO=1 LETRA=a J1="New Super Mario Bros" J2="Pokémon - Black Version" J3="Legend of Zelda, The - Phantom Hourglass" sh mj.sh; [ -e mj_bak ] && exit 1
LETRA=b J1="Super Mario 64 DS" J2="Animal Crossing - Wild World" J3="Prince of Persia - The Forgotten Sands" sh mj.sh; [ -e mj_bak ] && exit 1
LETRA=c J1="Metal Slug 7" J2="LEGO Batman 2 - DC Super Heroes" J3="Spider-Man - Shattered Dimensions" sh mj.sh

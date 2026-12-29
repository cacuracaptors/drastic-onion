#!/bin/sh
# gravast.sh (run_app): grava a jogada do Regis na vila do Spirit Tracks (estado _1), 60 s; menu e Agent pausados; no fim devolve os saves
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; G="Legend of Zelda, The - Spirit Tracks"; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; O=$D/st
. /mnt/SDCARD/teste_prep.sh
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json)
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
export DSFAST_ASYNCCPU=0
mkdir -p $O/antes; cp -p "$S/$G"* $O/antes/ || exit 1
cp "$S/${G}_1.dss" "$O/inicio.dss"; cp "$S/$G.dsv" "$O/inicio.dsv"; cp "$O/inicio.dss" "$S/${G}_10.dss"; sync
cd $N; rm -f $O/regis.ir dsfast.log
sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic --input-record '$O/regis.ir' \"\$1\"#" launch.sh > .grava_launch.sh
grep -q input-record .grava_launch.sh || { echo "lancador errado"; exit 1; }
sh .grava_launch.sh "/mnt/SDCARD/Roms/NDS/$G.nds" > $O/grava_saida.txt 2>&1 &
i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
i=0; while pidof drastic > /dev/null && [ $i -lt 65 ]; do sleep 1; i=$((i+1)); done
pidof drastic > /dev/null && kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
wait; cp dsfast.log $O/grava_dsfast.txt; rm -f .grava_launch.sh
cp -p $O/antes/* "$S/"; ls -la $O > $O/grava_ls.txt; sync

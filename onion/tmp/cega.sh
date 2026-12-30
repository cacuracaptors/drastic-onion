#!/bin/sh
# cega.sh (run_app): o Regis joga o mesmo save duas vezes, 40 s cada: 1) como esta (AUTO=1)  2) pulo regular (AUTO=3). Devolve saves e biblioteca no fim
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; G="${1:-Ultimate Spider-Man}"; E="${2:-$D/usm/inicio.dss}"; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; O=$D/cega
. /mnt/SDCARD/teste_prep.sh
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json)
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
rm -rf $O; mkdir -p $O/antes; cp -p "$S/$G"* $O/antes/ && cp -p $N/libs/libdsfast.so $N/config/drastic.cfg $O/ || exit 1
cd $N; sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#" launch.sh > .cega_launch.sh
volta() { trap - EXIT INT TERM; pidof drastic > /dev/null && kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done; cp -p $O/libdsfast.so libs/libdsfast.so; cp -p $O/drastic.cfg config/drastic.cfg; cp -p $O/antes/* "$S/"; rm -f .cega_launch.sh; for f in $O/antes/*; do cmp "$f" "$S/$(basename "$f")"; done > $O/cmp.txt 2>&1; sync; }
trap 'volta; exit' EXIT INT TERM
cp $D/libdsfast_e1.so libs/libdsfast.so
for m in 1 3; do
    sed "s/^screen_swap = .*/screen_swap = ${SW:-0}/; s/^hires_3d = .*/hires_3d = 1/" $O/drastic.cfg > config/drastic.cfg; cp "$E" "$S/${G}_10.dss"; sync; rm -f dsfast.log; export DSFAST_AUTO=$m
    sh .cega_launch.sh "/mnt/SDCARD/Roms/NDS/$G.nds" > $O/saida_$m.txt 2>&1 &
    i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
    i=0; while pidof drastic > /dev/null && [ $i -lt 45 ]; do sleep 1; i=$((i+1)); done
    pidof drastic > /dev/null && kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
    wait; cp dsfast.log $O/dsfast_$m.txt; sleep 2
done

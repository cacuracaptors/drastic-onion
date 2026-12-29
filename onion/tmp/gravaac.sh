#!/bin/sh
# gravaac.sh (run_app): grava a jogada do Regis no Animal Crossing (estado _0), 60 s; guarda a hora do relogio (o jogo usa); menu e Agent pausados; no fim devolve os saves
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; G="Animal Crossing - Wild World"; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; O=$D/ac
. /mnt/SDCARD/teste_prep.sh
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json)
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
export DSFAST_ASYNCCPU=0
mkdir -p $O/antes; cp -p "$S/$G"* $O/antes/ || exit 1
cp "$S/${G}_0.dss" "$O/inicio.dss"; cp "$S/$G.dsv" "$O/inicio.dsv"; cp "$O/inicio.dss" "$S/${G}_10.dss"; sync
cd $N; rm -f $O/regis.ir dsfast.log
sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic --input-record '$O/regis.ir' \"\$1\"#" launch.sh > .grava_launch.sh
grep -q input-record .grava_launch.sh || { echo "lancador errado"; exit 1; }
date "+%Y-%m-%d %H:%M:%S" > $O/hora.txt
sh .grava_launch.sh "/mnt/SDCARD/Roms/NDS/$G.nds" > $O/grava_saida.txt 2>&1 &
i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
i=0; while pidof drastic > /dev/null && [ $i -lt 65 ]; do sleep 1; i=$((i+1)); done
pidof drastic > /dev/null && kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
wait; cp dsfast.log $O/grava_dsfast.txt; cp -p "$S/${G}_10.dss" $O/fim_gravacao.dss; rm -f .grava_launch.sh
cp -p $O/antes/* "$S/"; for f in $O/antes/*; do cmp "$f" "$S/$(basename "$f")" || echo "DIFERENTE $f"; done > $O/grava_cmp.txt 2>&1; ls -la $O > $O/grava_ls.txt; sync

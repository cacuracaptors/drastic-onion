#!/bin/sh
# volta.sh (run_app): NOME=... LIB=... : uma rodada de cada save de jogos/, com a tela do 3D a vista (SO="01 02" escolhe; ALTA=0 baixa; DUR=s).
# Guarda antes os estados ATUAIS de TODOS os jogos e os ajustes; devolve e confere no fim (tambem se reaberto).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
B=$D/volta_bak; L=$D/logs/$NOME.txt; O=$D/logs/$NOME
[ -n "$NOME" ] || NOME=$(cat $D/volta_nome); echo "$NOME" > $D/volta_nome; L=$D/logs/$NOME.txt; O=$D/logs/$NOME; LIB=${LIB:-$NOME}; DUR=${DUR:-20}
cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 80 ]; do sleep 0.5; i=$((i+1)); done; pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
volta() { # devolve os estados do jogo em $B/jogo
    [ -f $B/jogo ] || return; g=$(cat $B/jogo); fecha
    rm -f "$S/${g}_10.dss"; for f in $B/est/*; do [ -f "$f" ] && { cp -p "$f" "$S/"; cmp "$f" "$S/$(basename "$f")" || echo "DIFERENTE: $f" >> $L; }; done
    for f in "$S/${g}_"*.dss; do [ -f "$f" ] && [ ! -f "$B/est/$(basename "$f")" ] && rm -f "$f"; done   # (os que o teste criou)
    sync; rm -f $B/est/* $B/jogo; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        volta
        cp -p $B/launch.sh launch.sh; cp -p $B/libs/* libs/; cp -p $B/settings.json resources/settings.json
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        sync; rm -rf $D/volta_bak_ok; mv $B $D/volta_bak_ok; echo "devolvido" >> $L
    fi
    rm -f .comp_launch.sh; echo "FIM $(date)" >> $L; sync; kill -CONT $TP_AG $TP_MENU 2> /dev/null
}
[ -f $B/completo ] && { echo "reaberto: so devolvendo" >> $L; devolve; exit 0; }
. /mnt/SDCARD/teste_prep.sh
rm -rf $B $O $L; mkdir -p $O $B/libs $B/config $B/est
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json); case "$v" in [0-9] | 1[0-9] | 20) ;; *) echo "sem volume" >> $L; exit 1 ;; esac
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
{ cp -p launch.sh resources/settings.json $B/ && cp -p libs/libSDL2-2.0.so.0 libs/libdsfast.so libs/libasound.so.2 libs/libdtr.so $B/libs/ && cp -p config/* config/.d* $B/config/; } || { echo "copia falhou: nada rodou" >> $L; exit 1; }
sync; touch $B/completo; sync; trap 'devolve; exit' EXIT INT TERM
echo "volume $v = $AC_VOL dB | $(date)" >> $L
CLK=1600
roda() { # alta swap jogo estado etiqueta
    fecha; rm -rf config; mkdir config; cp $D/padrao/drastic.cfg config/drastic.cfg; cp $D/padrao/settings.json resources/settings.json
    sed -i "s/^hires_3d = .*/hires_3d = $1/; s/^screen_swap = .*/screen_swap = $2/" config/drastic.cfg
    [ -n "$APERTA" ] && sed -i "s/\"hotkey\":0/\"hotkey\":${HK:-1}/" resources/settings.json   # (mt aperta SELECT como atalho)
    cp $B/libs/* libs/; cp $D/libdsfast_$LIB.so libs/libdsfast.so; echo $CLK > config/.dsfast_cpuclock
    sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#" $B/launch.sh > .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh || { echo "$5: lancador errado, parei" >> $L; exit 1; }
    cp "$4" "$S/$3_10.dss"; sync; rm -f dsfast.log $D/samples.bin
    DSFAST_AUTO=0 sh .comp_launch.sh "$R/$3.nds" > $O/$5_saida.txt 2>&1 &
    [ -n "$APERTA" ] && ( i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done; sleep 9; $D/${MT:-mt} "$APERTA" $O/$5_mt.png 4 > $O/$5_mt.txt 2>&1 ) &
    $D/medei 6 $DUR $O/$5_seg.txt > $O/$5.txt 2>&1
    som=$(awk '/LineOut/ {if (!p) {gsub(",", "", $8); print $8 "dB mudo " $6; p=1}}' /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null)
    dd if=/dev/fb0 of=/tmp/esc.fb bs=1228800 count=2 2> /dev/null
    pidof drastic > /dev/null && vivo=sim || vivo=NAO; fecha; wait
    $D/fb2png /tmp/esc.fb $O/$5.png; rm -f /tmp/esc.fb
    [ -f dsfast.log ] && cp dsfast.log $O/$5_dsfast.txt
    [ -f $D/samples.bin ] && { $D/perfil $D/samples.bin $D/samples_maps.txt $D/simb_esc.txt 16 > $O/$5_perfil.txt; rm -f $D/samples.bin $D/samples_maps.txt; }
    echo "$5 | $3 | som $som | vivo $vivo | $(cat $O/$5.txt)" >> $L; sync
    [ "$som" = "${AC_VOL}dB mudo $AC_MUTE" ] || { echo "PAREI: som errado" >> $L; exit 1; }
}
n=0
for e in $D/jogos/*_10.dss $D/sc_inicio.dss $D/tm/inicio.dss; do
    n=$((n+1)); g=$(basename "$e" _10.dss)
    case "$e" in *sc_inicio*) g="Tom Clancy's Splinter Cell - Chaos Theory" ;; */tm/*) g="TrackMania DS" ;; esac
    case " ${SO:-01 02 03 04 05 06 07 09 10 11 12 13 14 16 17 19 21 23 24} " in *" $(printf %02d $n) "*) ;; *) continue ;; esac
    [ -f "$R/$g.nds" ] || { echo "$n | sem ROM: $g" >> $L; continue; }
    for f in "$S/$g"*; do [ -f "$f" ] && { cp -p "$f" $B/est/ || { echo "copia falhou: $g" >> $L; exit 1; }; }; done
    sync; echo "$g" > $B/jogo; sync
    k=$(printf %02d $n)
    # a tela com o 3D de cada jogo (levantamento de 30/12); 15 e 18 nao tem 3D
    case $k in 02 | 03 | 09 | 10 | 15 | 17) sw=0 ;; *) sw=1 ;; esac
    [ -n "$OUTRA" ] && sw=$((1-sw))   # a outra tela
    roda ${ALTA:-1} $sw "$g" "$e" $k
    volta
done
exit 0

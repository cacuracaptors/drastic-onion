#!/bin/sh
# video.sh (run_app): jogadas do Regis para os videos do Reddit.
#   video.sh grava ["nome do jogo"]   o ultimo estado que ele criou (posicoes 0 a 9; so desse jogo, se dito): grava 60 s de botoes, confere repetindo uma vez
#   video.sh toca NN [espera]         repete a jogada NN para a camera, depois de 'espera' segundos (10); fecha sozinho
# Com os ajustes dele, menu e Agent pausados. Guarda saves, ajustes e config antes e devolve no fim (tambem se reaberto).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
V=$D/videos; B=$D/video_bak; L=$V/log.txt; mkdir -p $V; cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 40 ]; do sleep 0.5; i=$((i+1)); done
    pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha; echo 10 > /sys/class/input/event0/device/poll
    if [ -f $B/completo ]; then
        g=$(cat $B/jogo); for f in "$S/$g"*; do [ -f "$f" ] && [ ! -f "$B/est/$(basename "$f")" ] && rm -f "$f"; done
        ok=1; for f in $B/est/*; do cp -p "$f" "$S/"; cmp "$f" "$S/$(basename "$f")" >> $L 2>&1 || ok=0; done
        cp -p $B/settings.json resources/settings.json; rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        sync; echo "devolvido, tudo igual: $ok" >> $L; [ $ok = 1 ] && rm -rf $B
    fi
    rm -f .video_launch.sh; echo "FIM $(date)" >> $L; sync; kill -CONT $TP_AG $TP_MENU 2> /dev/null; }
[ -f $B/completo ] && { echo "reaberto: so devolvendo" >> $L; devolve; exit 0; }
echo "== $* | $(date)" >> $L
case "$1" in
grava)
    e=$(ls -t "$S" | grep "_${EST:-[0-9]}\.dss$" | { [ -n "$2" ] && grep -i -F "$2" || cat; } | head -1)
    [ -n "$e" ] || { echo "nenhum estado achado" >> $L; exit 1; }
    G=${e%_*.dss}; n=1; while [ -d $V/$(printf %02d $n) ]; do n=$((n+1)); done; J=$V/$(printf %02d $n) ;;
toca)
    J=$V/$2; [ -f $J/regis.ir ] || { echo "sem gravacao $2" >> $L; exit 1; }; G=$(cat $J/jogo.txt) ;;
*) exit 1 ;;
esac
ROM=; for x in nds zip 7z; do [ -f "$R/$G.$x" ] && { ROM="$R/$G.$x"; break; }; done; [ -n "$ROM" ] || { echo "sem ROM: $G" >> $L; exit 1; }
. /mnt/SDCARD/teste_prep.sh
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json); case "$v" in [0-9] | 1[0-9] | 20) ;; *) v=5 ;; esac
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
export DSFAST_ASYNCCPU=0           # sem isto a jogada desanda ao carregar uma fase
rm -rf $B; mkdir -p $B/est $B/config
{ cp -p resources/settings.json $B/ && cp -p config/* config/.d* $B/config/ && cp -p "$S/$G"* $B/est/ && echo "$G" > $B/jogo; } || { echo "copia falhou: nada mudou" >> $L; kill -CONT $TP_AG $TP_MENU; exit 1; }
sync; touch $B/completo; sync; trap 'devolve; exit' EXIT INT TERM
if [ $1 = grava ]; then
    mkdir -p $J/config; echo "$G" > $J/jogo.txt; cp "$S/$e" $J/inicio.dss; [ -f "$S/$G.dsv" ] && cp "$S/$G.dsv" $J/inicio.dsv
    cp -p resources/settings.json $J/; cp -p config/* config/.d* $J/config/
    h=$(date +%s); for f in $J/config/*.cfg; do sed -i "s/^use_rtc_custom_time = .*/use_rtc_custom_time = 1/; s/^rtc_custom_time = .*/rtc_custom_time = $h/; s/^rtc_system_time = .*/rtc_system_time = 0/" "$f"; done
    [ -n "$SWAP" ] && for f in $J/config/*.cfg; do sed -i "s/^screen_swap = .*/screen_swap = $SWAP/" "$f"; done
    echo "gravacao $(basename $J): $e" >> $L; sync
fi
quadro() { dd if=/proc/$(pidof drastic)/mem bs=4096 skip=33780 count=1 2> /dev/null | hexdump -n 4 -e '1/4 "%u"'; }
foto() { dd if=/dev/fb0 of=/tmp/$1.fb bs=1228800 count=2 2> /dev/null; quadro > $J/$1.txt; }
abre() { # record|playback segundos
    rm -rf config; mkdir config; cp -p $J/config/* $J/config/.d* config/; cp -p $J/settings.json resources/settings.json
    cp $J/inicio.dss "$S/${G}_10.dss"; [ -f $J/inicio.dsv ] && cp $J/inicio.dsv "$S/$G.dsv"; sync; rm -f dsfast.log
    sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic --input-$1 '$J/regis.ir' \"\$1\"#" launch.sh > .video_launch.sh
    grep -q "input-$1" .video_launch.sh && grep -q vol_fixo .video_launch.sh || { echo "lancador errado" >> $L; exit 1; }
    sh .video_launch.sh "$ROM" > $J/$1_saida.txt 2>&1 &
    i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done; }
menu() { [ -f $J/botoes.bin ] && $D/bt toca $(pidof drastic) $J/botoes.bin >> $J/bt_toca.txt 2>&1 & }
espera() { i=0; while pidof drastic > /dev/null && [ $i -lt $1 ]; do sleep 1; i=$((i+1)); done; }
if [ $1 = grava ]; then
    [ -n "$OLHA" ] && { for w in 0 1; do for f in $J/config/*.cfg; do sed -i "s/^screen_swap = .*/screen_swap = $w/" "$f"; done; abre record; espera 6; foto o$w; fecha; wait; $D/fb2png /tmp/o$w.fb $V/olha_$w.png; rm -f /tmp/o$w.fb; done; rm -rf $J; exit 0; }
    rm -f $J/regis.ir; abre record; $D/bt grava $(pidof drastic) $J/botoes.bin > $J/bt_grava.txt 2>&1 & espera 25; foto g1; espera 25; foto g2; espera 14; fecha; wait
    cp dsfast.log $J/grava_dsfast.txt; sync; sleep 2
    abre playback; menu; for k in 1 2; do espera 22; a=$(cat $J/g$k.txt); i=0; while [ $i -lt 300 ]; do q=$(quadro); [ "${q:-0}" -ge "$a" ] 2> /dev/null && break; sleep 0.05; i=$((i+1)); done; foto r$k; done; fecha; wait
    for k in g1 g2 r1 r2; do $D/fb2png /tmp/$k.fb $J/$k.png; rm -f /tmp/$k.fb; done
    echo "botoes: $(wc -c < $J/regis.ir) bytes; quadros das fotos g $(cat $J/g1.txt) $(cat $J/g2.txt), r $(cat $J/r1.txt) $(cat $J/r2.txt)" >> $L; cat $J/bt_grava.txt $J/bt_toca.txt >> $L
else
    sleep ${3:-10}; abre playback; menu; espera 64; fecha; wait; cp dsfast.log $J/toca_dsfast.txt
fi
grep -hE '^time:|speed of the game|frames not drawn' dsfast.log >> $L
exit 0

#!/bin/sh
# comp.sh (run_app, SO DEPOIS DO "feito"): DraStic padrao do RedOnion contra a 1.0 instalada, baixa e alta, mesmo clock (1600 e depois 1800), cada um
# com os ajustes de fabrica. Resultado: logs/u2.txt. Guarda antes os saves/ajustes ATUAIS dos 3 jogos e devolve no fim
# (tambem se for reaberto depois de um reinicio no meio).
PRIMEIRO=1; D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
MK="Ultimate Spider-Man"; ST="$MK"; GT="$MK"
B=$D/u2_bak; L=$D/logs/u2.txt; O=$D/logs/u2; CLKS=${CLKS:-1600 1800}
cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 80 ]; do sleep 0.5; i=$((i+1)); done; pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        cp -p $B/launch.sh launch.sh; cp -p $B/libs/* libs/; cp -p $B/settings.json resources/settings.json
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        for g in "$MK" "$ST" "$GT"; do rm -f "$S/${g}_10.dss" "$S/$g.dsv"; cp -p "$B/est/$g"* "$S/" || echo "ERRO ao devolver $g" >> $L; done
        sync; ok=1; for f in $B/est/*; do cmp "$f" "$S/$(basename "$f")" || { ok=0; echo "DIFERENTE: $f" >> $L; }; done
        [ $ok = 1 ] && { rm -rf $D/u2_bak_ok; mv $B $D/u2_bak_ok; echo "devolvido" >> $L; }
    fi
    rm -f .comp_launch.sh; echo "FIM $(date)" >> $L; sync; kill -CONT $TP_AG $TP_MENU 2> /dev/null
}
[ -f $B/completo ] && { echo "reaberto: so devolvendo" >> $L; devolve; exit 0; }
. /mnt/SDCARD/teste_prep.sh
rm -rf $B; [ -n "$PRIMEIRO" ] && rm -rf $O $L; mkdir -p $O $B/libs $B/config $B/est
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json); case "$v" in [0-9] | 1[0-9] | 20) ;; *) echo "sem volume" >> $L; exit 1 ;; esac
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
{ cp -p launch.sh resources/settings.json $B/ && cp -p libs/libSDL2-2.0.so.0 libs/libdsfast.so libs/libasound.so.2 libs/libdtr.so $B/libs/ && cp -p config/* config/.d* $B/config/ &&
  cp -p "$S/$MK"* $B/est/; } || { echo "copia falhou: nada rodou" >> $L; exit 1; }
sync; touch $B/completo; sync; trap 'devolve; exit' EXIT INT TERM
echo "clocks $CLKS MHz, volume $v = $AC_VOL dB | $(date)" >> $L
roda() { # quem(padrao|nosso) alta jogo estado gravacao etiqueta
    fecha; rm -rf config; mkdir config; cp $D/padrao/drastic.cfg config/drastic.cfg; cp $D/padrao/settings.json resources/settings.json
    [ -n "$TIPO" ] && { touch config/.dsfast_defaults; sed -i "s/^threaded_3d = .*/threaded_3d = 1/; s/^frameskip_type = .*/frameskip_type = $TIPO/; s/^frameskip_value = .*/frameskip_value = 1/" config/drastic.cfg; }
    [ -n "$SEMC" ] && sed -i "s/^disable_edge_marking = .*/disable_edge_marking = 1/" config/drastic.cfg
    sed -i "s/^hires_3d = .*/hires_3d = $2/; s/^screen_swap = .*/screen_swap = ${SWAP:-1}/" config/drastic.cfg
    if [ $1 = padrao ]; then cp $D/padrao/libs/* libs/; mv libs/libdsfast.so libs/.libdsfast_fora 2> /dev/null; sed "s/cpuclock 1500/cpuclock $CLK/" $D/padrao/launch.sh > .comp_launch.sh
    else rm -f libs/.libdsfast_fora; cp $B/libs/* libs/; cp $D/libdsfast_$X.so libs/libdsfast.so; echo $CLK > config/.dsfast_cpuclock; cp $B/launch.sh .comp_launch.sh; fi
    PB=; [ "$5" = x ] || PB="--input-playback '$5'"
    sed -i "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic $PB \"\$1\"#" .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh && { [ "$5" = x ] || grep -q input-playback .comp_launch.sh; } && grep -q "$CLK" .comp_launch.sh config/.dsfast_cpuclock 2> /dev/null || { echo "$6: lancador errado, parei" >> $L; exit 1; }
    cp "$4" "$S/$3_10.dss"; [ -n "$COMGRAV" ] && [ -f "$D/dsv_$3.dsv" ] && cp "$D/dsv_$3.dsv" "$S/$3.dsv"; sync; echo 3 > /proc/sys/vm/drop_caches; rm -f $D/samples.bin; rm -f dsfast.log
    sh .comp_launch.sh "$R/$3.nds" > $O/$6_saida.txt 2>&1 &
    [ -n "$FOTOS" ] && ( for t in $FOTOS; do sleep ${t%%:*}; dd if=/dev/fb0 of=$O/f_$6_${t##*:}.raw bs=1228800 count=2 2> /dev/null; done ) &
    $D/medei 6 ${DUR:-25} $O/$6_seg.txt > $O/$6.txt 2>&1
    som=$(awk '/LineOut/ {if (!p) {gsub(",", "", $8); print $8 "dB mudo " $6; p=1}}' /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null)
    dd if=/dev/fb0 of=$O/$6.fb bs=1228800 count=2 2> /dev/null
    pidof drastic > /dev/null && vivo=sim || vivo=NAO; tem=$([ -f dsfast.log ] && echo sim || echo nao); fecha; wait
    pll=$(grep -o "cpuclock[ =]*[0-9]*" $O/$6_saida.txt | tail -1)
    [ -f dsfast.log ] && cp dsfast.log $O/$6_dsfast.txt
    echo "$6 | som $som | vivo $vivo | $pll | $(cat $O/$6.txt)" >> $L; sync
    for q in $O/f_$6_*.raw; do [ -f "$q" ] && { $D/fb2png $q ${q%.raw}.png; rm -f $q; }; done
    [ "$som" = "${AC_VOL}dB mudo $AC_MUTE" ] || { echo "PAREI: som errado" >> $L; exit 1; }
    rm -f libs/.libdsfast_fora
}
CLK=1600
info() { echo "    $(grep -o 'emulation per frame: .*' $O/$1_dsfast.txt) | $(grep 'by emulation time' $O/$1_dsfast.txt) | $(grep 'frames not drawn' $O/$1_dsfast.txt) | $(grep '^3D drawing' $O/$1_dsfast.txt) | cpu $(sed -n 's/.*is waiting): \([0-9]*\) us/\1/p' $O/$1_dsfast.txt)" >> $L; }
CLK=1600; k=${LETRA:-a}
grv() { [ -n "$COMGRAV" ] && [ -f "$D/grav_$1.ir" ] && echo "$D/grav_$1.ir" || echo x; }
est() { [ -f "$D/estado_$1.dss" ] && echo "$D/estado_$1.dss" || echo "$D/jogos/$1_10.dss"; }
um() { case " $SW0 " in *" ${k}$2 "*) SWAP=0 ;; *) SWAP=1 ;; esac
    [ -n "$SOFOTO" ] && { X=$VELHA; roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_foto; $D/fb2png $O/${k}$2_foto.fb $O/${k}$2.png; rm -f $O/*.fb; return; }
    X=$NOVA
    if [ -n "$CONF" ]; then   # so a conferencia pedida: CONF="DSFAST_SAME=2" FILTRO="3D bins the same"
        [ -n "$SEMCONF" ] || { export $CONF; roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_chk; unset ${CONF%%=*}; $D/fb2png $O/${k}$2_chk.fb $O/${k}$2.png; rm -f $O/*.fb; info ${k}$2_chk
        echo "$1: $(grep "$FILTRO" $O/${k}$2_chk_dsfast.txt)" >> $L; }; [ -n "$SOCONF" ] && return
        for X in $VELHA $NOVA $NOVA $VELHA; do nr=$((nr+1)); roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_${X}_$nr; info ${k}$2_${X}_$nr; rm -f $O/*.fb; done; return
    fi
    export DSFAST_L2X=2; roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_l2x; unset DSFAST_L2X; $D/fb2png $O/${k}$2_l2x.fb $O/${k}$2.png
    export DSFAST_K2D=2; roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_k2d; unset DSFAST_K2D; rm -f $O/*.fb
    for q in l2x k2d; do echo "$1 $q: $(grep -hE '2D kept while|high-res lines|translucent 3D put' $O/${k}$2_${q}_dsfast.txt | grep -oE 'compared.*|all 3D.*|because.*|here: .*' | tr '\n' ' ')" >> $L; done
    for X in $VELHA $NOVA $NOVA $VELHA; do nr=$((nr+1)); roda nosso 1 "$1" "$(est "$1")" "$(grv "$1")" ${k}$2_${X}_$nr; info ${k}$2_${X}_$nr; rm -f $O/*.fb; done; }
COMGRAV=1; FOTOS="10:a 10:b"; cp $D/usm/inicio.dsv "$D/dsv_Ultimate Spider-Man.dsv"; G="Ultimate Spider-Man"; X=s5; SWAP=0; E=$D/usm/inicio.dss; I=$D/usm/regis.ir; DUR=26
v() { roda nosso $1 "$G" $E $I $2; info $2; rm -f $O/$2.fb; }   # alta etiqueta
export DSFAST_ASYNCCPU=0
X=e1; TIPO=2; export DSFAST_AUTO
for c in 18 16; do CLK=${c}00
    DSFAST_AUTO=1; v 1 a1_$c; DSFAST_AUTO=3; v 1 a3_$c; v 1 a3b_$c; DSFAST_AUTO=1; v 1 a1b_$c
done
CLK=1800; TIPO=0; DSFAST_AUTO=0; SEMC=1; v 1 semcont_18; SEMC=; v 1 comcont_18
exit 0

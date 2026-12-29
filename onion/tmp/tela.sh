#!/bin/sh
# comp.sh (run_app, SO DEPOIS DO "feito"): DraStic padrao do RedOnion contra a 1.0 instalada, baixa e alta, mesmo clock (1600 e depois 1800), cada um
# com os ajustes de fabrica. Resultado: logs/te.txt. Guarda antes os saves/ajustes ATUAIS dos 3 jogos e devolve no fim
# (tambem se for reaberto depois de um reinicio no meio).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
MK="Mario Kart DS"; ST="Legend of Zelda, The - Spirit Tracks"; GT="Super Mario 64 DS"; CASOS=${CASOS:-nosso_1 nosso_0 rc1_1 padrao_0 padrao_1}
B=$D/te_bak; L=$D/logs/te.txt; O=$D/logs/te; CLKS=${CLKS:-1600 1800}
cd $N || exit 1; QUADROS="18700 19300 19900 20500 21100 21700"
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 80 ]; do sleep 0.5; i=$((i+1)); done; pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        cp -p $B/launch.sh launch.sh; cp $D/menu_bak4/libs/libdsfast.so $B/libs/; cp -p $B/libs/* libs/; cp -p $B/settings.json resources/settings.json
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        for g in "$MK" "$ST" "$GT"; do rm -f "$S/${g}_10.dss"; cp -p "$B/est/$g"* "$S/" || echo "ERRO ao devolver $g" >> $L; done
        sync; ok=1; for f in $B/est/*; do cmp "$f" "$S/$(basename "$f")" || { ok=0; echo "DIFERENTE: $f" >> $L; }; done
        [ $ok = 1 ] && { rm -rf $D/te_bak_ok; mv $B $D/te_bak_ok; echo "devolvido" >> $L; }
    fi
    rm -f .comp_launch.sh; echo "FIM $(date)" >> $L; sync; kill -CONT $TP_AG $TP_MENU 2> /dev/null
}
[ -f $B/completo ] && { echo "reaberto: so devolvendo" >> $L; devolve; exit 0; }
. /mnt/SDCARD/teste_prep.sh
rm -rf $B $O $L; mkdir -p $O $B/libs $B/config $B/est
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json); case "$v" in [0-9] | 1[0-9] | 20) ;; *) echo "sem volume" >> $L; exit 1 ;; esac
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
{ cp -p launch.sh resources/settings.json $B/ && cp -p libs/libSDL2-2.0.so.0 libs/libdsfast.so libs/libasound.so.2 libs/libdtr.so $B/libs/ && cp -p config/* config/.d* $B/config/ &&
  cp -p "$S/$MK"* "$S/$ST"* "$S/$GT"* $B/est/; } || { echo "copia falhou: nada rodou" >> $L; exit 1; }
sync; touch $B/completo; sync; trap 'devolve; exit' EXIT INT TERM
echo "clocks $CLKS MHz, volume $v = $AC_VOL dB | $(date)" >> $L
roda() { # quem(padrao|nosso) alta jogo estado gravacao etiqueta
    fecha; rm -rf config; mkdir config; cp $D/padrao/drastic.cfg config/drastic.cfg; cp $D/padrao/settings.json resources/settings.json; sed -i 's/"mode":[0-9]*/"mode":3/; s/"overlay":[0-9]*/"overlay":99/' resources/settings.json
    sed -i "s/^hires_3d = .*/hires_3d = $2/; s/^screen_swap = .*/screen_swap = 0/" config/drastic.cfg
    if [ $1 = rc1 ]; then rm -f libs/.libdsfast_fora; cp $D/rc1/libs/* libs/; echo $CLK > config/.dsfast_cpuclock; cp $D/rc1/launch.sh .comp_launch.sh; elif [ $1 = padrao ]; then cp $D/padrao/libs/* libs/; mv libs/libdsfast.so libs/.libdsfast_fora 2> /dev/null; sed "s/cpuclock 1500/cpuclock $CLK/" $D/padrao/launch.sh > .comp_launch.sh
    else rm -f libs/.libdsfast_fora; cp $B/libs/* libs/; echo $CLK > config/.dsfast_cpuclock; cp $B/launch.sh .comp_launch.sh; fi
    PB=; [ $5 = x ] || PB="--input-playback '$5'"
    sed -i "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic $PB \"\$1\"#" .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh && { [ $5 = x ] || grep -q input-playback .comp_launch.sh; } && grep -q "$CLK" .comp_launch.sh config/.dsfast_cpuclock 2> /dev/null || { echo "$6: lancador errado, parei" >> $L; exit 1; }
    cp "$4" "$S/$3_10.dss"; sync; echo 3 > /proc/sys/vm/drop_caches; rm -f dsfast.log
    sh .comp_launch.sh "$R/$3.nds" > $O/$6_saida.txt 2>&1 & LP=$!
    $D/passo BKIP 02331414 58 $O/$6_p.txt > $O/$6.txt 2>&1
    pll="clock $(cpuclock 2>&1 | tr "\n" " ")"
    som=$(awk '/LineOut/ {if (!p) {gsub(",", "", $8); print $8 "dB mudo " $6; p=1}}' /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null)
    dd if=/dev/fb0 of=$O/$6.fb bs=1228800 count=2 2> /dev/null
    pidof drastic > /dev/null && vivo=sim || vivo=NAO; tem=$([ -f dsfast.log ] && echo sim || echo nao); fecha; wait $LP; awk '{ if (NR>1 && ($3!=x || $5!=z)) { d=$2-n; if (n && d<=8) { s+=d; k++; h[d]++ } n=$2 } if ($6!=p) f++; p=$6; x=$3; z=$5 } END { printf "passos %d, quadros por passo %.3f:", k, s/k; for (i=0;i<9;i++) printf " %d=%d", i, h[i]; printf "; trocas %d em %.1f s; quadros %d", f, $1/1e6, $2 }' $O/$6_p.txt > $O/$6.txt
    [ -f dsfast.log ] && cp dsfast.log $O/$6_dsfast.txt
    echo "$6 | som $som | vivo $vivo | $pll | $(cat $O/$6.txt)" >> $L; sync
    [ "$som" = "${AC_VOL}dB mudo $AC_MUTE" ] || { echo "PAREI: som errado" >> $L; exit 1; }
    rm -f libs/.libdsfast_fora
}
CLK=1800; export DSFAST_ASYNCCPU=0; cp $D/libdsfast_cpu.so $B/libs/libdsfast.so
export DSFAST_TELA=1
for x in ${CASOS2:-1_base 1_pair0 1_rep 1_hold0 1_ovl0 1_tudo0 0_base}; do a=${x%_*}
    unset DSFAST_PAIR DSFAST_REP DSFAST_HOLD DSFAST_OVL
    case ${x#*_} in pair0) export DSFAST_PAIR=0 ;; rep) export DSFAST_REP=1 ;; hold0) export DSFAST_HOLD=0 ;; ovl0) export DSFAST_OVL=0 ;; tudo0) export DSFAST_PAIR=0 DSFAST_REP=1 DSFAST_HOLD=0 ;; esac
    rm -f tela.txt; roda nosso $a "$ST" "$D/st/inicio.dss" $D/st/regis.ir st_$x; mv tela.txt $O/${x}_tela.txt; sh $D/telasum.sh $O/${x}_tela.txt $x >> $L; done
exit 0

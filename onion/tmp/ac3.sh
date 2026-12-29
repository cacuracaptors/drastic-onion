#!/bin/sh
# comp.sh (run_app, SO DEPOIS DO "feito"): DraStic padrao do RedOnion contra a 1.0 instalada, baixa e alta, mesmo clock (1600 e depois 1800), cada um
# com os ajustes de fabrica. Resultado: logs/ac3.txt. Guarda antes os saves/ajustes ATUAIS dos 3 jogos e devolve no fim
# (tambem se for reaberto depois de um reinicio no meio).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
MK="Mario Kart DS"; ST="Legend of Zelda, The - Spirit Tracks"; GT="Animal Crossing - Wild World"
B=$D/ac3_bak; L=$D/logs/ac3.txt; O=$D/logs/ac3; CLKS=${CLKS:-1600 1800}
cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 80 ]; do sleep 0.5; i=$((i+1)); done; pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        cp -p $B/launch.sh launch.sh; cp -p $B/libs/* libs/; cp -p $B/settings.json resources/settings.json
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        GT="Animal Crossing - Wild World"; for g in "$MK" "$ST" "$GT"; do rm -f "$S/${g}_10.dss"; cp -p "$B/est/$g"* "$S/" || echo "ERRO ao devolver $g" >> $L; done
        sync; ok=1; for f in $B/est/*; do cmp "$f" "$S/$(basename "$f")" || { ok=0; echo "DIFERENTE: $f" >> $L; }; done
        [ $ok = 1 ] && { rm -rf $D/ac3_bak_ok; mv $B $D/ac3_bak_ok; echo "devolvido" >> $L; }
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
roda() { # quem(padrao|nosso|rastro) alta etiqueta foto
    fecha; lv=$(awk '/avail/{getline; if ($1=="0") {print $3; exit}}' /proc/mi_modules/mi_sys_mma/mma_heap_name0); [ $((0x$lv)) -ge 6291456 ] || { echo "PAREI: pouca memoria de video ($lv)" >> $L; exit 1; }
    rm -rf config; mkdir config; cp $D/padrao/drastic.cfg config/drastic.cfg; cp $D/padrao/settings.json resources/settings.json
    sed -i "s/^hires_3d = .*/hires_3d = $2/; s/^screen_swap = .*/screen_swap = 0/" config/drastic.cfg
    if [ $1 = padrao ]; then cp $D/padrao/libs/* libs/; mv libs/libdsfast.so libs/.libdsfast_fora 2> /dev/null; sed "s/cpuclock 1500/cpuclock $CLK/" $D/padrao/launch.sh > .comp_launch.sh
    else rm -f libs/.libdsfast_fora; cp $B/libs/* libs/; [ $1 = rastro ] && cp $D/libdsfast_rastro.so libs/libdsfast.so; echo $CLK > config/.dsfast_cpuclock; cp $B/launch.sh .comp_launch.sh; fi
    sed -i "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic --input-playback '$D/ac/regis.ir' \"\$1\"#" .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh && grep -q input-playback .comp_launch.sh && grep -q "$CLK" .comp_launch.sh config/.dsfast_cpuclock 2> /dev/null || { echo "$3: lancador errado, parei" >> $L; exit 1; }
    P=$D/ac; [ -n "$OUTRO" ] && P=$D/ac_st; cp $P/inicio.dss "$S/${GT}_10.dss"; cp $P/inicio.dsv "$S/$GT.dsv"; sync; echo 3 > /proc/sys/vm/drop_caches; rm -f dsfast.log rastro.txt
    [ -n "$OUTRO" ] && sed -i "s# --input-playback '[^']*'##" .comp_launch.sh; sh .comp_launch.sh "$R/$GT.nds" > $O/$3_saida.txt 2>&1 & LP=$!
    if [ -n "$4" ]; then
        i=0; while ! pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done; sleep 3
        for k in 0 1 2 3 4 5 6 7 8 9; do dd if=/dev/fb0 of=$O/$3_$k.fb bs=1228800 count=1 2> /dev/null; sleep 6; done
    else $D/medeq 2 58 $O/$3_seg.txt > $O/$3.txt 2>&1; fi
    som=$(awk '/LineOut/ {if (!p) {gsub(",", "", $8); print $8 "dB mudo " $6; p=1}}' /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null)
    pidof drastic > /dev/null && vivo=sim || vivo=NAO; fecha; wait $LP
    [ -f dsfast.log ] && [ $1 != padrao ] && cp dsfast.log $O/$3_dsfast.txt; [ -f rastro.txt ] && mv rastro.txt $O/$3_rastro.txt
    cp "$S/${GT}_10.dss" $O/$3_fim.dss
    echo "$3 | som $som | vivo $vivo | $(cat $O/$3.txt 2> /dev/null)" >> $L; sync
    [ "$som" = "${AC_VOL}dB mudo $AC_MUTE" ] || { echo "PAREI: som errado" >> $L; exit 1; }
    rm -f libs/.libdsfast_fora
}
export DSFAST_ASYNCCPU=0 DSFAST_TELA=1
for n in 1 2; do for CLK in 1600 1800; do for x in base tres; do unset DSFAST_THREE; [ $x = tres ] && export DSFAST_THREE=1
    e=${x}_${CLK}_$n; roda rastro 1 $e; rm -f $O/${e}_fim.dss
    echo "    $(grep -o 'emulation per frame: .*' $O/${e}_dsfast.txt) | $(grep 'by emulation time' $O/${e}_dsfast.txt) | $(grep -o 'in pairs (30 fps) [0-9]*, wrong guess [0-9]*' $O/${e}_dsfast.txt)" >> $L; done; done; done
unset DSFAST_THREE DSFAST_TELA; CLK=1600
mkdir -p $D/ac_st; cp $D/auto_st.dss $D/ac_st/inicio.dss; cp "$B/est/$ST.dsv" $D/ac_st/inicio.dsv; GT="$ST"; OUTRO=1
roda padrao 0 st_padrao_baixa; roda nosso 0 st_nosso_baixa; roda nosso 1 st_nosso_alta; rm -f $O/*_fim.dss
exit 0

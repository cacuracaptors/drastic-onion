#!/bin/sh
# comp.sh (run_app, SO DEPOIS DO "feito"): DraStic padrao do RedOnion contra a 1.0 instalada, baixa e alta, mesmo clock (1600 e depois 1800), cada um
# com os ajustes de fabrica. Resultado: logs/abre.txt. Guarda antes os saves/ajustes ATUAIS dos 3 jogos e devolve no fim
# (tambem se for reaberto depois de um reinicio no meio).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
MK="Mario Kart DS"; ST="Legend of Zelda, The - Spirit Tracks"; GT="Grand Theft Auto - Chinatown Wars"
B=$D/abre_bak; L=$D/logs/abre.txt; O=$D/logs/abre; CLKS=${CLKS:-1600 1800}
cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 80 ]; do sleep 0.5; i=$((i+1)); done; pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        cp -p $B/launch.sh launch.sh; cp -p $B/libs/* libs/; cp -p $B/settings.json resources/settings.json
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        for g in "$MK" "$ST" "$GT"; do rm -f "$S/${g}_10.dss"; cp -p "$B/est/$g"* "$S/" || echo "ERRO ao devolver $g" >> $L; done
        sync; ok=1; for f in $B/est/*; do cmp "$f" "$S/$(basename "$f")" || { ok=0; echo "DIFERENTE: $f" >> $L; }; done
        [ $ok = 1 ] && { rm -rf $D/abre_bak_ok; mv $B $D/abre_bak_ok; echo "devolvido" >> $L; }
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
quadro() { dd if=/proc/$1/mem bs=4096 skip=33780 count=1 2> /dev/null | hexdump -n 4 -e '1/4 "%u"'; }
raiox() { # pid: onde cada thread esta parada
    for t in /proc/$1/task/*; do echo "--- $(basename $t) $(cat $t/comm) | $(sed -n 's/^State:[ \t]*//p' $t/status) | wchan $(cat $t/wchan 2>&1) | syscall $(cat $t/syscall 2>&1)"; cat $t/stack 2> /dev/null; done
    echo "== outros parados em D"; for p in /proc/[0-9]*; do grep -q "State:.*D" $p/status 2> /dev/null && echo "$p $(cat $p/comm) $(cat $p/wchan)"; done
    echo "== maps"; cat /proc/$1/maps; echo "== dmesg"; dmesg | tail -60; free; cat /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null | head -40
}
heap() { awk '/avail/{getline; if ($1=="0") {print "livre " $3; exit}}' /proc/mi_modules/mi_sys_mma/mma_heap_name0; awk '$3=="1" && /app-mmaAlloc/{n++} END {print "blocos " n+0}' /proc/mi_modules/mi_sys_mma/mma_heap_name0; }
abre() { # quem numero
    h1=$(heap | tr '\n' ' ')
    rm -rf config; mkdir config; cp $D/padrao/drastic.cfg config/drastic.cfg; cp $D/padrao/settings.json resources/settings.json
    sed -i "s/^hires_3d = .*/hires_3d = 1/; s/^screen_swap = .*/screen_swap = 0/" config/drastic.cfg
    if [ $1 = padrao ]; then cp $D/padrao/libs/* libs/; mv libs/libdsfast.so libs/.libdsfast_fora 2> /dev/null; sed "s/cpuclock 1500/cpuclock 1800/" $D/padrao/launch.sh > .comp_launch.sh
    else rm -f libs/.libdsfast_fora; cp $B/libs/* libs/; echo 1800 > config/.dsfast_cpuclock; cp $B/launch.sh .comp_launch.sh; fi
    sed -i "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#; s#./drastic \"\$1\"#./drastic --input-playback '$D/mkds_regis_1911.ir' \"\$1\"#" .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh && grep -q input-playback .comp_launch.sh || { echo "lancador errado, parei" >> $L; exit 1; }
    cp $D/MKDS_10_backup.dss "$S/${MK}_10.dss"; sync; rm -f dsfast.log
    [ $(($2 % 2)) = 0 ] && echo 3 > /proc/sys/vm/drop_caches
    DSFAST_ASYNCCPU=0 sh .comp_launch.sh "$R/$MK.nds" > $O/saida.txt 2>&1 &
    j=0; q=0; while [ $j -lt 60 ]; do sleep 0.5; j=$((j+1)); p=$(pidof drastic); [ -n "$p" ] && q=$(quadro $p); [ "${q:-0}" -gt 60 ] 2> /dev/null && [ "$q" -lt 4000000000 ] && break; done
    if [ $j -ge 60 ]; then trava $1 $2 abrir; fi
    sleep 3; q2=$(quadro $(pidof drastic)); [ "$q2" -gt "$q" ] 2> /dev/null || trava $1 $2 "jogar ($q $q2)"
    kill -TERM $(pidof drastic); k=0; while pidof drastic > /dev/null && [ $k -lt 60 ]; do sleep 0.5; k=$((k+1)); done
    pidof drastic > /dev/null && trava $1 $2 fechar
    wait; echo "$2 $1: abriu em $((j/2)) s, fechou em $((k/2)) s | antes $h1| depois $(heap | tr '\n' ' ')" >> $L; sync
}
trava() {
    p=$(pidof drastic); echo "*** TRAVOU: $1, vez $2, ao $3, pid $p $(date)" >> $L; sync
    cp /proc/mi_modules/mi_sys_mma/mma_heap_name0 $O/heap.txt; ps > $O/ps.txt; raiox $p > $O/raiox.txt 2>&1; cp $O/saida.txt $O/saida_trava.txt; sync
    trap - EXIT INT TERM; kill -CONT $TP_AG $TP_MENU; echo "deixado como esta para olhar; rodar de novo so devolve" >> $L; sync; exit 1
}
n=1; while [ $n -le ${VEZES:-40} ]; do abre nosso $n; abre padrao $n; n=$((n+1)); done
echo "NENHUMA TRAVA em $((n-1)) aberturas de cada" >> $L
exit 0

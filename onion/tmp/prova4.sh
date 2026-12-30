#!/bin/sh
# prova4.sh (run_app): a mesma sequencia da prova.sh, repetida; se a 1.0 travar fica como esta para olhar. Prova da atualizacao RC1 -> 1.0 no aparelho. Instala a RC1, muda ajustes, joga, passa o zip da 1.0 por cima,
# compara arquivo por arquivo e abre o jogo com a 1.0 no estado que a RC1 gravou. Devolve tudo no fim (tambem se reaberto).
D=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; R=/mnt/SDCARD/Roms/NDS
B=$D/prova_bak; O=$D/logs/prova4; L=$O/log.txt; G="Mario Kart DS"
export PATH=/mnt/SDCARD/.tmp_update/bin:$PATH
cd $N || exit 1
fecha() { if pidof drastic > /dev/null; then kill -TERM $(pidof drastic); i=0; while pidof drastic > /dev/null && [ $i -lt 60 ]; do sleep 0.5; i=$((i+1)); done
    pidof drastic > /dev/null && { echo "TRAVADO ao fechar" >> $L; kill -9 $(pidof drastic); sleep 2; }; fi; }
devolve() {
    trap - EXIT INT TERM; fecha
    if [ -f $B/completo ]; then
        cp -p $B/launch.sh launch.sh; cp -p $B/settings.json resources/settings.json
        for f in libs/*; do [ -f "$B/$f" ] || rm -f "$f"; done; cp -p $B/libs/* libs/
        for f in resources/lang/*; do [ -f "$B/lang/$(basename "$f")" ] || rm -f "$f"; done; cp -p $B/lang/* resources/lang/
        rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/
        cmp -s $B/usrcheat.dat usrcheat.dat || cp -p $B/usrcheat.dat usrcheat.dat
        for f in "$S/$G"*; do [ -f "$f" ] && [ ! -f "$B/est/$(basename "$f")" ] && rm -f "$f"; done; cp -p $B/est/* "$S/"
        sync; ok=1
        for f in $B/est/*; do cmp "$f" "$S/$(basename "$f")" >> $L 2>&1 || ok=0; done
        for f in $B/libs/*; do cmp "$f" "libs/$(basename "$f")" >> $L 2>&1 || ok=0; done
        cmp $B/launch.sh launch.sh >> $L 2>&1 || ok=0; cmp $B/settings.json resources/settings.json >> $L 2>&1 || ok=0
        echo "devolvido, tudo igual ao de antes: $ok" >> $L
        [ $ok = 1 ] && rm -rf $B
    fi
    rm -f .comp_launch.sh; echo "FIM $(date)" >> $L; sync; kill -CONT $TP_AG $TP_MENU 2> /dev/null
}
[ -f $B/completo ] && { echo "reaberto: so devolvendo" >> $L; devolve; exit 0; }
. /mnt/SDCARD/teste_prep.sh
rm -rf $B $O; mkdir -p $O $B/libs $B/lang $B/config $B/est
v=$(sed -n 's/.*"vol":[^0-9]*\([0-9]*\).*/\1/p' /appconfigs/system.json); case "$v" in [0-9] | 1[0-9] | 20) ;; *) echo "sem volume" >> $L; exit 1 ;; esac
export AC_VOL=$(awk -v v=$v 'BEGIN { d = 48 * log(1 + v) / log(10) - 60; printf "%d", (d < 0 ? d - 0.5 : d + 0.5) }') AC_MUTE=0; [ "$v" = 0 ] && export AC_MUTE=1
{ cp -p launch.sh resources/settings.json usrcheat.dat $B/ && cp -p libs/* $B/libs/ && cp -p resources/lang/* $B/lang/ && cp -p config/* config/.d* $B/config/ && cp -p "$S/$G"* $B/est/; } ||
    { echo "copia falhou: nada mudou" >> $L; exit 1; }
sync; touch $B/completo; sync; trap 'devolve; exit' EXIT INT TERM
echo "inicio $(date) volume $v" >> $L
soma() { ( cd /mnt/SDCARD; find Emu/NDS -type f ! -path "*/unzip_cache/*" ! -name .comp_launch.sh ! -name "dsfast*.bin" ! -name "dsfast_*.txt" ! -name dsfast.log; find Saves/CurrentProfile/states/Drastic -type f ) | sort |
    while read -r f; do md5sum "/mnt/SDCARD/$f"; done; }
quadro() { dd if=/proc/$1/mem bs=4096 skip=33780 count=1 2> /dev/null | hexdump -n 4 -e '1/4 "%u"'; }
preta() { [ "$(dd if=/dev/fb0 bs=1228800 count=3 2> /dev/null | tr -d '\000\377' | head -c 2000 | wc -c)" -lt 2000 ]; }
trava() { # quem, vez, o que
    p=$(pidof drastic); echo "*** $1, vez $2: $3 | pid $p | $(date)" >> $L; sync
    { for t in /proc/$p/task/*; do echo "== $(basename $t) $(cat $t/comm) | $(sed -n 's/^State:[ \t]*//p' $t/status) | syscall $(cat $t/syscall 2>&1)"; cut -d' ' -f14,15,39 $t/stat; done
      sleep 2; echo "-- 2 s depois"; for t in /proc/$p/task/*; do echo "$(basename $t) $(cut -d' ' -f3,14,15 $t/stat)"; done; cat /proc/$p/maps; dmesg | tail -40; free; cat /proc/mi_modules/mi_sys_mma/mma_heap_name0; } > $O/raiox.txt 2>&1
    trap - EXIT INT TERM; kill -CONT $TP_AG; echo "deixado como esta para olhar; rodar de novo so devolve" >> $L; sync; exit 1; }

abre() { # rc1|v10 vez segundos
    sed "s#^\. /mnt/SDCARD/.tmp_update/script/stop_audioserver.sh#. $D/vol_fixo.sh#" launch.sh > .comp_launch.sh
    grep -q vol_fixo.sh .comp_launch.sh || { echo "$1: lancador errado, parei" >> $L; exit 1; }
    rm -f dsfast.log; sh .comp_launch.sh "$R/$G.nds" > $O/$1_saida.txt 2>&1 &
    sleep 9; p=$(pidof drastic); q=$(quadro $p); sleep 2; q2=$(quadro $p); r="quadro $q $q2"
    preta && trava $1 $2 "tela preta ($r)"
    [ "$q2" -gt "$q" ] 2> /dev/null || trava $1 $2 "parado ($r)"
    sleep $3; kill -TERM $(pidof drastic); k=0; while pidof drastic > /dev/null && [ $k -lt 30 ]; do sleep 0.5; k=$((k+1)); done
    pidof drastic > /dev/null && trava $1 $2 "nao fecha"
    wait; echo "$2 $1: certo ($r), fechou $((k/2)) s | $(grep 'asked by' dsfast.log)" >> $L; sync; }
n=1; while [ $n -le ${VEZES:-5} ]; do
rm -rf config; mkdir config; cp -p $B/config/* $B/config/.d* config/; cp -p $B/settings.json resources/settings.json
rm -f libs/dsfast_update.sh libs/cacert.pem resources/lang/french resources/lang/portuguese_br
[ -d $D/lang_antes ] && cp $D/lang_antes/* resources/lang/
7z x -y -o/mnt/SDCARD $D/rc1_oficial.zip > $O/7z_rc1.txt 2>&1 || { echo "RC1: 7z falhou" >> $L; exit 1; }
grep -v -E '"(hd_textures|pen_slow|pen_accel|auto_save|small_hires|small_size)"' resources/settings.json |
    sed 's/"fast_forward":6,/"fast_forward":6/; s/"xv":[0-9]*/"xv":45000/; s/"alt":[0-9]*/"alt":5/; s/"lang":"[a-z_]*"/"lang":"spanish_sp"/; s/"pen":[0-9]*/"pen":1/' > /tmp/s.json
jq . /tmp/s.json > /dev/null 2>&1 || { echo "settings.json de teste invalido" >> $L; exit 1; }
cp /tmp/s.json resources/settings.json
sed -i 's/^hires_3d = .*/hires_3d = 1/; s/^screen_swap = .*/screen_swap = 0/; s/^frameskip_type = .*/frameskip_type = 1/; s/^frameskip_value = .*/frameskip_value = 1/' config/drastic.cfg
echo 1700 > config/.dsfast_cpuclock

cp $D/MKDS_10_backup.dss "$S/${G}_10.dss"; sync; abre rc1 $n 14
soma > $O/antes.txt
7z x -y -o/mnt/SDCARD $D/dsfast_1.0.zip > $O/7z_10.txt 2>&1 || { echo "1.0: 7z falhou" >> $L; exit 1; }; sync
soma > $O/depois.txt; cp resources/settings.json $O/ajustes_rc1.json
abre v10 $n 4
diff $O/ajustes_rc1.json resources/settings.json > $O/ajustes_dif.txt; echo "ajustes que mudaram ao jogar na 1.0: $(cat $O/ajustes_dif.txt | tr -d '\n')" >> $L
n=$((n+1)); done
exit 0

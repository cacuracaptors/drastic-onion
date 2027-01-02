# MinUI simulado no RedOnion
T=/mnt/SDCARD/drastic_teste; R=$T/mu; O=$T/logs/mu.txt; K=/mnt/SDCARD/.tmp_update/bin/sendkeys; : > $O
B=/mnt/SDCARD/.tmp_update; mkdir -p $R/bin
if [ ! -d $R/Emus ]; then LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$B/lib:$B/lib/parasyte $B/bin/7z x -y -o$R $T/mu.zip >/dev/null; fi
P=$R/Emus/miyoomini/NDS.pak
sed -i 's#"states":.*#"states":"\\/mnt\\/SDCARD\\/drastic_teste\\/mu\\/Saves\\/NDS",#' $P/drastic/resources/settings.json
cp $T/mu_overclock $R/bin/overclock.elf; printf '#!/bin/sh\necho "TELA: $1"\n' > $R/bin/say.elf; chmod 755 $R/bin/*
KM=$(pidof keymon); kill -STOP $KM
fim() { i=0; while [ $i -lt 90 ]; do $K 200 1, 200 0; i=$((i+1)); done; kill -CONT $KM; killall -9 audioserver 2>/dev/null; }
trap 'fim; exit' TERM INT
foto() { dd if=/dev/fb0 of=$T/logs/mu_$1.raw bs=614400 count=6 2>/dev/null; cat /sys/class/graphics/fb0/pan > $T/logs/mu_$1.pan; }
roda() {
 env -i SDCARD_PATH=$R USERDATA_PATH=$R/.userdata/miyoomini LOGS_PATH=$R/.userdata/miyoomini/logs IS_PLUS=true MY_MODEL=MY354 PLATFORM=miyoomini CPU_SPEED_PERF=1488000 LD_PRELOAD=/customer/lib/libpadsp.so LD_LIBRARY_PATH=/customer/lib PATH=$R/bin:/usr/bin:/usr/sbin:/bin:/sbin $P/launch.sh "/mnt/SDCARD/Roms/NDS/Mario Kart DS.nds"
}
L=$R/.userdata/miyoomini/logs/NDS.txt
echo "== sem drastic" >> $O; rm -f $R/Bios/NDS/drastic; roda >> $O 2>&1; cat $L >> $O
echo "== errado" >> $O; echo xx > $R/Bios/NDS/drastic; roda >> $O 2>&1; cat $L >> $O
cp /mnt/SDCARD/Emu/NDS/drastic $R/Bios/NDS/drastic
/customer/app/audioserver -60 >/dev/null 2>&1 & sleep 1
for v in 1 2; do
echo "== volta $v" >> $O; echo "antes vol=$(awk '/LineOut/{print $6,$8;exit}' /proc/mi_modules/mi_ao/mi_ao0) sw=$(cat /proc/sys/vm/swappiness) as=$(pidof audioserver)" >> $O
roda >> $O 2>&1 & w=$!; sleep 11; foto jogo$v; p=$(pidof drastic); echo "drastic=$p as=$(pidof audioserver) vol=$(awk '/LineOut/{print $6,$8;exit}' /proc/mi_modules/mi_ao/mi_ao0)" >> $O
$K 1 1; usleep 90000; $K 1 0; sleep 2; foto menu$v; $K 1 1; usleep 90000; $K 1 0; sleep 2; foto volta$v
if [ $v = 1 ]; then $K 1 1, 18 1; usleep 150000; $K 1 0, 18 0; else $K 1 1; usleep 90000; $K 1 0; sleep 1; $K 1 1, 18 1; usleep 150000; $K 1 0, 18 0; fi
i=0; while [ -d /proc/$p ] && [ $i -lt 60 ]; do usleep 100000; i=$((i+1)); done; echo "$([ -d /proc/$p ] && echo FICOU || echo saiu) $i" >> $O; [ -d /proc/$p ] && kill $p
wait $w; sleep 1; echo "depois vol=$(awk '/LineOut/{print $6,$8;exit}' /proc/mi_modules/mi_ao/mi_ao0) sw=$(cat /proc/sys/vm/swappiness) as=$(pidof audioserver) $(fbset|grep geom)" >> $O
grep -aE "NDS.pak|Load|state|Failed|Oops|ended|lib|error|can.t|not found|cpuclock" $L | head -25 >> $O
grep -E "^libds|^time:|device model|ran dry" $P/drastic/dsfast.log | cut -c1-220 >> $O
done
ls -la $R/Saves/NDS >> $O; cp $L $T/logs/mu_L.txt; fim; echo FIM >> $O

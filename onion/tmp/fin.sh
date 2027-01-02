T=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; O=$T/logs/fin.txt; S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; G="Ultimate Spider-Man"; K=/mnt/SDCARD/.tmp_update/bin/sendkeys
export PATH=/mnt/SDCARD/.tmp_update/bin:$PATH
: > $O; cd /mnt/SDCARD; LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:/mnt/SDCARD/.tmp_update/lib:/mnt/SDCARD/.tmp_update/lib/parasyte 7z x -y -o/mnt/SDCARD $T/p111.zip >/dev/null 2>&1 || unzip -o -q $T/p111.zip -d /mnt/SDCARD; sync
md5sum $N/libs/libSDL2-2.0.so.0 $N/libs/libdsfast.so >> $O
for i in 1 2 3 4; do
 (cd $N; sh ./launch.sh "/mnt/SDCARD/Roms/NDS/$G.nds" > $T/logs/fin_$i.txt 2>&1) &
 sleep 10; p=$(pidof drastic)
 [ $((i % 2)) = 0 ] && { $K 1 1, 97 1; usleep 200000; $K 97 0, 1 0; sleep 2; }
 a=$(cut -d' ' -f1 /proc/uptime); $K 1 1, 18 1; usleep 200000; $K 1 0, 18 0
 n=0; while [ -d /proc/$p ] && [ $n -lt 80 ]; do usleep 100000; n=$((n+1)); done
 echo "$i p=$p $([ -d /proc/$p ] && echo FICOU || echo saiu) $(cut -d' ' -f1 /proc/uptime | awk -v a=$a '{print $1-a}') $(grep -E '^libdsfast' $N/dsfast.log) $(grep -E '^time:' $N/dsfast.log)" >> $O
 [ -d /proc/$p ] && kill -TERM $p; wait; sleep 1
done
cp $T/sai/e.dss "$S/${G}_10.dss"; cp $T/sai/config/* $T/sai/config/.ds* $N/config/; sync; echo FIM >> $O

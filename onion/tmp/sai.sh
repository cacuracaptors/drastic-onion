# saida por MENU+L1 (como o keymon), SDL da 1.1 (v) e nova (n)
T=/mnt/SDCARD/drastic_teste; N=/mnt/SDCARD/Emu/NDS; L=$N/libs/libSDL2-2.0.so.0; O=$T/logs/sai.txt
S=/mnt/SDCARD/Saves/CurrentProfile/states/Drastic; G="Ultimate Spider-Man"; K=/mnt/SDCARD/.tmp_update/bin/sendkeys
mkdir -p $T/sai; cp $L $T/sai/v.so; cp $N/resources/settings.json $T/sai/; cp "$S/${G}_10.dss" $T/sai/e.dss; cp -r $N/config $T/sai/; : > $O
md5sum $T/sai/v.so $T/sai/n.so >> $O
volta() { cp $T/sai/v.so $L; cp $T/sai/settings.json $N/resources/; cp $T/sai/e.dss "$S/${G}_10.dss"; cp $T/sai/config/* $T/sai/config/.ds* $N/config/; sync; }
trap 'volta; exit' TERM INT
ms() { cut -d' ' -f1 /proc/uptime; }
for l in v n; do for c in normal menu botao select; do
 cp $T/sai/$l.so $L; cp $T/sai/settings.json $N/resources/; cp $T/sai/e.dss "$S/${G}_10.dss"
 [ $c = select ] && sed -i 's/"hotkey":0/"hotkey":1/' $N/resources/settings.json
 (cd $N; sh ./launch.sh "/mnt/SDCARD/Roms/NDS/$G.nds" > $T/logs/sai_${l}_$c.txt 2>&1) &
 sleep 11; p=$(pidof drastic); [ -z "$p" ] && { echo "$l $c NAO ABRIU" >> $O; wait; continue; }
 [ $c = menu ] && { $K 1 1, 97 1; usleep 200000; $K 97 0, 1 0; sleep 2; }
 a=$(ms)
 if [ $c = botao ]; then $K 1 1, 103 1, 18 1; else $K 1 1, 18 1; fi
 usleep 200000; $K 1 0, 18 0, 103 0
 r="FICOU ABERTO"; i=0; while [ $i -lt 60 ]; do [ -d /proc/$p ] || { r="saiu"; break; }; usleep 100000; i=$((i+1)); done
 b=$(ms); echo "$l $c $r $(awk -v a=$a -v b=$b 'BEGIN{print b-a}') s estado=$(ls -la "$S/${G}_10.dss" | awk '{print $5,$8}') $(grep -ac 'asked again' $T/logs/sai_${l}_$c.txt)" >> $O
 [ -d /proc/$p ] && { kill -TERM $p; i=0; while [ -d /proc/$p ] && [ $i -lt 60 ]; do usleep 100000; i=$((i+1)); done; }
 wait; sleep 1
done; done
volta; echo FIM >> $O

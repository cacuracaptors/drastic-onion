#!/bin/sh
. /mnt/SDCARD/teste_prep.sh
cd /mnt/SDCARD/drastic_teste; cpuclock 1800 2> /dev/null || /mnt/SDCARD/.tmp_update/bin/cpuclock 1800; sleep 1
mkdir -p fogb_x; tar xf fogb.tar -C fogb_x; for p in 48 80 128; do echo "== $p"; ./fogb_x/fog$p x; done > logs/fogb.txt 2>&1
cpuclock 1200 2> /dev/null || /mnt/SDCARD/.tmp_update/bin/cpuclock 1200; sync

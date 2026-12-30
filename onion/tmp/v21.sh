#!/bin/sh
cd /mnt/SDCARD/drastic_teste; sh tm13.sh; [ ! -e tm13_bak ] && ! grep -q "different [1-9]" logs/tm13.txt && sh cl5.sh

#!/bin/sh
cd /mnt/SDCARD/drastic_teste; sh tm14.sh; [ ! -e tm14_bak ] && ! grep -q "different [1-9]" logs/tm14.txt && sh cl6.sh

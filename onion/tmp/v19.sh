#!/bin/sh
cd /mnt/SDCARD/drastic_teste; sh tm10.sh; [ ! -e tm10_bak ] && ! grep -q "different [1-9]" logs/tm10.txt && sh cl3.sh

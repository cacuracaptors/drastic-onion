#!/bin/sh
cd /mnt/SDCARD/drastic_teste; sh cheio.sh; grep -q "TODOS OS CASOS" logs/cheio.txt && [ ! -e cheio_bak ] && sh comp3b.sh

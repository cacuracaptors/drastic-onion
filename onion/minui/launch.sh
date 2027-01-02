#!/bin/sh
# NDS.pak for MinUI on the Miyoo Mini, Mini Plus and Mini Flip (platform miyoomini): DraStic with DSFast.
# https://github.com/cacuracaptors/drastic-onion
# DraStic itself is not in the pak: the file "drastic" (r2.5.0.4) goes in /Bios/NDS.
PAK=$(cd "$(dirname "$0")" && pwd)
NDS=$PAK/drastic
ROM=$1
: "${SDCARD_PATH:=/mnt/SDCARD}" "${USERDATA_PATH:=$SDCARD_PATH/.userdata/miyoomini}"
: "${LOGS_PATH:=$USERDATA_PATH/logs}" "${CPU_SPEED_PERF:=1488000}" "${IS_PLUS:=false}"
mkdir -p "$LOGS_PATH" "$SDCARD_PATH/Saves/NDS"
LOG=$LOGS_PATH/NDS.txt
echo "NDS.pak: $ROM" > "$LOG"

message() {
    echo "$1" >> "$LOG"
    say.elf "$1" >> "$LOG" 2>&1
}

# the DraStic this was made for, and no other: libdsfast changes it in memory, by address
SUM=4e725f321648c552587fcef00767897a
EXE=$SDCARD_PATH/Bios/NDS/drastic
if [ ! -f "$EXE" ]; then
    message "DraStic is missing. Copy the file drastic to /Bios/NDS (see its README)"
    exit 1
fi
seen=$(ls -l "$EXE" | awk '{ print $5, $6, $7, $8 }')
if [ "$(cat "$USERDATA_PATH/nds_drastic_ok.txt" 2> /dev/null)" != "$seen" ]; then
    if [ "$(md5sum "$EXE" | cut -c1-32)" != "$SUM" ]; then
        message "This is not the right DraStic. Copy it again to /Bios/NDS (see its README)"
        exit 1
    fi
    echo "$seen" > "$USERDATA_PATH/nds_drastic_ok.txt"
fi

# the model, where OnionOS writes it (the menu and the log read it)
case "$MY_MODEL" in
    MY[0-9]*) model=${MY_MODEL#MY} ;;
    *) model=$(strings -n 5 /customer/app/MainUI 2> /dev/null | grep -o "MY[0-9][0-9]*" | head -n 1 | cut -c3-) ;;
esac
[ -n "$model" ] && echo "$model" > /tmp/deviceModel

# DraStic needs more memory than there is
[ "$(wc -l < /proc/swaps)" -gt 1 ] || needs-swap >> "$LOG" 2>&1

sw=$(cat /proc/sys/vm/swappiness)
ra_file=/sys/block/mmcblk0/queue/read_ahead_kb
ra=$(cat $ra_file 2> /dev/null)
pc=$(cat /proc/sys/vm/page-cluster 2> /dev/null)
echo 10 > /proc/sys/vm/swappiness
echo 32 > $ra_file 2> /dev/null
echo 0 > /proc/sys/vm/page-cluster 2> /dev/null

level() { awk '/LineOut/ { gsub(",", "", $8); print $8; exit }' /proc/mi_modules/mi_ao/mi_ao0 2> /dev/null; }
set_level() {
    [ -n "$1" ] && [ -e /proc/mi_modules/mi_ao/mi_ao0 ] || return 1
    echo "set_ao_volume 0 ${1}dB" > /proc/mi_modules/mi_ao/mi_ao0
    echo "set_ao_volume 1 ${1}dB" > /proc/mi_modules/mi_ao/mi_ao0
    echo "set_ao_mute 0" > /proc/mi_modules/mi_ao/mi_ao0
}
vol=$(level)
vol=${vol%dB}

back() {
    trap - EXIT INT TERM
    echo "$sw" > /proc/sys/vm/swappiness
    [ -n "$ra" ] && echo "$ra" > $ra_file 2> /dev/null
    [ -n "$pc" ] && echo "$pc" > /proc/sys/vm/page-cluster 2> /dev/null
    overclock.elf "$CPU_SPEED_PERF" > /dev/null 2>&1
    # MinUI's sound, as MinUI.pak starts it (and with the volume of now)
    now=$(level)
    now=${now%dB}
    unset SDL_VIDEODRIVER SDL_AUDIODRIVER EGL_VIDEODRIVER LD_PRELOAD
    export LD_LIBRARY_PATH=$lib0 PATH=$path0
    if $IS_PLUS; then
        /customer/app/audioserver -60 > /dev/null 2>&1 &
    elif [ -f /customer/lib/libpadsp.so ]; then
        LD_PRELOAD=as_preload.so audioserver.mod > /dev/null 2>&1 &
    fi
    sleep 0.3
    set_level "${now:-$vol}"
    sync
}
lib0=$LD_LIBRARY_PATH
path0=$PATH
trap 'back; exit' INT TERM
trap back EXIT

# DraStic's layer writes to the sound chip itself
unset LD_PRELOAD
killall -9 audioserver audioserver.mod > /dev/null 2>&1

cd "$NDS" || exit 1
export HOME=$NDS
export LD_LIBRARY_PATH=$NDS/libs:/customer/lib:/config/lib:$LD_LIBRARY_PATH
export SDL_VIDEODRIVER=mmiyoo SDL_AUDIODRIVER=mmiyoo EGL_VIDEODRIVER=mmiyoo
export DSFAST_MINUI=1 DSFAST_DIR=$NDS

# the clock: 1800 MHz on the Mini Plus, 1600 on the others, or the one chosen in the menu (libdsfast keeps it)
mhz=1600
[ "$model" = 354 ] && mhz=1800
set=resources/settings.json
[ "$mhz" = 1800 ] && sed -i 's/"maxcpu":1[0-7][0-9][0-9],/"maxcpu":1800,/' $set
saved=$(cat config/.dsfast_cpuclock 2> /dev/null)
case "$saved" in
    [4-9][05]0 | 1[0-9][05]0) mhz=$saved ;;
esac
echo userspace > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
# (overclock.elf stops at 1488 when asked for 1600)
"$NDS/cpuclock" $mhz >> "$LOG" 2>&1 || overclock.elf "${mhz}000" >> "$LOG" 2>&1
export DSFAST_MHZ_ASKED=$mhz

# the screen of the stylus, kept by libdsfast
case "$(cat config/.dsfast_touchpad 2> /dev/null)" in
    0) sed -i 's/"touchpad":[0-9]*/"touchpad":0/' $set ;;
    1) sed -i 's/"touchpad":[0-9]*/"touchpad":1/' $set ;;
esac

# a game with settings of its own (config/<game>.cfg) keeps its own layout (config/<game>.layout); the one of the other
# games waits in config/.dsfast_layout, and goes back first if the console went off in the middle
game=$(basename "$ROM")
game=${game%.*}
gcfg="config/$game.cfg"
glay="config/$game.layout"
glob=config/.dsfast_layout
layout() {                      # MODE ALT
    case "$1" in [0-9] | 1[0-5]) sed -i "s/\"mode\":[0-9]*/\"mode\":$1/" $set ;; esac
    case "$2" in [0-9] | 1[0-5]) sed -i "s/\"alt\":[0-9]*/\"alt\":$2/" $set ;; esac
}
value() { grep -o "\"$1\":[0-9]*" $set | cut -d: -f2; }
if [ -f $glob ]; then
    read -r m a < $glob
    layout "$m" "$a"
    rm -f $glob
fi
gmode=$(value mode)
galt=$(value alt)
if [ -f "$gcfg" ] && [ -f "$glay" ]; then
    read -r m a < "$glay"
    echo "$gmode $galt" > $glob
    layout "$m" "$a"
fi

# DraStic's layer knows two screens, each with two pages
case "$(fbset | grep geometry)" in
    *"geometry 752 "*) fbset -g 752 560 752 1120 32 ;;
    *) fbset -g 640 480 640 960 32 ;;
esac

# the chip's volume goes back to the one of before once DraStic has opened it
(
    i=0
    while [ $i -lt 15 ]; do
        sleep 0.2
        n=$(level)
        [ -n "$vol" ] && [ "${n%dB}" != "$vol" ] && set_level "$vol"
        i=$((i + 1))
    done
) &

DSFAST_FAST3D="${DSFAST_FAST3D:-3}" LD_PRELOAD=$NDS/libs/libdsfast.so "$EXE" "$ROM" >> "$LOG" 2>&1
echo "DraStic ended: $?" >> "$LOG"

if [ -f "$gcfg" ] && [ -n "$gmode" ]; then
    m="$(value mode) $(value alt)"
    echo "$m" > "$glay"
    layout "$gmode" "$galt"
    rm -f $glob
fi

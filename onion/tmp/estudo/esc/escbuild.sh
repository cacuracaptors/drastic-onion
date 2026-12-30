#!/bin/sh
set -e
cd /home/claude/estudo_esc
A="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
/opt/tc/miyoomini-toolchain/bin/arm-linux-gnueabihf-gcc $A -marm -ffreestanding -O3 -fno-strict-aliasing -fno-stack-protector -fPIC -c -o /tmp/f3d_esc.o f3d_draw.c
clang -Wall -Wno-unused-parameter --target=armv7a-linux-gnueabihf $A -ffreestanding -O2 -fPIC -shared -nostdlib -fuse-ld=lld -o /tmp/libdsfast_esc.so dsfast.c dsfast_neon.S /tmp/f3d_esc.o /opt/tc/miyoomini-toolchain/arm-linux-gnueabihf/libc/lib/libdl.so.2
ls -l /tmp/libdsfast_esc.so

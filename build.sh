#!/bin/sh
# Build clone3fix.kpm (KernelPatch Module) and clone3ctl (static ARM64 control tool).
# Env:
#   KP_DIR  KernelPatch source tree (default: /tmp/KP)
#   CC      cross compiler prefix/toolchain binary (default: auto-detect)
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
KP_DIR=${KP_DIR:-/tmp/KP}

if [ -z "${CC:-}" ]; then
    if command -v aarch64-linux-gnu-gcc >/dev/null 2>&1; then
        CC=aarch64-linux-gnu-gcc
    elif command -v aarch64-alpine-linux-musl-gcc >/dev/null 2>&1; then
        CC=aarch64-alpine-linux-musl-gcc
    else
        echo "no aarch64 gcc found (set CC=...)" >&2
        exit 1
    fi
fi

INCS="-I$KP_DIR/kernel/include -I$KP_DIR/kernel/patch/include -I$KP_DIR/kernel/linux/include -I$KP_DIR/kernel/linux/arch/arm64/include -I$KP_DIR/kernel/linux/tools/arch/arm64/include"
FLAGS="-nostdinc -fno-builtin -fno-common -fno-pic -fno-PIC -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-exceptions -fno-jump-tables -fno-tree-switch-conversion -std=gnu11 -O2"

mkdir -p "$DIR/out"
"$CC" $FLAGS $INCS -T "$DIR/kpm/kpm.lds" -c "$DIR/kpm/clone3fix.c" -o "$DIR/out/clone3fix.o"
"$CC" -nostdlib -r -o "$DIR/out/clone3fix.kpm" "$DIR/out/clone3fix.o"
"$CC" -static -O2 -o "$DIR/out/clone3ctl" "$DIR/kpm/clone3ctl.c"
ls -la "$DIR/out/clone3fix.kpm" "$DIR/out/clone3ctl"

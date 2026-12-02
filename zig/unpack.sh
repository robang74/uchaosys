#!/bin/sh

ver=0.17.1
nme=zig-x86_64-linux-$ver
fle=${nme}.tar.xz
url=https://ziglang.org/download/$ver/$fle

test -f $fle || wget -c $url
[ -f $nme/zig -o -e zig ] || tar -xJf $fle --strip-components=1

echo "zig version: " $(./zig version)

# zig/zig cc -target wasm32-wasi -O2 -I kdev -I usrl kdev/umkaos.c -o kdev/umkaos.wasm -Wno-pointer-bool-conversion -g0 -s
# wasm-opt -Oz --enable-bulk-memory --enable-sign-ext --enable-nontrapping-float-to-int umkaos.wasm -o umkaos.wasm.z


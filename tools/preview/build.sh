#!/bin/sh
# PCで画面を確認する。使い方: tools/preview/build.sh <M5GFX> <M5Unified> <m5stack-avatar>
# (いずれもライブラリのフォルダ。libsdl2-dev が必要)
set -e
here=$(cd "$(dirname "$0")" && pwd); out="$here/out"; mkdir -p "$out/obj"
export G="$1" U="$2" A="$3" O="$out/obj"
export F="-std=gnu++17 -O1 -g -w -DM5GFX_BOARD=board_M5Stack -I$1/src -I$2/src -I$3/src $EXTRA"
{ find "$1/src" "$2/src" "$3/src" -name '*.cpp' -o -name '*.c' | grep -v m5gfx_c; echo "$here/preview.cpp"; } |
  xargs -P "$(nproc)" -I{} sh -c 'f={}; o="$O/$(echo "$f" | md5sum | cut -c1-12).o"
    case "$f" in *preview.cpp) ;; *) [ -f "$o" ] && exit 0;; esac
    case "$f" in *.c) gcc -O1 -w -I$G/src -c "$f" -o "$o";; *) g++ $F -c "$f" -o "$o";; esac'
g++ $EXTRA "$out"/obj/*.o -lSDL2 -lpthread -o "$out/preview"
"$out/preview" "$out"

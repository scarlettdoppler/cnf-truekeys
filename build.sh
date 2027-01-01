#!/bin/sh
# Needs mingw-w64 (Debian / Ubuntu: apt install gcc-mingw-w64-x86-64).
set -e
cd "$(dirname "$0")/src"
mkdir -p ../bin/mods
x86_64-w64-mingw32-windres truekeys-cnf.rc -O coff -o truekeys-cnf.res
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -mno-stack-arg-probe -fno-stack-protector -fno-tree-loop-distribute-patterns \
  -nostdlib -shared -Wl,-e,start -Wl,--dynamicbase,--nxcompat,--high-entropy-va,--no-insert-timestamp -s \
  -o ../bin/mods/truekeys-cnf.dll starter.c mem.c truekeys-cnf.res -lkernel32
rm truekeys-cnf.res

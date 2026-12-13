#!/bin/bash
# shot.sh <name> <time> <tick> [look] [extra env...]  -> scratchpad/<name>.png
SP=$(cd "$(dirname "$0")" && pwd)/out; mkdir -p $SP
D="$APPDATA/.mcbetacpp"
NAME=$1; TIME=$2; TICK=$3; LOOK=$4; shift 4
rm -rf "$D/saves/rt-shot"; cp -r "$D/saves/${SRC:-New World---------------}" "$D/saves/rt-shot"; rm -f "$D/saves/rt-shot/session.lock"
before=$(ls -t "$D/screenshots" | head -1)
cd /c/Users/Vlad/CLionProjects/beta1.7.3cpp-main/bin
env B173_HIDDEN=1 B173_TRACE=1 B173_WORLD=rt-shot B173_TIME=$TIME B173_SHOT=$TICK ${LOOK:+B173_LOOK=$LOOK} "$@" timeout 240 ./${EXE:-McBetaCpp.exe} > $SP/$NAME.log 2>&1
after=$(ls -t "$D/screenshots" | head -1)
[ "$after" != "$before" ] && mv "$D/screenshots/$after" $SP/$NAME.png && echo "ok $NAME" || { echo "fail $NAME"; tail -5 $SP/$NAME.log; }
rm -rf "$D/saves/rt-shot"

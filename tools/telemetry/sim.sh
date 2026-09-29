#!/bin/sh
# usage: sim.sh <map> <port> <realseconds>  -> accelerated dedicated bot-vs-bot match with telemetry, stays on <map>
cd "${GAME:-$HOME/Games/xash3d}"
echo "$1" > "cstrike/mc_$1.txt"
./xash3d -dedicated -game cstrike -port "$2" +maxplayers 10 +sv_cheats 1 +sys_timescale 5 +mapcyclefile "mc_$1.txt" +mp_roundtime 2 +mp_freezetime 3 +mp_timelimit 0 +ufo_quota 10 +ufo_telemetry 1 $4 +map "$1" >/dev/null 2>&1 &
P=$!; sleep "$3"; kill $P; wait $P 2>/dev/null; rm -f "cstrike/mc_$1.txt"

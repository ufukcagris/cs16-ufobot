#!/bin/sh
# usage: hostage_run.sh <outdir> <secs> "<map>:<hostage_ai 0|1> ..."  -> server logs + telemetry in outdir
cd ~/Games/xash3d
O=$1; mkdir -p $O; L=cstrike/addons/ufobot/data/logs
p=27150
for spec in $3; do
  m=${spec%%:*}; v=${spec##*:}
  echo $m > cstrike/mc_$m.txt
  ./xash3d -dedicated -game cstrike -port $p +maxplayers 10 +sys_timescale 5 +mapcyclefile mc_$m.txt +mp_roundtime 2 +mp_freezetime 3 +mp_timelimit 0 +ufo_quota 10 +ufo_telemetry 1 +bot_enable 1 +hostage_ai_enable $v +log on +mp_logecho 1 +map $m > $O/${m}_$v.log 2>&1 &
  echo $! >> $O/pids; p=$((p+1)); sleep 2
done
sleep $2
kill $(cat $O/pids) 2>/dev/null; sleep 2; rm -f $O/pids cstrike/mc_cs_*.txt
mv $L/telemetry_cs_*_1*.jsonl $O/ 2>/dev/null
for f in $O/*.log; do echo "$(basename $f) rounds=$(grep -ac 'World triggered "Round_End"' $f) touched=$(grep -ac Touched_A_Hostage $f) rescued=$(grep -ac Rescued_A_Hostage $f) allrescued=$(grep -ac 'All_Hostages_Rescued' $f) ctwin=$(grep -ac 'CTs_Win' $f) hkilled=$(grep -ac Killed_A_Hostage $f)"; done

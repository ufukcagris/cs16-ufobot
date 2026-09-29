#!/bin/sh
# A/B: classic vs improved hostage AI; server consoles to _telemetry/hostage_ab2/<map>_<off|on>.log
cd ~/Games/xash3d
O=_telemetry/hostage_ab2; mkdir -p $O
p=27130
for m in cs_assault cs_italy cs_office cs_militia; do
  echo $m > cstrike/mc_$m.txt
  for v in 0 1; do
    ./xash3d -dedicated -game cstrike -port $p +maxplayers 10 +sys_timescale 5 +mapcyclefile mc_$m.txt +mp_roundtime 2 +mp_freezetime 3 +mp_timelimit 0 +ufo_quota 10 +bot_enable 1 +hostage_ai_enable $v +log on +mp_logecho 1 +map $m > $O/${m}_$v.log 2>&1 &
    echo $! >> $O/pids; p=$((p+1)); sleep 2
  done
done
sleep 300
kill $(cat $O/pids) 2>/dev/null; rm -f $O/pids cstrike/mc_cs_*.txt
echo done

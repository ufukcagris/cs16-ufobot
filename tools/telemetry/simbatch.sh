#!/bin/sh
cd "$(dirname "$0")"
run() { ./sim.sh $1 $2 360 & ./sim.sh $3 $4 360 & ./sim.sh $5 $6 360 & ./sim.sh $7 $8 360 & wait; }
run de_dust2 27101 de_inferno 27102 de_nuke 27103 de_train 27104
run de_aztec 27101 cs_italy 27102 cs_office 27103 de_dust 27104
run cs_assault 27101 de_cbble 27102 de_prodigy 27103 cs_militia 27104
echo SIMDONE

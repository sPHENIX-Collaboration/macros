#!/usr/bin/bash
# quick interactive test of the full chain (prep + embed) with a few events
# usage: run_local_test.sh [JETTRIGGER] [NEVENT_GEN] [IDX] [DATARUNNUMBER] [CENTMAX] [CENTMIN]
# output in localtest/<JETTRIGGER>[_cent<CENTMIN>to<CENTMAX>]/OutDir<IDX>

JETTRIGGER="${1:-Jet10}"
NEVENT_GEN="${2:-3}"
IDX="${3:-0}"
DATARUNNUMBER="${4:-72955}"
CENTMAX="${5:-100}"
CENTMIN="${6:-0}"

BASEDIR="$(cd "$(dirname "$0")" && pwd)/localtest"
mkdir -p "${BASEDIR}"
LOG="${BASEDIR}/${JETTRIGGER}_cent${CENTMIN}to${CENTMAX}_${IDX}.log"

bash "$(dirname "$0")/run_embed.sh" ${IDX} ${JETTRIGGER} ${NEVENT_GEN} "${BASEDIR}" ${DATARUNNUMBER} ${CENTMAX} ${CENTMIN} > "${LOG}" 2>&1
echo "exit code $? ; log in ${LOG}"

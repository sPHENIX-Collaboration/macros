#!/usr/bin/bash
# usage: run_embed.sh <IDX> <JETTRIGGER> <NEVENT_GEN> <BASEDIR> <DATARUNNUMBER> [CENTMAX] [CENTMIN]

# release, default the current ana build; submit_embed.sh pins it (ana.N) for a production
RELEASE="${RELEASE:-ana}"
source /opt/sphenix/core/bin/sphenix_setup.sh -n ${RELEASE}
echo "release ${RELEASE}: $(readlink -f "${OFFLINE_MAIN}")"

IDX="$1" # job index, selects the data events
JETTRIGGER="$2"
NEVENT_GEN="$3"
BASEDIR="$4"
DATARUNNUMBER="$5"
CENTMAX="${6:-100}" # data (and JEWEL medium) centrality CENTMIN-CENTMAX %
CENTMIN="${7:-0}"

# macros are copied from here at run time; point it at a frozen copy for a production
MACRODIR="${MACRODIR:-$(cd "$(dirname "$0")/.." && pwd)}"

SAMPLE="${JETTRIGGER}"
if [ "${CENTMIN}" -gt 0 ] || [ "${CENTMAX}" -lt 100 ]; then
  SAMPLE="${JETTRIGGER}_cent${CENTMIN}to${CENTMAX}"
fi
OUTDIR="${BASEDIR}/${SAMPLE}/OutDir${IDX}"
mkdir -p "${OUTDIR}"
cd "${OUTDIR}"
cp ${MACRODIR}/Fun4All_G4_Embed_data.C .
cp ${MACRODIR}/Fun4All_PrepDataFitting.C .
cp ${MACRODIR}/run.sh .

bash run.sh ${IDX} ${JETTRIGGER} ${NEVENT_GEN} ${DATARUNNUMBER} ${CENTMAX} ${CENTMIN}

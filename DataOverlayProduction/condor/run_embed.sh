#!/usr/bin/bash
# usage: run_embed.sh <IDX> <JETTRIGGER> <NEVENT_GEN> <BASEDIR> <DATARUNNUMBER> [CENTMAX] [CENTMIN]

# the release the embedding libraries were built against, plus the coresoftware wf_sim build
# of CaloEmbedding (ZS merge) and CaloWaveformSim (MBD t0 shift), frozen for the production
RELEASE="${RELEASE:-new.14}"
EMBEDLIB="${EMBEDLIB:-/sphenix/u/bseidlitz/work/dataOverlayReboot/install_embed_20261113}"
source /opt/sphenix/core/bin/sphenix_setup.sh -n ${RELEASE}
export LD_LIBRARY_PATH="${EMBEDLIB}/lib:${LD_LIBRARY_PATH}"
export ROOT_INCLUDE_PATH="${EMBEDLIB}/include:${ROOT_INCLUDE_PATH}"
echo "release ${OFFLINE_MAIN}, embedding libraries ${EMBEDLIB}"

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

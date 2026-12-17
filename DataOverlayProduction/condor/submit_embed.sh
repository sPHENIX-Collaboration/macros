#!/usr/bin/bash
# submit_embed.sh -- freeze the embedding macros and submit one condor sample per trigger
# and centrality slice
# usage: submit_embed.sh [options] <trigger> [<trigger> ...]
#   -t TAG       production tag (default prod_<yyyymmdd>); everything goes to PRODROOT/<TAG>/
#                (PRODROOT from the environment, default prod/ next to the macros checkout)
#   -n NEVENTS   generated events per job (500)
#   -j NJOBS     jobs per sample (10)
#   -f FIRSTIDX  first job index (0); the index selects the data events, so samples
#                submitted with the same indices share their data events
#   -c SLICES    data (and JEWEL medium) centrality, comma-separated MIN-MAX % slices,
#                one sample per slice and trigger; a bare MAX means 0-MAX (default 0-100)
#   -r RUN       data run (72955)
#   -b BASEDIR   output base (required); output in BASEDIR/<sample>/OutDir<idx>
#   -R RELEASE   release (ana, the current ana build); pinned to the build it points to now
#   -d           dry run: freeze and write the submit files, don't submit
# e.g.  submit_embed.sh -b /sphenix/tg/tg01/<area>/overlay -n 1000 -j 10000 PhotonJet12
#       submit_embed.sh -b /sphenix/tg/tg01/<area>/overlay -j 200 -c 0-10,10-20,20-30,30-50,50-80 JewelPhotonJet10
# Slices with the same job indices read the same raw events but keep disjoint
# centralities (the data cut is MIN < centrality <= MAX), so they share no data events.
#
# The macros, run.sh, run_embed.sh and embed_data.job are copied read-only to
# PRODROOT/<TAG>/macros (with the git state in VERSION), and the jobs read them from there,
# so editing the working copy doesn't change a running production.  A tag can be reused
# for more samples as long as the working copy still matches its frozen macros.
# Each sample gets PRODROOT/<TAG>/<sample>/embed.sub with its settings fixed (and, once
# submitted, the condor_submit output in submitted, which blocks a second submission
# of the sample under the same tag); resubmit failed
# indices (one per line in redo.txt) from that directory with
#   condor_submit IdxList=redo.txt embed.sub
SRC="$(cd "$(dirname "$0")/.." && pwd)"
PRODROOT="${PRODROOT:-$(cd "${SRC}/../.." && pwd)/prod}"
TRIGGERS_OK="Jet5 Jet10 Jet12 Jet20 Jet30 Jet40 PhotonJet12 PhotonJet20 JewelJet10 JewelPhotonJet10"
FILES="Fun4All_G4_Embed_data.C Fun4All_PrepDataFitting.C run.sh condor/run_embed.sh condor/embed_data.job"

TAG="prod_$(date +%Y%m%d)"
NEVENTS=500
NJOBS=10
FIRSTIDX=0
SLICES=0-100
RUN=72955
BASEDIR=
RELEASE=ana
DRY=false
while getopts "t:n:j:f:c:r:b:R:d" opt; do
  case ${opt} in
    t) TAG="${OPTARG}" ;;
    n) NEVENTS="${OPTARG}" ;;
    j) NJOBS="${OPTARG}" ;;
    f) FIRSTIDX="${OPTARG}" ;;
    c) SLICES="${OPTARG}" ;;
    r) RUN="${OPTARG}" ;;
    b) BASEDIR="${OPTARG}" ;;
    R) RELEASE="${OPTARG}" ;;
    d) DRY=true ;;
    *) sed -n '2,20p' "$0"; exit 1 ;;
  esac
done
shift $((OPTIND - 1))
if [ $# -eq 0 ] || [ -z "${BASEDIR}" ]; then
  sed -n '2,20p' "$0"
  exit 1
fi
LASTIDX=$((FIRSTIDX + NJOBS - 1))
# absolute paths: condor_submit runs in the sample directory
BASEDIR="$(realpath -m -s "${BASEDIR}")"
PRODROOT="$(realpath -m -s "${PRODROOT}")"

# check everything before freezing or submitting anything
declare -A SAMPLES
ORDER=()
for slice in ${SLICES//,/ }; do
  [[ "${slice}" == *-* ]] || slice="0-${slice}"
  cmin="${slice%-*}"
  cmax="${slice#*-}"
  if ! [[ "${cmin}" =~ ^[0-9]+$ && "${cmax}" =~ ^[0-9]+$ ]] || [ $((10#${cmin})) -ge $((10#${cmax})) ] || [ $((10#${cmax})) -gt 100 ]; then
    echo "bad centrality slice ${slice}, need MIN-MAX with 0 <= MIN < MAX <= 100"
    exit 1
  fi
  cmin=$((10#${cmin})) # decimal, 08 is not octal
  cmax=$((10#${cmax}))
  for trig in "$@"; do
    if ! [[ " ${TRIGGERS_OK} " == *" ${trig} "* ]]; then
      echo "unknown trigger ${trig}, known: ${TRIGGERS_OK}"
      exit 1
    fi
    sample="${trig}"
    # same naming as run_embed.sh
    if [ "${cmin}" -gt 0 ] || [ "${cmax}" -lt 100 ]; then
      sample="${trig}_cent${cmin}to${cmax}"
    fi
    if [ -n "${SAMPLES[${sample}]}" ]; then
      echo "${sample} given twice"
      exit 1
    fi
    SAMPLES[${sample}]="${trig} ${cmin} ${cmax}"
    ORDER+=("${sample}")
    if [ -e "${PRODROOT}/${TAG}/${sample}/submitted" ]; then
      echo "${sample} was already submitted for ${TAG} (${PRODROOT}/${TAG}/${sample}/submitted)"
      exit 1
    fi
    for idx in $(seq ${FIRSTIDX} ${LASTIDX}); do
      if [ -n "$(ls -A "${BASEDIR}/${sample}/OutDir${idx}" 2>/dev/null)" ]; then
        echo "${BASEDIR}/${sample}/OutDir${idx} is not empty; use another -b BASEDIR or -f FIRSTIDX"
        exit 1
      fi
    done
  done
done

# pin the release to the build it points to now, so a new build during the production
# does not mix builds
PINNED=$(bash -c "source /opt/sphenix/core/bin/sphenix_setup.sh -n ${RELEASE} >/dev/null 2>&1 && basename \"\$(readlink -f \"\${OFFLINE_MAIN}\")\"")
if [ -z "${PINNED}" ]; then
  echo "release ${RELEASE} not found"
  exit 1
fi
RELEASE="${PINNED}"

# freeze the macros, or check that the working copy still matches an existing freeze
MACRODIR="${PRODROOT}/${TAG}/macros"
if [ -d "${MACRODIR}" ]; then
  for f in ${FILES}; do
    if ! cmp -s "${SRC}/${f}" "${MACRODIR}/${f}"; then
      echo "${f} differs from the frozen ${MACRODIR}/${f}; use a new -t TAG"
      exit 1
    fi
  done
  echo "using the frozen macros in ${MACRODIR}"
else
  mkdir -p "${MACRODIR}/condor"
  for f in ${FILES}; do
    cp -p "${SRC}/${f}" "${MACRODIR}/${f}" || exit 1
  done
  {
    echo "frozen $(date '+%F %T') by $(whoami) from ${SRC}"
    git -C "${SRC}" log -1 --format='commit %H %s' 2>&1
    echo "uncommitted changes:"
    git -C "${SRC}" status --short . 2>&1
    git -C "${SRC}" diff . 2>&1
  } > "${MACRODIR}/VERSION"
  chmod -R a-w "${MACRODIR}"
  echo "froze the macros in ${MACRODIR}"
fi

for sample in "${ORDER[@]}"; do
  read -r trig cmin cmax <<< "${SAMPLES[${sample}]}"
  dir="${PRODROOT}/${TAG}/${sample}"
  mkdir -p "${dir}/condor_out" "${dir}/condor_err"
  {
    echo "# ${sample}, production ${TAG}, written by submit_embed.sh $(date '+%F %T')"
    echo "# resubmit failed indices (one per line in redo.txt): condor_submit IdxList=redo.txt embed.sub"
    echo "JetTrigger = ${trig}"
    echo "NEvents = ${NEVENTS}"
    echo "RunNumber = ${RUN}"
    echo "CentMin = ${cmin}"
    echo "CentMax = ${cmax}"
    echo "Release = ${RELEASE}"
    echo "MacroDir = ${MACRODIR}"
    echo "BaseDir = ${BASEDIR}"
    echo "if ! defined IdxList"
    echo "  IdxList = seq ${FIRSTIDX} ${LASTIDX} |"
    echo "endif"
    echo
    cat "${MACRODIR}/condor/embed_data.job"
  } > "${dir}/embed.sub"
  echo "${sample}: ${NJOBS} jobs (indices ${FIRSTIDX}-${LASTIDX}) x ${NEVENTS} events, centrality ${cmin}-${cmax} %, run ${RUN}, release ${RELEASE}, output ${BASEDIR}/${sample}"
  if ${DRY}; then
    echo "  dry run, not submitted: cd ${dir} && condor_submit embed.sub"
  else
    # submitted (which blocks a second submission) only once condor_submit succeeded
    if (cd "${dir}" && condor_submit embed.sub > submitting); then
      mv "${dir}/submitting" "${dir}/submitted"
      cat "${dir}/submitted"
    else
      cat "${dir}/submitting"
      rm -f "${dir}/submitting"
      exit 1
    fi
  fi
done

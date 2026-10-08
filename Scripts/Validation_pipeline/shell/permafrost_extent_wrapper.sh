#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
source "${SCRIPT_DIR}/_env_wrapper.sh" "${1:-}" || exit 1
if [[ "${1:-}" == *.env ]]; then shift || true; fi

CANDIDATES=()
if [[ -n "${PERMAFROST_R_PATH:-}" ]]; then CANDIDATES+=("${PERMAFROST_R_PATH}"); fi
CANDIDATES+=("${R_DIR:-${SCRIPT_DIR}/../R}/permafrost_extent.R")
CANDIDATES+=("${R_DIR:-${SCRIPT_DIR}/../R}/permafrost_extent.r")
CANDIDATES+=("${SCRIPT_DIR}/permafrost_extent.R")
CANDIDATES+=("${SCRIPT_DIR}/permafrost_extent.r")

REAL=""
for c in "${CANDIDATES[@]}"; do
  [[ -f "$c" ]] && { REAL="$c"; break; }
done

[[ -n "${REAL}" ]] || {
  echo "[permafrost] ERROR: permafrost_extent.R not found."
  echo "  Looked at:"; for c in "${CANDIDATES[@]}"; do echo "   - $c"; done
  echo "  -> Set PERMAFROST_R_PATH in pipeline_config.env or place the script under R_DIR."
  exit 1
}

# Input/Output from env (PERMAFROST_OUT is a directory root)
IN_FILE="${PERMAFROST_IN}"
OUT_DIR="${PERMAFROST_OUT%/}"
OUT_DIR="${OUT_DIR}/permafrost"

# Ensure output directory exists
mkdir -p "${OUT_DIR}"
OUT_FILE="${OUT_DIR}/permafrost_extent.nc"

# -------- Run R script (allow user-provided overrides via $@) --------
echo "[permafrost] R script : ${REAL}"
echo "[permafrost] input    : ${IN_FILE}"
echo "[permafrost] output   : ${OUT_FILE}"
echo "[permafrost] last_n   : ${PF_LAST_N}  T1: ${PF_CLASS_T1}  T2: ${PF_CLASS_T2}"

exec Rscript --vanilla "${REAL}" \
  --in "${IN_FILE}" \
  --out "${OUT_FILE}" \
  --last_n "${PF_LAST_N}" \
  --t1 "${PF_CLASS_T1}" \
  --t2 "${PF_CLASS_T2}" \
  "$@"

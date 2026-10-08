#!/usr/bin/env bash
# diagnose_paths.sh — quick checks to see why scripts aren't found
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "== Diagnose LPJmL Pipeline Paths =="
echo "SCRIPT_DIR=${SCRIPT_DIR}"
echo "ROOT_DIR=${ROOT_DIR}"

CFG="${1:-${ROOT_DIR}/pipeline_config.env}"
if [[ -f "${CFG}" ]]; then
  echo "Using config: ${CFG}"
  # shellcheck disable=SC1090
  source "${CFG}"
else
  echo "Config not found at ${CFG}"
  exit 1
fi

echo ""
echo "-- Key variables --"
for k in ROOT_DIR SHELL_DIR R_DIR SIM_PATH PATH_LPJ PATH_ESA RUN1_OUT RUN2_OUT FLUXDATA_DIR CH4_INPUT_DIR CO2_GLOBAL_DIR VALID_DATA_DIR; do
  printf "%-16s : %s\n" "$k" "${!k:-<unset>}"
done

echo ""
echo "-- Existence checks --"
for p in "${SHELL_DIR}/lpjml_postprocessing.sh" "${SHELL_DIR}/ILAMB_convert.sh" "${SHELL_DIR}/convert_to_ILAMB.sh" "${R_DIR}/permafrost_extent.R"; do
  if [[ -f "$p" ]]; then echo "[OK] $p"; else echo "[MISS] $p"; fi
done

echo ""
echo "-- Optional absolute overrides --"
for k in LPJML_POSTPROC_PATH ILAMB_CONVERT_PATH PERMAFROST_SH_PATH; do
  printf "%-20s : %s\n" "$k" "${!k:-<unset>}"
  if [[ -n "${!k:-}" ]]; then
    if [[ -f "${!k}" ]]; then echo "  -> [OK] file exists"; else echo "  -> [MISS] file not found"; fi
  fi
done

echo ""
echo "Tip: set PIPELINE_DEBUG=1 to see more verbose logs when running the wrappers."

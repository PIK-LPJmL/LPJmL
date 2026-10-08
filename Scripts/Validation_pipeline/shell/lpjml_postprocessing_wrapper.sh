#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
source "${SCRIPT_DIR}/_env_wrapper.sh" "${1:-}" || exit 1
if [[ "${1:-}" == *.env ]]; then shift || true; fi

# ---- Parse mode (lu/pnv) ----
MODE="lu"   # default
EXTRA_ARGS=()

while [[ $# -gt 0 ]]; do
  case "$1" in
    --mode)
      MODE="$2"; shift 2 ;;
    lu|pnv)
      MODE="$1"; shift ;;
    --help|-h)
      echo "Usage: $0 [config.env] [--mode lu|pnv] [extra args]"
      echo "Examples:"
      echo "   $0                          # run in LU mode (default)"
      echo "   $0 --mode pnv               # run in PNV mode"
      echo "   $0 pnv                      # shorthand for PNV mode"
      echo "   $0 my_config.env --mode pnv # with custom .env file"
      exit 0 ;;
    *)
      EXTRA_ARGS+=("$1"); shift ;;
  esac
done

# Candidate list (+ direct override via LPJML_POSTPROC_PATH)
CANDIDATES=()
if [[ -n "${LPJML_POSTPROC_PATH:-}" ]]; then CANDIDATES+=("${LPJML_POSTPROC_PATH}"); fi
CANDIDATES+=("${SHELL_DIR}/lpjml_postprocessing.sh")
CANDIDATES+=("${SCRIPT_DIR}/lpjml_postprocessing.sh")
CANDIDATES+=("/mnt/data/lpjml_postprocessing.sh")

REAL=""
for c in "${CANDIDATES[@]}"; do
  if [[ -f "$c" ]]; then REAL="$c"; break; fi
done

if [[ -z "${REAL}" ]]; then
  echo "[lpjml_postprocessing] Could not find the real script."
  echo "  Looked at:"
  for c in "${CANDIDATES[@]}"; do echo "   - $c"; done
  echo "  -> Fix: set LPJML_POSTPROC_PATH in pipeline_config.env to the exact file, or copy the script into ${SCRIPT_DIR}/"
  exit 1
fi

echo "[lpjml_postprocessing] using: ${REAL}"
echo "[lpjml_postprocessing] mode:  ${MODE}"

chmod +x "${REAL}" || true
exec bash "${REAL}" "${MODE}" "${EXTRA_ARGS[@]}"


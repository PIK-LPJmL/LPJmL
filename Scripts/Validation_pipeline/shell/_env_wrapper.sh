#!/usr/bin/env bash
# _env_wrapper.sh — verbose helper to load pipeline env and export defaults
set -euo pipefail

# Debug toggle
PIPELINE_DEBUG="${PIPELINE_DEBUG:-0}"
if [[ "$PIPELINE_DEBUG" == "1" ]]; then set -x; fi

CONFIG_CANDIDATE="${1:-}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_CFG="${SCRIPT_DIR}/../pipeline_config.env"

if [[ -n "${CONFIG_CANDIDATE:-}" && -f "${CONFIG_CANDIDATE}" && "${CONFIG_CANDIDATE}" == *.env ]]; then
  CFG="${CONFIG_CANDIDATE}"
  shift || true
else
  CFG="${DEFAULT_CFG}"
fi

if [[ ! -f "${CFG}" ]]; then
  echo "[env] Config not found: ${CFG}" >&2
  echo "[env] Pass an explicit .env path as first arg to the wrapper." >&2
  exit 1
fi

# shellcheck disable=SC1090
source "${CFG}"

# Defaults
export ROOT_DIR="${ROOT_DIR:-$(cd "${SCRIPT_DIR}/.." && pwd)}"
export R_DIR="${R_DIR:-${ROOT_DIR}/R}"
export SHELL_DIR="${SHELL_DIR:-${ROOT_DIR}/shell}"
export BASE_PATH="${BASE_PATH:-${ROOT_DIR}}"
export FIGURE_PATH="${FIGURE_PATH:-${BASE_PATH}/figures}"
export LOG_DIR="${LOG_DIR:-${BASE_PATH}/logs}"
export OUT_DIR="${OUT_DIR:-${BASE_PATH}/output_post}"
export RAW_OUT="${RAW_OUT:-${BASE_PATH}/output}"

export PATH_LPJ="${PATH_LPJ:-${OUT_DIR}/}"
export PATH_ESA="${PATH_ESA:-/p/projects/open/sibyll/Data/PFT_distribution/}"
export RUN1_OUT="${RUN1_OUT:-/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/}"
export RUN2_OUT="${RUN2_OUT:-/p/projects/lpjml/benchmark_run_outputs/5.9.25/output/}"
export FLUXDATA_DIR="${FLUXDATA_DIR:-/p/projects/open/sibyll/Data/fluxdata/}"
export ILAMB_HELPERS="${ILAMB_HELPERS:-/p/projects/open/sibyll/ILAMB_helpers}"
export CH4_INPUT_DIR="${CH4_INPUT_DIR:-/p/projects/open/sibyll/Data/Methane}"
export CO2_GLOBAL_DIR="${CO2_GLOBAL_DIR:-${BASE_PATH}/Data/CO2_global}"
export SIM_PATH="${SIM_PATH:-${RAW_OUT}}"
export VALID_DATA_DIR="${VALID_DATA_DIR:-/p/projects/open/sibyll/Data/valid/}"

# Optional direct paths to the *real* original scripts (if not in project)
# You can set these in pipeline_config.env to avoid search failures
export LPJML_POSTPROC_PATH="${LPJML_POSTPROC_PATH:-}"
export ILAMB_CONVERT_PATH="${ILAMB_CONVERT_PATH:-}"
export PERMAFROST_SH_PATH="${PERMAFROST_SH_PATH:-}"

# Keep the actual config path for callers
export __PIPE_CFG_FILE="${CFG}"

if [[ "$PIPELINE_DEBUG" == "1" ]]; then
  echo "[env] Loaded config: ${CFG}"
  echo "[env] ROOT_DIR=${ROOT_DIR}"
  echo "[env] SHELL_DIR=${SHELL_DIR}"
  echo "[env] R_DIR=${R_DIR}"
  echo "[env] SIM_PATH=${SIM_PATH}"
fi

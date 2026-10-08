#!/usr/bin/env bash
set -euo pipefail

# =========================
# LPJmL Smooth Pipeline (ROOT_DIR layout)
# Steps:
#   1) lpjml_postprocessing (shell)
#   2) plot_comparison_pft_dist (R)
#   3) permafrost_extent (R)
#   4) ILAMB_convert (shell)
#   5) flux_data_with_taylor (R)
#   6) plot_emissions_20century (R)
#   7) readzonal_values_3 (R)
#   8) global_sink (R)
# =========================


#source /p/system/modulefiles/defaults/piam/module_load_piam
module load cdo
module load nco
. $HOME/bin/lpjload.sh

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[[ -f "${ROOT_DIR}/Scripts/Validation_pipeline/pipeline_config.env" ]] && source "${ROOT_DIR}/Scripts/Validation_pipeline/pipeline_config.env"

mkdir -p "${LOG_DIR:-${ROOT_DIR}/Scripts/Validation_pipeline/logs}"

log() { printf "[%s] %s\n" "$(date +'%F %T')" "$*"; }

log ">>> LPJmL pipeline"
log "ROOT_DIR=${ROOT_DIR}"
log "SIM_PATH=${SIM_PATH:-<unset>}"
log "OUT_DIR=${OUT_DIR:-<unset>}"

# 1) Post-processing
if [[ -x "${SHELL_DIR}/lpjml_postprocessing_wrapper.sh" ]]; then
  log "[info] Running lpjml_postprocessing (LU)..."
  if ! bash "${SHELL_DIR}/lpjml_postprocessing_wrapper.sh" lu; then
    log "[warn] lpjml_postprocessing (LU) failed or skipped"
  fi

   log "[info] Running lpjml_postprocessing (PNV)..."
   if ! bash "${SHELL_DIR}/lpjml_postprocessing_wrapper.sh" pnv; then
     log "[warn] lpjml_postprocessing (PNV) failed or skipped"
   fi
else
  log "[warn] lpjml_postprocessing_wrapper.sh not found or not executable"
fi

# 3) ILAMB convert
if [[ -x "${SHELL_DIR}/ILAMB_convert_wrapper.sh" ]]; then
  bash "${SHELL_DIR}/ILAMB_convert_wrapper.sh" "$VERSION" || log "[warn] ILAMB convert skipped"
fi
 if [[ -x "${SHELL_DIR}/ILAMB_convert_wrapper.sh" ]]; then
   bash "${SHELL_DIR}/ILAMB_convert_wrapper.sh" "$VERSION" "-PNV" "${SIM_PATH}/output_pnv"  || log "[warn] ILAMB convert skipped"
 fi


source /p/system/modulefiles/defaults/piam/module_load_piam_cronjob

# 4) Permafrost (flexible; calls R with CLI args built from env)
if [[ -x "${SHELL_DIR}/permafrost_extent_wrapper.sh" ]]; then
  bash "${SHELL_DIR}/permafrost_extent_wrapper.sh" || log "[warn] permafrost step failed"
else
  log "[skip] permafrost wrapper missing"
fi

# 2) R: PFT comparison (if present)
[[ -f "${R_DIR}/plot_comparison_pft_dist.R" ]] && Rscript --vanilla "${R_DIR}/plot_comparison_pft_dist.R" || log "[skip] plot_comparison_pft_dist.R"

# 5) Flux + Taylor
[[ -f "${R_DIR}/flux_data_with_taylor.R" ]] && Rscript --vanilla "${R_DIR}/flux_data_with_taylor.R" || log "[skip] flux_data_with_taylor.R"

# 6) CH4 emissions
[[ -f "${R_DIR}/plot_emissions_20century.R" ]] && Rscript --vanilla "${R_DIR}/plot_emissions_20century.R" || log "[skip] plot_emissions_20century.R"

# 7) Zonal stats
[[ -f "${R_DIR}/readzonal_values.R" ]] && Rscript --vanilla "${R_DIR}/readzonal_values.R" || log "[skip] readzonal_values.R"

# 8) Global sink
[[ -f "${R_DIR}/global_sink.R" ]] && Rscript --vanilla "${R_DIR}/global_sink.R" || log "[skip] global_sink.R"

log ">>> done"

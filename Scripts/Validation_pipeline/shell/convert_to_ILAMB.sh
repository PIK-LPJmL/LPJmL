#!/usr/bin/env bash
# convert_to_ILAMB.sh — adapted for the LPJmL pipeline
# This version:
#  - sources ../pipeline_config.env (if present) to get paths like ROOT_DIR, SIM_PATH, FIGURE_PATH
#  - keeps original logic but avoids hard-coded cluster paths when possible
#  - can still run standalone using your current shell environment
#
# Usage:
#   bash convert_to_ILAMB.sh [optional arguments...]
#
# Notes:
#   You can export overrides in your shell or edit pipeline_config.env:
#     ROOT_DIR, SIM_PATH, OUT_DIR, VALID_DATA_DIR, ILAMB_HELPERS, etc.
#
#!/bin/bash
# --- standard environment bootstrap (non-fatal) ---
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR_DEFAULT="$(cd "${SCRIPT_DIR}/.." 2>/dev/null || echo "${PWD}")"
CFG="${CFG:-${ROOT_DIR_DEFAULT}/pipeline_config.env}"
if [[ -f "${CFG}" ]]; then
  # shellcheck disable=SC1090
  source "${CFG}"
fi

# Common fallbacks
export ROOT_DIR="${ROOT_DIR:-${ROOT_DIR_DEFAULT}}"
export RAW_OUT="${RAW_OUT:-${ROOT_DIR}/output}"
export OUT_DIR="${OUT_DIR:-${ROOT_DIR}/output_post}"
export FIGURE_PATH="${FIGURE_PATH:-${ROOT_DIR}/figures}"
export VALID_DATA_DIR="${VALID_DATA_DIR:-${ROOT_DIR}/Data/valid/}"
# Convert LPJmL output to ILAMB format
# Compatible with LPJmL6 and LPJmL5.10
# ./convert_to_ilamb.sh LPJmL6 /your/custom/path/to/output

set -euo pipefail

####################################
# Configuration
####################################
# module purge
# source /p/system/modulefiles/defaults/piam/module_load_piam
# module load cdo
# module load nco
# . $HOME/bin/lpjload.sh

export ILAMB_ROOT="${ROOT_DIR}/ILAMB_sample"
export ILAMB_MODEL="$ILAMB_ROOT/MODELS"
export LPJROOT="${LPJROOT}"
terr_area="/p/projects/lpjml/benchmark_run_outputs/5.10/output/terr_area.nc"

MODEL_VERSION="${1:-LPJmL6}"   # Options: LPJmL6 or LPJmL5.10
LU="${2:-}"
LPJ="${MODEL_VERSION}${LU}"    # concat model + land use
LPJmL="${3:-${RAW_OUT}}"       # Optional third argument

DIR="${ILAMB_MODEL}/${LPJ}"
mkdir -p "$DIR"

echo "[INFO] Running conversion for: $MODEL_VERSION"
echo "[INFO] Using LPJmL output directory: $LPJmL"

####################################
# Variable Mapping
####################################

variable=(albedo gpp nbp npp rh ra biomass vegc firec flux_estabc flux_harvestc cSoil cSoil_1m runoff evap transp interc tas pr active_layer_thickness gw_store FCH4)
LPJvar=(malbedo mgpp anbp mnpp mrh mra agb vegc firec flux_estab flux_harvest soilc soilc_1m mrunoff mevap mtransp minterc tas pr maxthaw_depth gw_store ch4_emissions_wet)

if [[ "$MODEL_VERSION" == "LPJmL6" ]]; then
    index=(0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21)
else
    index=(0 1 2 3 4 6 7 8 9 10 11 13 14 15 16 19)
fi

####################################
# Functions
####################################

convert_core_variables() {
    for i in "${index[@]}"; do
        var="${variable[$i]}"
        lpj="${LPJvar[$i]}"
        mkdir -p "$DIR/$var"

        echo "[INFO] Processing $var ($lpj)"
        VARIABLE=$(jq -r '.variable' "$LPJmL/${lpj}.bin.json")
        UNIT=$(jq -r '.unit' "$LPJmL/${lpj}.bin.json")

        $LPJROOT/bin/bin2cdf -metafile -days -missing_value -999. -baseyear 1850 "$LPJmL/${lpj}.bin.json" "$DIR/$var/$var.nc"

        if [[ -z "$UNIT" || "$UNIT" == "null" ]]; then
            cdo setattribute,"$VARIABLE@units=unitless" "$DIR/$var/$var.nc" "$DIR/$var/${var}_fix.nc"
        else
            cdo setattribute,"$VARIABLE@units=$UNIT" "$DIR/$var/$var.nc" "$DIR/$var/${var}_fix.nc"
        fi

        mv "$DIR/$var/${var}_fix.nc" "$DIR/$var/$var.nc"
    done
}

create_empty_dirs() {
    var=(reco nee hfls evspsbl)
    for v in "${var[@]}"; do
        mkdir -p "$DIR/$v"
    done
}

postprocess_ilamb_variables() {
    [[ -f "$DIR/cSoil/cSoil.nc" ]] && ncrename -v SoilC,cSoilAbove1m "$DIR/cSoil/cSoil.nc"
    if [[ "$MODEL_VERSION" == "LPJmL6" ]]; then
        cdo -selyear,2002/2019 -setattribute,FCH4@units="g C m-2 d-1" -divdpm -selname,FCH4 "$DIR/FCH4/FCH4.nc" "$DIR/FCH4/FCH4_u.nc"
        cdo -timmax "$DIR/FCH4/FCH4_u.nc" "$DIR/FCH4/tmax.nc"
        cdo -ltc,10 "$DIR/FCH4/tmax.nc" "$DIR/FCH4/max_ok.nc"            # 1 where max <= VMAX
        cdo -setctomiss,0 "$DIR/FCH4/max_ok.nc" "$DIR/FCH4/max_ok0.nc"

        cdo -ifthen "$DIR/FCH4/max_ok0.nc" "$DIR/FCH4/FCH4_u.nc" "$DIR/FCH4/FCH4.nc"
        rm "$DIR/FCH4/max_ok.nc" "$DIR/FCH4/FCH4_u.nc" "$DIR/FCH4/max_ok0.nc" "$DIR/FCH4/tmax.nc"
    fi

    cdo sub "$DIR/rh/rh.nc" "$DIR/npp/npp.nc" "$DIR/nee/nee.nc"
    ncrename -v RH,nee "$DIR/nee/nee.nc"
    ncatted -a standard_name,nee,o,c,nee -a long_name,nee,o,c,net_ecosystem_exchange "$DIR/nee/nee.nc"

    if [[ "$MODEL_VERSION" == "LPJmL6" ]]; then
        cdo add "$DIR/rh/rh.nc" "$DIR/ra/ra.nc" "$DIR/reco/reco.nc"
        ncrename -v RH,reco "$DIR/reco/reco.nc"
        ncatted -a standard_name,reco,o,c,reco -a long_name,reco,o,c,ecosystem_respiration "$DIR/reco/reco.nc"
    fi

    [[ -f "$DIR/active_layer_thickness/active_layer_thickness.nc" ]] && ncrename -v maxthaw_depth,alt "$DIR/active_layer_thickness/active_layer_thickness.nc"
    [[ -f "$DIR/tas/tas.nc" ]] && ncrename -v temp,tas "$DIR/tas/tas.nc"
    [[ -f "$DIR/biomass/biomass.nc" ]] && ncrename -v AGB,biomass "$DIR/biomass/biomass.nc"

    cdo add "$DIR/evap/evap.nc" "$DIR/interc/interc.nc" "$DIR/evap/tmp.nc"
    cdo add "$DIR/evap/tmp.nc" "$DIR/transp/transp.nc" "$DIR/evspsbl/evspsbl.nc"
    ncrename -v evap,et "$DIR/evspsbl/evspsbl.nc"

    cdo mulc,0.8593156 "$DIR/evspsbl/evspsbl.nc" "$DIR/hfls/hfls2.nc"
    cdo setattribute,et@units="W/m^2" "$DIR/hfls/hfls2.nc" "$DIR/hfls/hfls_conv.nc"
    cdo chname,et,lat1 "$DIR/hfls/hfls_conv.nc" "$DIR/hfls/hfls.nc"
    rm -f "$DIR/evap/tmp.nc" "$DIR/hfls/hfls2.nc" "$DIR/hfls/hfls_conv.nc"

    cdo mul "$DIR/nbp/nbp.nc" $terr_area "$DIR/nbp/nbp_area.nc"
    cdo fldsum "$DIR/nbp/nbp_area.nc" "$DIR/nbp/nbp_global.nc"
    cdo --reduce_dim -copy "$DIR/nbp/nbp_global.nc" "$DIR/nbp/tmp.nc"
    rm -f "$DIR/nbp/nbp.nc"
    cdo setattribute,nbp@units="Pg yr-1" "$DIR/nbp/tmp.nc" "$DIR/nbp/nbp.nc"
    rm -f "$DIR/nbp/tmp.nc" "$DIR/nbp/nbp_area.nc"
}

####################################
# Main Execution
####################################

convert_core_variables
create_empty_dirs
postprocess_ilamb_variables

echo "[SUCCESS] ILAMB conversion completed for $MODEL_VERSION with LPJmL data from: $LPJmL"

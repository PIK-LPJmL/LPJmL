#!/usr/bin/env bash
# lpjml_postprocessing.sh — adapted for the LPJmL pipeline
# This version:
#  - sources ../pipeline_config.env (if present) to get paths like ROOT_DIR, SIM_PATH, FIGURE_PATH
#  - keeps original logic but avoids hard-coded cluster paths when possible
#  - can still run standalone using your current shell environment
#
# Usage:
#   bash lpjml_postprocessing.sh [optional arguments...]
#
# Notes:
#   You can export overrides in your shell or edit pipeline_config.env:
#     ROOT_DIR, SIM_PATH, OUT_DIR, VALID_DATA_DIR, ILAMB_HELPERS, etc.
#
#!/bin/bash
# --- standard environment bootstrap (non-fatal) ---

module load cdo
. $HOME/bin/lpjload.sh
module load nco

set -euo pipefail

########################################
# Environment bootstrap (centralized config)
########################################
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR_DEFAULT="$(cd "${SCRIPT_DIR}/.." 2>/dev/null || echo "${PWD}")"
CFG="${CFG:-${ROOT_DIR_DEFAULT}/pipeline_config.env}"
if [[ -f "${CFG}" ]]; then
  # shellcheck disable=SC1090
  source "${CFG}"
fi

# Defaults (only if not set by config)
export ROOT_DIR="${ROOT_DIR:-${ROOT_DIR_DEFAULT}}"
export SHELL_DIR="${SHELL_DIR:-${ROOT_DIR}/shell}"
export R_DIR="${R_DIR:-${ROOT_DIR}/R}"
export FIGURE_PATH="${FIGURE_PATH:-${ROOT_DIR}/figures}"
export LOG_DIR="${LOG_DIR:-${ROOT_DIR}/logs}"
export OUT_DIR="${OUT_DIR:-${ROOT_DIR}/output_post}"
export RAW_OUT="${RAW_OUT:-${ROOT_DIR}/output}"
export SIM_PATH="${SIM_PATH:-${RAW_OUT}}"

# Map legacy variables used in this script
LPJmL="${LPJmL:-${SIM_PATH}}"
RESULTS="${RESULTS:-${OUT_DIR}}"

# Benchmark output root (can be overridden in pipeline_config.env)
export LPJML_BENCHMARK_DIR="${LPJML_BENCHMARK_DIR:-${ROOT_DIR}/BENCHMARK-LPJmL6/LPJmL6_results/LPJmL6}"

########################################
# Logging Setup
########################################

LOG_DIR="$HOME/logs/lpjml_postprocessing"
mkdir -p "$LOG_DIR"

NOW=$(date +"%Y%m%d_%H%M%S")
LOG_FILE="$LOG_DIR/postprocessing_${NOW}.log"

exec > >(tee -a "$LOG_FILE") 2>&1

trap 'echo "[ERROR] Script failed at line $LINENO"; exit 1' ERR

echo "=========================================="
echo " LPJmL Postprocessing Script started"
echo " Timestamp: $(date)"
echo " Mode: ${1:-lu}"
echo " Logfile: $LOG_FILE"
echo "=========================================="

export LPJmL_bench="${LPJML_BENCHMARK_DIR}"
export LPJROOT="${LPJROOT}"
RESULTS="${2:-$SIM_PATH}"

terr_area="$RESULTS/output/terr_area.nc"
out2="output_post"
YEARS="2001,2002,2003,2004,2005,2006,2007,2008,2009"
YEARS2="1992,1993,1994,1995,1996,1997,1998,1999,2000,2001,2002,2003,2004,2005,2006,2007,2008,2009,2011,2012,2013,2014,2015,2016,2017,2018,2019"
echo "Using RESULTS directory: $RESULTS"

MODE="${1:-lu}"

if [ "$MODE" == "pnv" ]; then
    export LPJmL="$RESULTS/output_pnv"
    out="output_pnv"
    ext="_pnv"
else
    export LPJmL="$RESULTS/output"
    out="output"
    ext=""
fi

export LPJmL_bench="${ROOT_DIR}/BENCHMARK-LPJmL6/LPJmL6_results/LPJmL6"
prefix="LPJmL6"

LPJvar=(wetfrac ch4_ebullition ch4_plant_gas ch4_emissions ch4_emissions_wet ch4_oxidation ch4_sink ch4_litter gw_store gw_outflux mseepage mwater methanogenesis mevap mtransp minterc mgpp meansoilch4)
LPJvar2=(vegc litc soilc agb fpc wpc maxthaw_depth)

if [ "$MODE" == "lu" ]; then
    LPJvar+=(ch4_rice_em ch4_agr ch4_grassland)
    LPJvar2+=(pft_harvest.pft)
fi

index_var=($(seq 0 $((${#LPJvar[@]} - 1))))
index_var2=($(seq 0 $((${#LPJvar2[@]} - 1))))

convert_bin_to_nc() {
    echo "[INFO] Converting bin files to netCDF"
    for i in "${index_var[@]}"; do
        echo "  -> ${LPJvar[$i]}"
        $LPJROOT/bin/bin2cdf -metafile -days -missing_value -999. -baseyear 1850 "$LPJmL/${LPJvar[$i]}.bin.json" "$LPJmL/${LPJvar[$i]}.nc"
    done
    for i in "${index_var2[@]}"; do
        echo "  -> ${LPJvar2[$i]}"
        $LPJROOT/bin/bin2cdf -metafile -days -missing_value -999. -baseyear 1850 "$LPJmL/${LPJvar2[$i]}.bin.json" "$LPJmL/${LPJvar2[$i]}.nc"
    done
}

process_ch4_aggregation() {
    echo "[INFO] Aggregating CH4 components"

    cdo sub "$LPJmL/ch4_emissions_small.nc" "$LPJmL/ch4_ebullition_small.nc" "$LPJmL/tmp.nc"
    cdo sub "$LPJmL/tmp.nc"  "$LPJmL/ch4_plant_gas_small.nc" "$LPJmL/ch4_diffusion_small.nc"
    for decade in 80 90 00 10; do
        echo "  -> Decade $decade"
        cdo sub "$RESULTS/$out2/ch4_emissions_${decade}${ext}.nc" "$RESULTS/$out2/ch4_ebullition_${decade}${ext}.nc" "$RESULTS/$out2/tmp${ext}.nc"
        cdo sub "$RESULTS/$out2/tmp${ext}.nc" "$RESULTS/$out2/ch4_plant_gas_${decade}${ext}.nc" "$RESULTS/$out2/ch4_diffusion_${decade}${ext}.nc"
    done
    rm -f "$RESULTS/$out2/tmp${ext}.nc" "$LPJmL/tmp.nc"
}


process_benchmark_pre() {
    echo "[INFO] preprocessing benchmark outputs"

cdo add $LPJmL/soilc.nc $LPJmL/litc.nc $LPJmL/soilclitc.nc
ncrename -v SoilC,SOC $LPJmL/soilclitc.nc
cdo timmean -selyear,2009,2010,2011  $LPJmL/vegc.nc $LPJmL_bench/$prefix.VegC.2009.2011..280.720.1.nc
ncrename -v VegC,Biomass $LPJmL_bench/$prefix.VegC.2009.2011..280.720.1.nc
cdo timmean -selyear,1993/2011  $LPJmL/agb.nc $LPJmL_bench/$prefix.agb.1993.2011..280.720.1.nc
cdo timmean -selyear,2009,2010,2011 $LPJmL/mgpp_annual.nc $LPJmL_bench/$prefix.GPP.280.720.1971.2011.sum.365days_timmean.nc
cdo add $LPJmL/mevap_annual.nc $LPJmL/mtransp_annual.nc $LPJmL/tmp.nc
cdo add  $LPJmL/tmp.nc  $LPJmL/minterc_annual.nc $LPJmL/ET.nc
ncrename -v evap,ET $LPJmL/ET.nc
cdo timmean -selyear,2009,2010,2011 $LPJmL/ET.nc $LPJmL_bench/$prefix.ET.280.720.1971.2011.sum.365days_timmean.nc

}

process_ch4_emissions_zonsum() {
    echo "[INFO] Zonal sum of CH4 emissions"
    cdo selyear,2000,$YEARS "$RESULTS/$out2/ch4_emissions_area${ext}.nc" "$RESULTS/$out2/CH4_emissions_2000-2009_${ext}.nc"
    cdo zonsum "$RESULTS/$out2/CH4_emissions_2000-2009_${ext}.nc" "$RESULTS/$out2/CH4_emissions_zonsum${ext}.nc"
    cdo fldsum "$RESULTS/$out2/CH4_emissions_zonsum${ext}.nc" "$RESULTS/$out2/CH4_emissions_timeseries${ext}.nc"
    cdo timmean "$RESULTS/$out2/CH4_emissions_zonsum${ext}.nc" "$RESULTS/$out2/CH4_emissions_mean${ext}.nc"
    rm -f "${ROOT_DIR}/Data/valid/lpjml_aCH4_emissions_zonsum${ext}.nc"
    ln -sf "$RESULTS/$out2/CH4_emissions_mean${ext}.nc" "${ROOT_DIR}/Data/valid/lpjml_aCH4_emissions_zonsum${ext}.nc"

    echo "[INFO] Zonal sum of wetland frrac"
    cdo selyear,2000,$YEARS "$RESULTS/$out2/wetfrac_area${ext}.nc" "$RESULTS/$out2/wetlandfrac_2000-2009_${ext}.nc"
    cdo zonsum "$RESULTS/$out2/wetlandfrac_2000-2009_${ext}.nc" "$RESULTS/$out2/wetlandfrac_zonsum${ext}.nc"
    cdo fldsum "$RESULTS/$out2/wetlandfrac_zonsum${ext}.nc" "$RESULTS/$out2/wetlandfrac_timeseries${ext}.nc"
    cdo timmean "$RESULTS/$out2/wetlandfrac_zonsum${ext}.nc" "$RESULTS/$out2/wetlandfrac_mean${ext}.nc"
    rm -f "${ROOT_DIR}/Data/valid/lpjml_wetlandfrac_zonsum$ext.nc"
    ln -sf "$RESULTS/$out2/wetlandfrac_mean${ext}.nc" "${ROOT_DIR}/Data/valid/lpjml_wetlandfrac_zonsum$ext.nc"

}

process_ch4_rice_lu_only() {
    if [ "$MODE" == "lu" ]; then
        echo "[INFO] Processing CH4 rice emissions (LU only)"
        rice_harvested_area="${ROOT_DIR}/postprocessing/lpjinput_rice_all_area.nc"
        cdo yearsum "$LPJmL/ch4_rice_em.nc" "$LPJmL/ch4_rice_em_annual.nc"
        cdo mul -mulc,10 "$LPJmL/ch4_rice_em_annual.nc" "$rice_harvested_area" "$RESULTS/$out2/ch4_rice_em_gr.nc"
        cdo fldsum "$RESULTS/$out2/ch4_rice_em_gr.nc" "$RESULTS/$out2/ch4_rice_timeseries.nc"
        for decade in 80 90 00 10; do
            case $decade in
               80) start=1980; end=1989 ;;
               90) start=1990; end=1999 ;;
               00) start=2000; end=2009 ;;
               10) start=2010; end=2019 ;;
            esac
            cdo timmean -seldate,${start}-07-01,${end}-07-01 "$RESULTS/$out2/ch4_rice_timeseries.nc" "$RESULTS/$out2/ch4_rice_timeseries_${decade}.nc"
        done
    fi
}

process_fpc_maps() {
    echo "[INFO] Generating FPC maps"
    cdo selyear,$YEARS2 "$LPJmL/fpc_small.nc" "$RESULTS/$out2/fpc_92-19${ext}.nc"
    cdo select,name=FPC,level=2,3,6 "$RESULTS/$out2/fpc_92-19${ext}.nc" "$RESULTS/$out2/fpc_br_ev$ext.nc"
    cdo timmean -vertsum "$RESULTS/$out2/fpc_br_ev$ext.nc" "$RESULTS/$out2/fpc_br_ev_sum$ext.nc"
    cdo select,name=FPC,level=4,7,9 "$RESULTS/$out2/fpc_92-19${ext}.nc" "$RESULTS/$out2/fpc_br_dec$ext.nc"
    cdo timmean -vertsum "$RESULTS/$out2/fpc_br_dec$ext.nc" "$RESULTS/$out2/fpc_br_dec_sum$ext.nc"
    cdo select,name=FPC,level=5,8 "$RESULTS/$out2/fpc_92-19${ext}.nc" "$RESULTS/$out2/fpc_ne_ev$ext.nc"
    cdo timmean -vertsum "$RESULTS/$out2/fpc_ne_ev$ext.nc" "$RESULTS/$out2/fpc_ne_ev_sum$ext.nc"
    cdo timmean -select,name=FPC,level=10 "$RESULTS/$out2/fpc_92-19${ext}.nc"  "$RESULTS/$out2/fpc_ne_dec_sum$ext.nc"
    cdo select,name=FPC,level=11,12,13,14 "$RESULTS/$out2/fpc_92-19${ext}.nc"  "$RESULTS/$out2/fpc_herb$ext.nc"
    cdo timmean -vertsum "$RESULTS/$out2/fpc_herb$ext.nc" "$RESULTS/$out2/fpc_herb_sum$ext.nc"
    cdo timmean -select,name=FPC,level=15 "$RESULTS/$out2/fpc_92-19${ext}.nc"  "$RESULTS/$out2/fpc_moss$ext.nc"
    cdo timmean -select,name=FPC,level=2,3,4,5,6,7,8,9,10 "$RESULTS/$out2/fpc_92-19${ext}.nc"  "$RESULTS/$out2/fpc_treecover$ext.nc"
    cdo timmean -vertsum "$RESULTS/$out2/fpc_treecover$ext.nc" "$RESULTS/$out2/fpc_treecover_sum$ext.nc"
}

process_timeseries_and_area_aggregation() {
    echo "[INFO] Time series and area-aggregation for LPJvar"
    for i in "${index_var[@]}"; do
        var=${LPJvar[$i]}
        echo "  -> Processing $var"
        cdo yearsum "$LPJmL/${var}.nc" "$LPJmL/${var}_annual.nc"
        varname_netcdf=$(ncdump -h "$LPJmL/${var}_annual.nc" | \
              grep -E '^[[:space:]]*(float|double|int|short)' | \
              awk '{print $2}' | cut -d'(' -f1 | \
              grep -viE '^lat$|^lon$|^time$|^lat_bnds$|^lon_bnds$|^time_bnds$|^nv$' | \
              head -n1)
        if [ -z "$varname_netcdf" ]; then
          echo "⚠️ No valid data variable found – skipping file."
        continue
        fi
        ncatted -O -a units,"$varname_netcdf",o,c,"gCH4/m2/year" "$LPJmL/${var}_annual.nc"

        cdo seldate,1980-07-01,2019-07-01 "$LPJmL/${var}_annual.nc" "$LPJmL/${var}_small.nc"
        if [ "${var}" = "ch4_emissions_wet" ]; then
            cdo mul "$LPJmL/${var}_small.nc" "$RESULTS/$out2/wetfrac_area.nc" "$RESULTS/$out2/${var}_area${ext}.nc" || {
              echo "[ERROR] cdo mul failed for variable $var (using wetfrac_area)"
              exit 1
            }
            echo " -> Processing $var with wetfraction"
        else
            cdo mul "$LPJmL/${var}_small.nc" "$terr_area" "$RESULTS/$out2/${var}_area${ext}.nc" || {
              echo "[ERROR] cdo mul failed for variable $var"
              exit 1
            }
        fi
        cdo zonsum "$RESULTS/$out2/${var}_area${ext}.nc" "$RESULTS/$out2/${var}_area_80-19_zonsum${ext}.nc"
        cdo timmean "$RESULTS/$out2/${var}_area_80-19_zonsum${ext}.nc" "$RESULTS/$out2/${var}_area_80-19_zonsum_mean${ext}.nc"
        for dec in 80 90 00 10; do
            case $dec in
               80) start=1980; end=1989 ;;
               90) start=1990; end=1999 ;;
               00) start=2000; end=2009 ;;
               10) start=2010; end=2019 ;;
            esac
            cdo timmean -seldate,${start}-07-01,${end}-07-01 "$RESULTS/$out2/${var}_area${ext}.nc" "$RESULTS/$out2/tmp${ext}.nc"
            cdo fldsum "$RESULTS/$out2/tmp${ext}.nc" "$RESULTS/$out2/${var}_${dec}${ext}.nc"
        done
        rm -f "$RESULTS/$out2/tmp${ext}.nc"
        cdo fldsum "$RESULTS/$out2/${var}_area${ext}.nc" "$RESULTS/$out2/${var}_timeseries${ext}.nc"
    done

    echo "[INFO] Time series and area-aggregation for LPJvar2"
    for i in "${index_var2[@]}"; do
        var=${LPJvar2[$i]}
        echo "  -> Processing $var"
        cdo seldate,1980-07-01,2019-07-01 "$LPJmL/${var}.nc" "$LPJmL/${var}_small.nc"
        for dec in 80 90 00 10; do
            case $dec in
               80) start=1980; end=1989 ;;
               90) start=1990; end=1999 ;;
               00) start=2000; end=2009 ;;
               10) start=2010; end=2019 ;;
            esac
            cdo timmean -seldate,${start}-07-01,${end}-07-01 "$LPJmL/${var}_small.nc" "$RESULTS/$out2/tmp${ext}.nc"
            cdo fldsum "$RESULTS/$out2/tmp${ext}.nc" "$RESULTS/$out2/${var}_${dec}${ext}.nc"
        done
        rm -f "$RESULTS/$out2/tmp${ext}.nc"
        cdo fldsum "$LPJmL/${var}_small.nc" "$RESULTS/$out2/${var}_timeseries${ext}.nc"
    done
}

echo "[INFO] Starting LPJmL postprocessing..."

convert_bin_to_nc
process_timeseries_and_area_aggregation
process_ch4_emissions_zonsum
process_ch4_aggregation
process_ch4_rice_lu_only
process_fpc_maps
process_benchmark_pre

echo "=========================================="
echo "[SUCCESS] LPJmL Postprocessing finished."
echo "Logfile saved: $LOG_FILE"
echo "End Timestamp: $(date)"
echo "=========================================="

# ILAMB evaluation of LPJmL benchmark runs: non-standard choices

This document lists everything in the ILAMB evaluation of LPJmL that deviates
from a standard ILAMB setup (ILAMB's own `ilamb.cfg` and CMOR-named model
output): how LPJmL outputs are made comparable to the reference data, which
reference data we prepared ourselves, the custom ILAMB configuration and code,
and the known limitations. Each choice comes with its justification and, where
available, a reference.

Software: ILAMB 2.7.3, shared install in `/p/projects/lpjml/scripts/ilamb`
(Collier et al., 2018). Reference data: `/p/projects/lpjml/reference_data/iLAMB`
(`ILAMB_ROOT`). All files named below are in `benchmark/ilamb_utils/` (layout
in `README.md`) unless a path is given.

## Contents

- [Prerequisites](#prerequisites): LPJmL outputs and settings a run needs

1. [Workflow](#1-workflow)
2. [General conventions](#2-general-conventions)
3. [Variables: LPJmL side and reference side](#3-variables-lpjml-side-and-reference-side)
4. [Reference data prepared for this evaluation](#4-reference-data-prepared-for-this-evaluation)
5. [Deviations from ILAMB's ilamb.cfg](#5-deviations-from-ilambs-ilambcfg)
6. [Known limitations and open questions](#6-known-limitations-and-open-questions)
7. [Constants and their origin](#7-constants-and-their-origin)
8. [References](#8-references)

---

## Prerequisites

What an LPJmL run needs for a complete and comparable report. A missing
output only leaves the run out of the comparisons that need it (2.4), but a
setting that differs from the list below gives values that no longer mean
what the reference data mean, without any error. The benchmark runs
(`transient_methane_lu`, 1901–2019) fulfil all of it.

**Software**: `bin2cdf` (`make utils`), R with lpjmlkit, ncdf4 and sf from the
`piam` module, the shared ILAMB install and the reference data in
`ILAMB_DATA`; `ilamb_report.sh` loads the modules (`README.md`).

### Outputs

All outputs of a run in one simulation directory, as raw or clm files
`<file>.bin` with JSON metadata `<file>.bin.json` (`"output_metafile" : true`,
`"json_suffix" : ".json"`), not as NetCDF. They are found by the `"name"` field
of the metadata (2.1); each name may occur only once in the directory. Daily
outputs are skipped (2.4).

| Output (`"name"`) | Time step | Used for | Notes |
|---|---|---|---|
| `grid` | – | all, by `bin2cdf` | found by file name: `grid.bin.json` |
| `terr_area` | once | land fraction and cell area `sftlf.nc` (2.3) | required, the report stops without it |
| `gpp` | monthly | GPP, ecosystem respiration (`gpp - npp + rh`) | |
| `rh`, `npp` | monthly | ecosystem respiration, NEE (`rh - npp`) | |
| `vegc` | annual or monthly | biomass | |
| `evap`, `transp`, `interc` | monthly | evapotranspiration | |
| `runoff` | monthly | runoff | |
| `prec`, `temp` | monthly | forcings, relationships | |
| `bnf` | annual or monthly | nitrogen fixation | |
| `ch4_emissions_wet` | monthly | methane | methane runs only; definition changed after the benchmark run 6.2.0 (3.7) |
| `albedo` | monthly | albedo | |
| `maxthaw_depth` | monthly or annual | active layer thickness, permafrost | of monthly outputs, December is used (3.11) |
| `burntarea` | annual or monthly | burned area | monthly would allow RMSE and annual cycle (2.2) |
| `pft_harvestc` | annual | crop yields, site series | |
| `cftfrac` | annual | crop yields: weights and mask (3.14) | not in `ILAMB_VARS`; read by `convert_pft_harvestc.R` from the directory of `pft_harvestc` and found by file name (`cftfrac.bin.json`, lpjmlkit's `find_varfile`) |
| `fpc` | annual | land cover | |
| (`soilc_1m`) | | soil carbon, disabled (3.5) | |

"Monthly" is required where `lpjml.cfg` computes the RMSE: ILAMB's RMSE of
gridded data uses the annual cycle and fails for annual data (2.2). The
outputs must cover the periods of the reference data, which lie within
1979–2019 (GPCP from 1979, ESA CCI land cover until 2019); ILAMB compares the
years that model and reference share. The unit strings in the metadata must
stay as LPJmL writes them, ILAMB converts by them (2.2). All runs were made on
the 0.5° grid; other resolutions are untested.

### Settings

| Setting | Value | Why |
|---|---|---|
| `"landuse"` | `"yes"` | the reference data include land use, and the yields need crops; PNV runs are not meant to match them (1) |
| `"landfrac_from_file"` | `true` | `coord.area` and `terr_area` without ocean, the area of the land cover reference data and of `sftlf.nc` (2.3) |
| `"grid_scaled"` (older name `"pft_output_scaled"`) | `false` | `pft_harvestc` per m² of the crop stand. With `true` it is per m² of cell, and the yields of `convert_pft_harvestc.R`, which does not check this, would be multiplied by the crop fraction (3.14) |
| `"separate_harvests"` | `true` | `pft_harvestc` and `cftfrac` hold the first harvest of each calendar year, a second one goes to `pft_harvestc2` and `cftfrac2`, which are not read (3.14). With `false`, the harvests of a year are added up while `cftfrac` keeps the area of the last one, so a year with two harvests doubles the yield |
| `"fire"`, `"prescribe_burntarea"` | `"spitfire"`, `false` | `burntarea` is only computed by SPITFIRE (`dailyfire.c`); with prescribed burnt area, the input would be compared with GFED |
| `"prescribe_landcover"` | `"no_landcover"` | with prescribed FPC, the land cover comparison would compare the input |
| `"with_nitrogen"` | `"lim"` | `bnf` comes from the nitrogen cycle |
| `"with_methane"` | `true` | `ch4_emissions_wet` exists only in methane runs (3.7) |

## 1. Workflow

| Step | Script | What it does |
|---|---|---|
| Select runs and simulations | `benchmark/run_ilamb_default.sh` | Takes output directories of LPJmL versions, evaluates `transient_methane_lu` by default (`runs_subset`, `single_report` options), names runs by the version in their path, starts one report per simulation in parallel. |
| One report | `ilamb_report.sh` | Finds the outputs in `ILAMB_VARS`, converts them in parallel on a compute node (`convert/convert_outputs.sh`), runs ILAMB with `lpjml.cfg`, then deletes ILAMB's `.nc` analysis files from `_build` (only used for the download links in the report tables; about 60 % of the report size). |
| Conversion | `convert/convert_outputs.sh` | Converts each output with `bin2cdf`, or with the R script `convert_<output>.R` if there is one. |
| R converters | `convert/`: `convert_maxthaw_depth.R`, `convert_burntarea.R`, `convert_pft_harvestc.R`, `convert_fpc.R`, `convert_terr_area.R` (shared code in `ilamb_ncdf.R`) | Quantities that `bin2cdf` and ILAMB expressions cannot compute (section 3), and the land fraction of each run (2.3). They read the outputs with lpjmlkit; R with lpjmlkit and ncdf4 comes from the `piam` module, which `ilamb_report.sh` loads. |
| Custom confrontation | `ConfPermafrostLPJmL.py` in `/p/projects/lpjml/scripts/ilamb/plugins` (shared ILAMB install) | Permafrost extent from the active layer thickness (3.12). The `ilamb-run` wrapper puts `plugins/` on `PYTHONPATH`. |
| Reference data preparation (one-off) | `reference_data/`: `monfreda_to_ilamb.R`, `cybench_to_ilamb.R`, `faostat_to_ilamb.R`, `esacci_to_ilamb.R`, `hansen_to_ilamb.sh` + `hansen_to_ilamb.R` | Crop yields and land cover reference data (section 4). |
| Site time series (post-processing) | `site_series.R` | Adds CY-Bench and FAOSTAT yield time series per country against the LPJmL runs and their link to a finished report (4.6); called by `ilamb_report.sh`. |
| Viewing | `download_ilamb.sh` | Makes the report work when opened from a file (the overview scores in `scalars.js` instead of loading `scalars.json`), deletes leftover `.nc` files and ILAMB's `.pkl` cache of the runs (only reused by a rerun of `ilamb-run` in the same `_build`, which `ilamb_report.sh` deletes first), packs `_build` into `<report_dir>/<name>.tar.gz` (one file downloads much faster than about thousand small ones) with its images reduced to 256 colours (about three times smaller, a few seconds; slightly changes some colours, `_build` keeps the originals), and prints how to download it with `scp`, unpack it with `tar` and open it; called by `ilamb_report.sh`. |

**Default simulation `transient_methane_lu`.** The land use simulation with
methane is the most complete benchmark setup: it includes land use, like the
observations, and has the methane outputs. PNV simulations (potential natural
vegetation) are not meant to match observations: they would get systematically
worse scores, and since ILAMB colours its overview relative to the other models
in a report, they would also distort the colours of the land use runs. Other
simulations can still be chosen with `runs_subset`.

**Compute resources.** The conversions use one srun task per output, at most
32 (4 GB each, for the R converters); with more outputs, each task converts
several. The `priority` QOS allows 64 CPUs per user, so a second report can
convert at the same time.
ILAMB uses one MPI task per model–confrontation pair, at most 32, with 8 GB per
task. ILAMB distributes these pairs over its tasks, so more tasks than pairs
stay idle. The cluster allows at most 5468 MB per CPU (`MaxMemPerCPU`), so a
task with 8 GB gets 2 CPUs, and 32 tasks use the 64 CPUs per user of the
`priority` QOS.

## 2. General conventions

### 2.1 Finding outputs and naming variables

- **Outputs are found by the `"name"` field** in their `*.bin.json` metadata, not
  by file name, because file names differ between versions (e.g. `mgpp.bin` in
  5.x, `gpp.bin` in 6.x, both with `"name" : "gpp"`).
- **NetCDF variables keep the LPJmL name** (`bin2cdf -metafile <name>`), so
  `lpjml.cfg` refers to LPJmL names. Where ILAMB's variable has another name,
  `derived` gives the LPJmL name (e.g. `variable = "pr"`, `derived = "prec"`),
  and derived expressions are written in LPJmL names (e.g. `derived = "transp
  + evap + interc"`).
- **Converters**: an output that needs more than a conversion has an R script
  `convert_<output>.R` (section 3), which `convert_outputs.sh` runs instead of
  `bin2cdf`. It writes the quantity it computes under ILAMB's name (`alt`,
  `burntArea`, `yield_<crop>`, `treeFrac` etc.). The converters read the
  outputs with lpjmlkit (`read_io`, `find_varfile` for `cftfrac`,
  `calc_cellarea`) and put the cells on the lon/lat grid with lpjmlkit
  (`transform(to = "lon_lat")`); `ilamb_ncdf.R` only writes the result.

### 2.2 Units and time axis

- **Units are converted by ILAMB** (cf_units/UDUNITS) from the unit strings in
  the LPJmL metadata (`gC/m2/month`, `mm/month`, `kgC/m2`, `Celsius`, `hectare`,
  `unitless`). This was checked: the global values are plausible (6.1.12: GPP
  130 Pg yr⁻¹ in 2001–2010, biomass 496 Pg in 2010, integrated by ILAMB over
  LPJmL's cell area, 2.3; over the full grid cells, as before `sftlf.nc`, they
  were 143 Pg yr⁻¹ and 552 Pg).
- **`bin2cdf -days`** writes a day-based time axis with time bounds, which ILAMB
  needs to compare time periods. The R converters write time bounds from the
  dates of the time steps that lpjmlkit gives (first to last day of each month
  or year, `days since 1850-01-01`, `standard` calendar).
- **Annual model outputs and monthly reference data**: ILAMB averages the
  reference data to the model's annual time steps (`MakeComparable` in
  `ilamblib.py`, `coarsenInTime` in `Variable.py`). Converters of annual
  outputs must therefore deliver the annual mean of the monthly quantity
  (section 3.4).
- **Months of 30.44 days**: LPJmL's monthly fluxes (`gC/m2/month`,
  `mm/month`) are totals over the calendar month of 28 to 31 days, but
  UDUNITS converts `month` as a twelfth of the year, 30.44 days. ILAMB's
  monthly rates are therefore 8.0 % too low in February, 1.4 % too low in
  30-day months and 1.9 % too high in 31-day months. Annual means change by
  less than 0.2 % (6.1.12, 2001–2010: GPP +0.16 %, transpiration +0.08 %),
  but the annual cycles and the monthly RMSE get a small sawtooth. Converting
  the monthly outputs to daily rates (divided by the days of each month, unit
  `g m-2 d-1` or `mm d-1`) would remove it.
- **ILAMB's RMSE of gridded data uses the annual cycle** and fails for annual
  data. `skip_rmse = True` is therefore set for confrontations where the model
  data is annual (burned area, land cover); with `rmse_score_basis = "series"`
  gridded datasets could instead be compared by the RMSE of the series. Site
  data (FLUXNET, CALM) are not affected: their analysis computes the
  RMSE of the series and of the time-centralized series
  (`ilamblib.AnalysisMeanStateSites`), no annual cycle involved.

### 2.3 Grid and reference area

LPJmL's stand fractions, together with the lake and reservoir fractions, add
up to 1 of LPJmL's cell area `coord.area` (`check_stand_fracs.c`), which is
written as the output `terr_area`. With `landfrac_from_file` (all benchmark
runs from 5.8.9 on), `coord.area` is the grid cell area times the land
fraction, i.e. without ocean (`celldata.c`). LPJmL's cover fractions,
`cftfrac` and the land use inputs (`landuse.c`) therefore refer to the land and
inland water area of the cell, and so do the cover fractions in the reference
data we prepared (section 4).

The full grid cell area is computed with lpjmlkit's `calc_cellarea()`, which
equals LPJmL's `cellarea()` (`src/tools/coord.c`) before the multiplication
with the land fraction. It is used where the reference data refer to the whole
grid cell: burned area (3.4) and the harvested area of Monfreda (4.1). The
minimum crop fraction of the yields (3.14) thus refers to the area without
ocean in LPJmL but to the full cell in Monfreda; this only matters in coastal
cells.

**ILAMB's model area.** All gridded LPJmL outputs are per m² of `coord.area`.
ILAMB integrates a model over the cell areas times the land fraction that it
finds as the variables `areacella` and `sftlf` in the model directory
(`ModelResult._getGridInformation`); without them it uses the full grid cell,
which inflates LPJmL's global totals by the ocean part of the coastal cells
(6.1.12: 9 % of the area, 11 % of the biomass, 2.2). Therefore
`convert_terr_area.R` writes `MODELS/<run>/sftlf.nc` from the output
`terr_area`:

- `areacella`: the full grid cell area (`calc_cellarea()`) in m², for every
  cell of the lon/lat grid;
- `sftlf`: `terr_area` in % of `areacella`, 0 outside the run's cells.

`areacella × sftlf` is then `coord.area`, and ILAMB uses it for the totals,
the area-weighted means and the basin means of the runoff (Dai), and for the
land fraction mask of the permafrost extent (3.12). Both variables are on the
grid of the other converted outputs (`to_lon_lat()` in `ilamb_ncdf.R`), as
ILAMB applies them to every model variable of the same shape without checking
the coordinates. `areacella` is written too, because otherwise ILAMB takes the
cell areas from the `lat_bnds` of whichever file it lists first. `sftlf`
includes inland water (lakes and reservoirs), as `coord.area` does. Every
benchmark run from 5.8.9 on has `terr_area`, and `ilamb_report.sh` stops if a
run lacks it, since that run would be integrated over the full cells and its
totals would not be comparable with those of the other runs.

### 2.4 Missing and daily outputs

Outputs that a run does not have (e.g. `prec`, `temp` in 5.x benchmark runs)
are skipped with a warning, and ILAMB leaves the run out of the affected
confrontations. Nothing in the conversion can replace them.

Daily outputs (more than 12 time steps per year, e.g. `temp` in the 6.0.0 and
6.0.1 runs) are skipped the same way: ILAMB's reference data are monthly or
coarser, and as NetCDF on the global grid a daily output takes about 35 GB,
which is slow to convert and likely too large for ILAMB's memory per task.

## 3. Variables: LPJmL side and reference side

Each subsection gives the ILAMB variable, the LPJmL output(s) and their
conversion, the reference data and the reasons for the choices.

### 3.1 Biomass

- **LPJmL**: `vegc` (gC m⁻², total vegetation carbon), `derived = "vegc"`.
- **References**: ESA CCI Biomass (Santoro and Cartus, 2021), Saatchi et al.
  (2011).
- **Choices**: ILAMB's `scale_factor = 0.714` for ESA CCI (× 0.5 carbon per
  biomass / 0.7 above-ground share) is kept from `ilamb.cfg`. It converts
  above-ground biomass to total carbon, which is what `vegc` contains.
- **Thurner et al. (2014) is left out**, although the TRENDY report and
  ILAMB's `ilamb.cfg` include it: its 0.5° file (`biomass/Thurner/`) gives
  the total forest carbon (stem, branches, foliage, roots) per m² of forest
  in each cell, not per m² of the cell. Check: the file adds up to 174 Pg C
  for 30–80°N, while Thurner et al. (2014) report 79.7 Pg C (boreal 40.7,
  temperate broadleaf and mixed 24.5, temperate conifer 14.5). Cells with
  less than 10 % tree cover (Hansen et al., 2013) still have a median of
  1.6 kg C m⁻², and the file times the Hansen tree cover adds up to 62 Pg C.
  ILAMB would compare it with the cell mean of `vegc`, which includes the
  non-forest part of each cell, so LPJmL looked too low: 6.1.12 had 127 Pg C
  in the reference cells against 174 Pg C (bias −0.81 kg m⁻²; the TRENDY
  report has the same problem, LPJmL 147 against 173 Pg C), although it is
  rather too high against the published 80 Pg C of the forests alone. The
  bias and bias score of this comparison are not meaningful.

### 3.2 Gross primary productivity

- **LPJmL**: `gpp` (gC m⁻² month⁻¹). No conversion.
- **References**: FLUXNET2015 sites (file reference: Reichstein et al., 2007),
  FLUXCOM (Jung et al., 2019), WECANN (Alemohammad et al., 2017).

### 3.3 Ecosystem respiration and net ecosystem exchange

- **LPJmL**: `derived = "gpp - npp + rh"` for respiration and
  `derived = "rh - npp"` for NEE; `ra` is not used.
- **References**: FLUXNET2015 for both, FLUXCOM (Jung et al., 2019) for
  respiration.
- **Choices**: ILAMB's `ilamb.cfg` uses `ra + rh` for respiration and
  `ra + rh - gpp` for NEE. In LPJmL outputs, GPP ≠ NPP + Ra: in 6.1.12, GPP is
  about 10% larger than NPP + Ra summed over the globe, with up to 104 gC m⁻²
  difference in a single cell and month. LPJmL's `ra` lacks the carbon costs
  of N fixation and N recovery, which are subtracted from the assimilation
  before NPP (`daily_natural.c`) and leave the ecosystem, and it includes the
  reproduction carbon (`turnover_tree.c`, `turnover_grass.c`), which goes to
  the litter. GPP − NPP is therefore LPJmL's actual autotrophic respiration.
  `rh - npp` is LPJmL's net ecosystem production with reversed sign and
  consistent with its carbon balance. It was also used in the earlier ILAMB
  configuration of lpjmlstats (version 0.10.3). NEE is not in the TRENDY
  2023 ILAMB report.
- **Respiration and NEE agree**: with `gpp - npp + rh`, Reco − GPP is the
  NEE of `rh - npp`, as in the partitioning of FLUXNET, where NEE = Reco − GPP
  by construction. `ra + rh` would break this: in 6.1.12, 2001–2010, it is
  109.8 Pg C yr⁻¹ against 121.6 Pg C yr⁻¹ of GPP − NPP + RH (GPP 129.9,
  NPP 63.6, Ra 54.4, Rh 55.4), so Reco − GPP would be −20.1 while NEE is
  −8.3 Pg C yr⁻¹. The definition is a workaround as long as `ra` ≠ GPP − NPP
  in LPJmL.
- **FLUXCOM NEE is left out** (commented out in `lpjml.cfg`), as in ILAMB's
  `ilamb.cfg`: its global mean, −24 Pg C yr⁻¹ over the LPJmL cells in the
  6.1.12 report (LPJmL −7.8 Pg C yr⁻¹), is not constrained by the method,
  which does not capture the effects of disturbance, land use and site
  history on the sink (Jung et al., 2020); only its patterns in time are
  meaningful. Its bias would score a plausible sink as poor.

### 3.4 Burned area

- **LPJmL**: `burntarea` (ha per cell; annual in the benchmark runs), converted
  by `convert_burntarea.R` to % of the cell area: burnt area / cell area × 100,
  divided by 12 for annual outputs. Monthly outputs are converted per month,
  without division.
- **Reference**: GFED4.1s, monthly burned area in % of the cell including small
  fires (van der Werf et al., 2017).
- **Choices**: ILAMB averages the monthly GFED data to annual means when the
  model is annual (section 2.2). An annual burnt area / 12 is the mean monthly
  burned fraction, so both sides have the same meaning. The burnt area is
  divided by the full grid cell area (lpjmlkit's `calc_cellarea()`), because
  GFED's burned fraction refers to the whole grid cell. LPJmL computes the
  burnt area from its cell area without ocean (`coord.area * stand->frac *
  fire_frac` in `dailyfire.c`, section 2.3), so in coastal cells the result is
  smaller than LPJmL's own burned fraction. ILAMB weights the model's means
  with LPJmL's cell area (`sftlf.nc`, 2.3), which differs from the full cell
  only in coastal cells. `skip_rmse = True`, because ILAMB's
  RMSE needs monthly data. Check: 2001–2016 LPJmL 6.1.12 5.8 Mkm² yr⁻¹, GFED4.1s 4.7 Mkm² yr⁻¹.

### 3.5 Soil carbon (disabled)

- **LPJmL**: `soilc_1m` (kgC m⁻², meant as the soil carbon of the top metre),
  as `derived = "soilc_1m"` for ILAMB's `cSoilAbove1m`.
- **References**: HWSD (FAO et al., 2012), NCSCDv2.2 (Hugelius et al., 2013),
  both for the top metre (the files add up to 1376 and 475 Pg).
- **Disabled until `soilc_1m` is fixed (LPJmL issue 442)**: the sections are
  commented out in `lpjml.cfg`, and `soilc_1m` is not in `ILAMB_VARS`.
  `fwriteoutput.c` adds the thickness of a layer to the depth before it
  checks for 1 m, so with the layers of 0.2, 0.3 and 0.5 m the loop ends
  before the third layer, whose bottom is at 1 m. `soilc_1m` thus holds the
  below-ground litter and the top 0.5 m only (6.1.12, December 2010: 1719 Pg,
  against 2774 Pg of `soilc`). In the benchmark runs 6.0.3 to 6.1.0, the depth
  was also not reset for each stand (fixed in 6.1.3), so nearly all cells hold
  the litter only. 6.1.12 already had 1709 Pg against 1338 Pg of HWSD in the
  shared cells, so a corrected output would show a larger excess.
- **Choices once fixed**: ILAMB's soil carbon variable is `cSoilAbove1m`, and
  HWSD and NCSCD describe the top metre, so `soilc_1m` is the matching output.
  `soilc` covers the rooted layers down to 3 m (`forrootsoillayer`, long name
  "Soil Carbon in top 3 m") and would compare 3 m with 1 m data. The TRENDY
  report shows 3630 Pg for LPJmL against 1330 Pg for HWSD, which fits a
  comparison of total soil carbon (TRENDY models report `cSoil`).
- **To enable it again**: uncomment the soil carbon sections in `lpjml.cfg`
  and add `soilc_1m` to `ILAMB_VARS` in `ilamb_report.sh`; runs made before
  the fix should be left out of the comparison.

### 3.6 Nitrogen fixation

- **LPJmL**: `bnf` (gN m⁻²), as `derived = "bnf"` for ILAMB's `fBNF`.
- **Reference**: Davies-Barnard and Friedlingstein (2020), one mean field for
  1980–2019 for **natural ecosystems**.
- **Choice and caveat**: LPJmL's `bnf` also contains fixation by crops and on
  managed grassland (`nuptake_crop.c`, `nuptake_grass.c`), so LPJmL is
  expected to be higher in agricultural regions. Natural-only fixation is not in
  the benchmark outputs. Check: 6.1.12 108.5 Tg N yr⁻¹ globally, 95.6 against
  87.9 Tg N yr⁻¹ where both have data.

### 3.7 Methane

- **LPJmL**: `ch4_emissions_wet` (gC m⁻² month⁻¹), as `derived =
  "ch4_emissions_wet"` for ILAMB's `FCH4`.
- **Reference**: FLUXNET-CH4 monthly wetland fluxes at 82 sites, 2006–2019
  (`FCH4_F_ANN_monthly_wetland_tier1.nc`; FLUXNET-CH4: Delwiche et al., 2021;
  the file has no reference attribute).
- **Choices**: `ch4_emissions_wet` is the flux **per m² of one stand**,
  without weighting by the stand fraction of the cell
  (`update_daily_cell.c`, `plant_gas_transport.c`): of the wetland stand in
  cells that have one, otherwise of the natural stand. The wetland flux
  matches eddy covariance fluxes of wetland sites. The natural stand stands
  in where LPJmL's wetland area, which follows from the CTI and the water
  table (`update_wetland.c`), is zero, since its soil can still be wet
  enough to emit methane. Cells have at most one wetland stand during the
  daily flux calculation, and in 2010 of 6.1.12, 25,910 of the 26,852 cells
  with a wetland stand also had a natural stand, with a median wetland share
  of 13 %; adding both fluxes, as an intermediate version did, would have
  counted both stands as if each covered the whole area. Cells with neither
  stand (e.g. cropland only) have 0. The value is not an emission per cell
  area; budgets need `ch4_emissions`. Its internal name is `FCH4`, and
  `fwriteoutput.c` converts it from gCH₄ to gC "for ILAMB comparison". It is a
  net flux: emissions (ebullition, diffusion, plant transport) plus the soil
  sink and plant uptake. Only methane runs have it; other runs are skipped.
- **Earlier runs**: all benchmark runs so far (up to 6.2.0) were made before
  this definition and contain the wetland stands only, with 0 in cells
  without wetland stand. Their methane scores are not directly comparable
  with those of later runs at the sites in such cells.

### 3.8 Evapotranspiration

- **LPJmL**: `derived = "transp + evap + interc"` (transpiration, soil
  evaporation, interception).
- **References**: GLEAMv3.3a (Martens et al., 2017), MODIS, MOD16A2 (Mu et al.,
  2011).
- **Choice**: interception is part of evapotranspiration in all three
  references. The earlier configuration used only `transp + evap`. `evap`
  includes the sublimation of snow.
- **Open water**: GLEAM includes the evaporation of inland water bodies,
  while `transp`, `evap` and `interc` come from LPJmL's stands only, so lakes
  and reservoirs add nothing; their evaporation (`evap_lake`, `evap_res`) is
  not written by the benchmark runs. LPJmL is therefore somewhat low against
  GLEAM where there are lakes (inland water covers 2.4 % of the average LPJmL
  cell in ESA CCI). MODIS and MOD16A2 exclude water bodies.

### 3.9 Runoff

- **LPJmL**: `runoff` (mm month⁻¹). No conversion.
- **References**: Dai and Trenberth (2002) river basins (`ConfRunoff`), LORA
  (Hobeichi, 2018).
- **Choice**: `alternate_vars = "mrro"` is kept because LORA (and CLASS) name the
  variable `mrro`.

### 3.10 Albedo

- **LPJmL**: `albedo` (unitless, monthly), the stand-weighted surface albedo
  including lakes and reservoirs (`update_daily_cell.c`).
- **References**: CERES EBAF Ed4.2 (Loeb et al., 2018), GEWEX SRB.
- **Choice**: ILAMB's `ConfAlbedo` computes albedo from the model's shortwave
  radiation fluxes (`rsds`, `rsus`), which LPJmL does not write. The generic
  comparison of LPJmL's albedo with the albedo in the reference files is used
  instead. Difference to `ConfAlbedo`: months with little radiation (polar
  night) are not masked out.

### 3.11 Active layer thickness

- **LPJmL**: `maxthaw_depth` (mm), its December values as `alt`
  (`convert_maxthaw_depth.R`).
- **Reference**: CALM, end-of-season thaw depth (cm) at 140 sites, 1990–2022.
- **Choices**: `maxthaw_depth` is the depth of the first frozen layer at the
  deepest thaw so far in the year: it is reset to 0 every year
  (`init_annual.c`) and increased when a new maximum is reached
  (`update_soil_thermal_state.c`). The monthly output is therefore a running
  maximum, and its December value, the annual maximum, is the active layer
  thickness (checked for all cells and 10 years of 6.1.12). With all months,
  ILAMB would average the twelve monthly values
  to compare with the annual CALM values, which halves the thickness (e.g. 754 mm
  becomes about 360 mm). The output is a snapshot at the end of each month,
  weighted by the stand fractions, so it covers all land uses.
- **Sites without LPJmL permafrost**: there `maxthaw_depth` equals the full
  soil column (13 m) and counts as a model error. Its size is set by the soil
  depth, not by the model's skill, and dominates the bias: in 6.1.12, 14 of
  the 137 CALM sites in LPJmL cells have no LPJmL permafrost, and they raise
  the mean bias of the sites from 118 cm to 217 cm (1990–2019; ILAMB reports
  213 cm). At the other 123 sites LPJmL averages 217 cm against 105 cm
  measured. Masking the full soil column in `convert_maxthaw_depth.R` would
  score only the thickness and leave the presence of permafrost to the
  permafrost extent (3.12).

### 3.12 Permafrost extent

- **LPJmL**: `alt` as above (3.11), evaluated by `ConfPermafrostLPJmL`.
- **References**: Brown et al. (2002), Obu et al. (2018), with periods
  (`y0`, `yf`) and `dmax = 3.5` m from ILAMB's `ilamb.cfg`.
- **`ConfPermafrostLPJmL`**: ILAMB's `ConfPermafrost` estimates the model's
  permafrost extent from soil temperatures by depth (`tsl`), which the
  benchmark runs from 6.0.2 on do not write, and earlier runs only for the top
  metre. `ConfPermafrostLPJmL` applies the same rule to the active layer
  thickness, which all runs from 5.8.9 on have. Only `stageData` is replaced;
  masks (land fraction < 30 %, glaciers in the reference), comparison, plots
  and scores are ILAMB's. The land fraction is LPJmL's from `sftlf.nc` (2.3);
  without that file it would be 1 everywhere and the mask would have no
  effect. It is a plugin of the shared ILAMB install
  (`/p/projects/lpjml/scripts/ilamb/plugins`, see its README), selected with
  `ctype = "ConfPermafrostLPJmL"`; the LPJmL repository holds no Python code.
- **`dmax = 3.5` m** is the depth within which the soil must stay frozen for a
  cell to count as permafrost. It comes from the permafrost definition of
  Slater and Lawrence (2013), which ILAMB's `ConfPermafrost` implements: soil
  within 3.5 m of the surface at or below 0 °C in the present and the prior
  year. With the active layer thickness, this means `alt` < 3.5 m in two
  consecutive years. Other constants are listed in section 7.

### 3.13 Land cover

- **LPJmL**: `fpc`, converted by `convert_fpc.R` to % of the cell area:

  | ILAMB variable | LPJmL | ESA CCI PFT |
  |---|---|---|
  | `treeFracBE` | natural fraction × FPC of the tree PFTs with "broadleaved evergreen" in their band name | TREES-BE + SHRUBS-BE |
  | `treeFracBD` | … "broadleaved raingreen" or "broadleaved summergreen" | TREES-BD + SHRUBS-BD |
  | `treeFracNE` | … "needleleaved evergreen" | TREES-NE + SHRUBS-NE |
  | `treeFracND` | … "needleleaved summergreen" | TREES-ND + SHRUBS-ND |
  | `treeFrac` | sum of the four | sum of the four; also Hansen tree cover (trees only) |

- **References**: ESA CCI Land Cover PFT maps v2.0.8 (Harper et al., 2023),
  Hansen et al. (2013), prepared as in section 4.
- **Choices**:
  - **FPC** (foliage projective cover, Sitch et al., 2003) is LPJmL's cover of
    each PFT within the natural stand. The first band of `fpc` is the natural
    stand fraction including wetlands (`update_annual_cell.c`), so natural
    fraction × FPC is the PFT's share of the cell.
  - **Tree types by band name**, so that versions with different PFT lists work.
    The phenology classes correspond: raingreen and summergreen trees are
    deciduous.
  - **Grass is not compared.** ESA CCI has no pasture class: pastures are
    mostly in its natural grass (GRASS-NAT) and cannot be separated from it,
    and its managed grass (GRASS-MAN) represents herbaceous crops (Harper et
    al., 2023).
  - **Bare ground is not compared.** LPJmL's bare ground, natural fraction ×
    (1 − total FPC), is all unvegetated natural land, including the ice
    sheets, while ESA CCI puts permanent snow and ice in a class of its own,
    SNOWICE (more than 50 % in 2473 cells), and not in BARE. Against BARE,
    2102 cells had more than 90 % bare ground in LPJmL and less than 10 % in
    ESA CCI in 2000 (6.1.12), nearly all on Greenland (89 % against 21 % over
    the region). A comparison would need BARE + SNOWICE as the reference, or
    the ice cells masked. `convert_fpc.R` and `esacci_to_ilamb.R` therefore
    no longer write `bareFrac`; the `bareFrac.nc` written before is still in
    `ILAMB_DATA/landCoverFrac/ESACCI`.
  - **ESA's shrubs are added to the trees** of the same leaf type and
    phenology, because LPJmL has no shrub PFTs, so its tree PFTs also stand for
    shrubs. This follows the ESA CCI data prepared for the LPJmL calibration
    (section 4.2). Hansen's tree cover contains no shrubs, so in 2000 it is
    lower: 31.4 Mkm² against 36.1 Mkm² of ESA CCI trees and shrubs (31.4 Mkm²
    trees alone), over the LPJmL cells with Hansen data.
  - **`skip_rmse = True`**, because the data is annual.

### 3.14 Crop yields

- **LPJmL**: `pft_harvestc` and `cftfrac`, converted by `convert_pft_harvestc.R` to
  t fresh matter per ha of harvested area:
  - **Crops**: wheat ← temperate cereals, rice ← rice, maize ← maize,
    soybean ← oil crops soybean.
  - **Rainfed and irrigated**: their yields are weighted by their crop
    fractions, (Y_rf·f_rf + Y_ir·f_ir) / (f_rf + f_ir).
  - **Masking**: cells with a crop fraction below 0.001 are masked.
  - **Conversion**: yield [t FM ha⁻¹] = harvestc [gC m⁻²] / 0.45 / DM × 0.01.
- **Reference**: Monfreda et al. (2008), circa 2000 (1997–2003), prepared as in
  section 4. For all four crops, the yearly gridded yields of Cao et al.
  (2025, section 4.5) are compared in addition. The national statistics of
  FAOSTAT (4.4) and the subnational statistics of CY-Bench (Paudel et al.,
  2025, 4.3) are not confrontations - ILAMB would compare them point to cell
  at the centroid of the reporting unit - but enter the report as the
  area-weighted site time series of section 4.6.
- **Choices**:
  - **`pft_harvestc`, not `harvestc`**: `pft_harvestc` is the harvested carbon of
    each crop per m² of its stand, without residues. `harvestc` is the cell
    total including residues, grassland harvest and wood plantations, which has
    no counterpart in yield statistics.
  - **0.45 gC per g dry matter** is LPJmL's own conversion (`biomass2c` in
    `include/units.h`).
  - **Dry matter fractions** DM = 0.88 (wheat), 0.87 (rice), 0.88 (maize), 0.91
    (soybean) convert dry matter to fresh matter at standard moisture, as in
    FAO and Monfreda statistics. They are the water contents of 12 % (maize,
    wheat), 13 % (rice) and 9 % (soybean) that Müller et al. (2017) use to
    compare the yields of the GGCMI crop models, including LPJmL, with FAO
    yields, following Wirsenius (2000).
  - **Temperate cereals** in LPJmL are parameterised as wheat, so they are
    compared with Monfreda's wheat.
  - **The minimum crop fraction of 0.001** avoids yields from tiny areas, which
    are unrealistic in the reference (up to 9·10²⁰ t ha⁻¹). The same threshold
    is used on both sides.
  - **First harvest of the year**: with `"separate_harvests" : true`
    (Prerequisites), `pft_harvestc` and `cftfrac` hold the first harvest of
    each calendar year, the area being the stand fraction at harvest. A
    second harvest in the same year goes to `pft_harvestc2` and `cftfrac2`,
    which the benchmark runs do not write; in such years the yield is that of
    the first harvest only. Years without harvest have `cftfrac` 0 and are
    masked.
  - **Per stand area assumed**: the conversion treats `pft_harvestc` as per m²
    of the crop stand (`"grid_scaled" : false`, all benchmark runs) and does
    not check it; the setting is in the run's configuration, not in the
    metadata of the output.
  - **Check**: Monfreda global yields 2.72 (wheat), 3.9 (rice), 4.45 (maize),
    2.23 t ha⁻¹ (soybean) match FAO statistics around 2000.

### 3.15 Forcings

- **LPJmL**: `temp` (°C) and `prec` (mm month⁻¹), as `derived` for ILAMB's
  `tas` and `pr`.
- **References**: CRU4.02 (file reference: Harris et al., 2014), GPCPv2.3 (file
  reference: Adler et al., 2003).
- **Choice**: these are LPJmL's climate input. They are needed for the
  relationships.

## 4. Reference data prepared for this evaluation

Six datasets were not in ILAMB format. They were converted with the scripts
below, which can be rerun, and written to the shared ILAMB data directory.
The Monfreda and Hansen files there were written by earlier versions of the
scripts: both contain latitude and longitude bounds, which `write_grid()` no
longer writes, and their history attributes name the former paths
`benchmark/ilamb_utils/monfreda_to_ilamb.R` and
`benchmark/ilamb_utils/landcover_to_ilamb.sh` (now
`reference_data/hansen_to_ilamb.sh`). Rerun the scripts to reproduce them
with the current code.

### 4.1 Crop yields: `yield/Monfreda2008/yield_<crop>.nc`

- **Script**: `reference_data/monfreda_to_ilamb.R`.
- **Input**: the 0.5° sums of production (t) and harvested area (ha) in
  `/p/projects/lpjml/reference_data/yield/monfreda_2008/Rdata/05deg`
  (aggregated from the EarthStat 5′ data, see the README there).
- **Yield** = production / harvested area, for cells with a harvested area of
  at least 0.001 of the cell area.
- **Choices**:
  - **Production / area instead of `yield05`**: the stored `yield05` is an
    unweighted mean of the 5′ pixel yields, while production / area is the
    area-weighted yield, i.e. the definition of a yield statistic.
  - **Time bounds 1997–2003**, the period of the statistics behind the
    "circa 2000" data (Monfreda et al., 2008).

### 4.2 Land cover: `landCoverFrac/ESACCI/<var>.nc`, `landCoverFrac/Hansen2013/treeFrac.nc`

- **Scripts**: `reference_data/esacci_to_ilamb.R` (ESA CCI, seconds on a login
  node), `reference_data/hansen_to_ilamb.sh` (download, averaging with
  `gdalwarp -r average` on a compute node) and `hansen_to_ilamb.R` (ILAMB file).
- **ESA CCI Land Cover PFT maps v2.0.8** (Harper et al., 2023; 300 m, % cover
  per PFT, yearly), as averaged to 0.5° for the LPJmL calibration
  (`/p/projects/lpjml/reference_data/vegetation_distribution`,
  `harper_pfts_0.5degree_<year>.RDATA`):
  - One matrix per year with the 17 ESA variables in % of the full grid cell,
    for the cells of the LPJmL grid in its order
    (`/p/projects/lpjml/inputs/public_standard/grid.clm.json`), without
    coordinates.
  - The averaging script is not in that directory. The data agree with our own
    former `gdalwarp -r average` averages of the 300 m maps to 0.0003 pp in all
    cells and years, so they are an unweighted mean of the pixels as well (see
    below).
  - Shrubs are added to the trees of the same type, as in the calibration data
    (3.13), and each cover is divided by the land and inland water share,
    100 % − WATER_OCEAN (section 2.3). The calibration data
    (`Harper_processed/`) divide by 100 % − BUILT instead, which keeps the
    ocean in the area; they are also a mean over all years.
  - Written for 1992–2019 (5 variables, section 3.13; earlier versions also
    wrote bare ground).
  - **2010** has an older layout: `WATER` (inland water and ocean) and
    `INLAND-WATER` instead of `WATER_INLAND`, `WATER_OCEAN` and `LAND`, so
    `WATER_OCEAN` = `WATER` − `INLAND-WATER`. The values fit the neighbouring
    years: the variables differ from 2009 by at most 0.03 pp on average
    (2011 from 2009: 0.06 pp), and the ocean share by more than 0.1 pp in only
    23 cells.
- **Hansen et al. (2013)**, Global Forest Change 2023 v1.11: tree cover in 2000
  (canopy closure of vegetation taller than 5 m, 30 m):
  - Downloaded from the URL lists in
    `/p/projects/lpjml/reference_data/forest_evaluation_data/Hansen_et_al`
    (504 tiles each of `treecover2000` and `datamask`, 67 GB).
  - The tiles have no no-data value. `treecover2000` is 0 on water and ocean,
    `datamask` is 0 outside the data (ocean), 1 on land and 2 on inland water.
  - The land and inland water share follows from two averages of `datamask`:
    with n₀, n₁, n₂ pixels of each value, the mean over all pixels is
    (n₁ + 2n₂)/(n₀ + n₁ + n₂) and the mean without value 0 is (n₁ + 2n₂)/(n₁ +
    n₂). Their ratio is (n₁ + n₂)/(n₀ + n₁ + n₂), and tree cover = mean
    `treecover2000` / this share.
- **Minimum land share 1 %** on both datasets: cells with less land are masked,
  to avoid division artifacts at coasts.
- **Unweighted means of the pixels** on both datasets: within a 0.5° cell, the
  pixels towards the pole are smaller, which the mean ignores. This changes a
  cell by at most 0.19 pp at 60° and 0.62 pp at 80° latitude (worst case: a
  cell half covered, divided north–south).
- **Check**: 2000 over the LPJmL cells with Hansen data: ESA CCI trees
  31.4 Mkm² (with shrubs 36.1 Mkm²), Hansen trees 31.4 Mkm².
- **Why these data**: the ESA CCI PFT maps at 0.5° in
  `vegetation_distribution/` are the data used for the LPJmL calibration.
  `landcover/` has the ESA CCI land cover **class maps** v2.0.7b (300 m,
  1992–2015). These would need the same conversion from classes to PFT
  fractions that the PFT product v2.0.8 already contains, for a shorter
  period. `landcover/MODIS_LC` is a broken link.

### 4.3 Subnational crop yields: `yield/CYBench/yield_<crop>.nc`

- **Script**: `reference_data/cybench_to_ilamb.R`.
- **Input**: CY-Bench v1 (Paudel et al., 2025; zenodo.org/records/15008945) as
  downloaded to `indir` of the script: per crop and country,
  `cybench-data/<crop>/<country>/yield_<crop>_<country>.csv` with the reported
  yield in t ha⁻¹ per administrative region and harvest year, and the region
  centroids in `centroids/<country>`.
- **Format**: data sites, like FLUXNET and CALM: one site per region at its
  centroid, one annual time step per reported year, years without data of a
  region masked. The sites feed the time series plots of 4.6; they are not an
  ILAMB confrontation, because ILAMB compares a site only with the nearest
  model cell, while these values are means over the reporting regions.
- **Choices**:
  - **Sites, not a 0.5° grid**: the yields are reported per region, which is
    mostly smaller than a 0.5° cell; as sites they keep their reporting unit,
    while gridding would mix regions within cells. This is also the resolution
    at which CY-Bench is meant to be used.
  - **Yields as reported** (already t ha⁻¹ in every file), no filtering. Where
    one region and year has several rows - only Mexico, which separates white
    and yellow maize -, the yield is the mean weighted by the harvest area.
  - **Centroids read without geographic packages**: the centroid shapefiles are
    point shapefiles with the single attribute `adm_id`, whose fixed record
    layout `read_centroids()` parses with `readBin()`.
  - **Regions without a centroid or without data are skipped with a warning**
    (maize has no data for EE, FI, IE; the placeholder regions `US-..-998` and
    some AR, MW regions have no centroid).
  - **Crops maize and wheat** (LPJmL's temperate cereals, as for Monfreda in
    3.14); CY-Bench provides only these two.
  - **Not an `lpjml.cfg` confrontation**: ILAMB scores a site against the
    single nearest model cell, which for a region reported at its centroid is
    an arbitrary cell, and leaves the site out where the crop is not
    simulated there; the reporting-unit comparison with the harvest-area
    weighted model mean is made in 4.6 instead.
  - **Time axis**: all years from the minimum to the maximum of the data (1960s
    to 2023/2024); the plots of 4.6 keep the period shared with the LPJmL
    runs, so the benchmark runs (1901–2019) are compared with the statistics
    of 1960–2019 (maize) and 1970–2019 (wheat).
  - **Variable stored as `(time, site)`**, as in ILAMB's own site files (FLUXNET
    CH4: `(time, data)`); ILAMB reads the array in file order and assumes the
    time dimension first. `write_sites()` therefore reverses ncdf4's dimension
    list, which would otherwise write `(site, time)`.
  - **Sidecar `sites_<crop>.csv`**: one row per site, in the order of the site
    dimension, with region id, country and mean harvest area. ILAMB's site
    analysis only stores the site coordinates, but `site_series.R` (4.6) needs
    the country of every site to average them into country series and the
    harvest area as the weight.

### 4.4 National crop yields: `yield/FAOSTAT/yield_<crop>.nc`

- **Script**: `reference_data/faostat_to_ilamb.R`.
- **Input**: FAOSTAT QCL (FAO, https://www.fao.org/faostat/en/#data/QCL), the
  bulk download `Production_Crops_Livestock_E_All_Data_(Normalized).zip` from
  https://bulks-faostat.fao.org/production/, which is fetched at every run into
  `yield/faostat` as `QCL_<date>.zip`; if the download fails, the newest such
  snapshot there is used (the file is 545 MB decompressed, so only the crop
  Yield element 5412 in kg ha⁻¹ is read out of it, with grep). The snapshot
  `QCL_2025-12-31.zip` (data until 2024) was stored first.
- **Format**: data sites as in 4.3: one site per country at its centre (from
  the world-administrative-boundaries shapefile), one annual time step per
  reported year, years without data of a country masked, values in t ha⁻¹.
- **Choices**:
  - **Countries as sites**: the national values are the reporting unit, so
    they are placed at the country centre instead of gridded (same argument as
    in 4.3). With one site per country there is nothing for `site_series.R`
    (4.6) to aggregate.
  - **Crops by item code**, not name: wheat 15, rice 27, maize (corn) 56,
    soya beans 236 - also rice and soybean, which CY-Bench does not provide.
    The `items` map names the codes to convert; extend it to add more (from
    the `ItemCodes.csv` in the same zip), and beware that the QCL revisions do
    rename crops (what was "Maize" is now "Maize (corn)"). Other crop yields
    in the file are reported in the run output as candidates to extend the
    map.
  - **Countries joined by ISO3 code**: the FAOSTAT area names match the
    boundary shapefile for most countries; `iso_map` covers those that the
    shapefile lists under another name (Czechia, Eswatini, Libya, Türkiye,
    ...); any other unmatched name stops the conversion. The centre of a
    country is `sf::st_point_on_surface()` of its (possibly several) polygons,
    so it lies inside the country.
  - **Regional aggregates (World, Africa, ...) are dropped by area code**
    (from 5000), **historical entities by name** (USSR, Czechoslovakia,
    Yugoslav SFR, Sudan (former), Ethiopia PDR, Belgium-Luxembourg, Serbia and
    Montenegro): their territory cannot be assigned to a country of today.
  - **"China", not "China, mainland"**: QCL reports both (plus Hong Kong and
    Taiwan separately), differing by ≤ 0.05 %. The total "China" also covers
    Hong Kong and Macao and thus matches the geometry of the ISO3 code CHN;
    the three China subareas are dropped.
  - **All countries with any value are kept**, even those with a few years of
    data; 4.6 shows their short series as they are.
  - **Sidecar `sites_<crop>.csv`** as in 4.3, with the ISO3 code as `adm_id`,
    the FAOSTAT name as country, and as weight for the "all countries" panel
    of 4.6 the mean harvest area from QCL's Area harvested element.
  - **Flags kept but not filtered**: QCL marks every value as official (A),
    FAO estimate (E) or from an external organization (X), the flags of every
    value are written to `flags_<crop>.csv` (site, year, flag) for later
    decisions.
  - The reference covers 1961–2024; as for CY-Bench, the plots of 4.6 use
    only the period shared with the LPJmL runs (1961–2019 for the benchmark
    runs).
  - **Unit not checked**: the yields are divided by 1000 on the assumption
    that they are in kg ha⁻¹, the unit of all 823,058 yield rows of
    `QCL_2026-10-13.zip`. Earlier FAOSTAT releases gave yields in hg ha⁻¹,
    so check the `unit` column when a new snapshot is used.

### 4.5 Gridded crop yields: `yield/Cao2025/yield_<crop>.nc`

- **Script**: `reference_data/cao25_to_ilamb.R`.
- **Input**: the original annual GeoTIFFs of Cao et al. (2025): yields at
  5′ resolution in kg ha⁻¹, 1982–2015, one file per crop and year in `indir`
  of the script (a machine-learning product calibrated against national
  statistics). Each file covers the domain in which the crop is mapped, with
  NaN outside, and its grid is not aligned with the 5′ grid anchored at −180°.
- **Aggregation**: the yield of a 0.5° cell is the mean of the 5′ cells whose
  centres fall into it; the script writes the result with one step per year as
  ILAMB grid data.
- **Choices**:
  - **Gridded comparison**: unlike CY-Bench (4.3) and FAOSTAT (4.4), this
    reference stays on its grid, so ILAMB compares cell by cell with LPJmL's
    `yield_<crop>` (3.14) over the years 1982–2015 shared with the runs.
  - **`skip_rmse = True`**, because the data is annual (like burnt area and
    land cover); ILAMB then also skips the IAV metric.
  - **NaN where the crop is not mapped**: the comparison is restricted to the
    cells where Cao et al. mapped the crop; on the model side, cells with
    less than 0.001 crop fraction are masked in addition (3.14).
  - **Unweighted mean of the 5′ cells**: Cao et al. give no harvested areas,
    so a 0.5° yield is the plain mean of the 5′ yields, unlike the
    production / harvested area of Monfreda (4.1): 5′ cells with little crop
    area count as much as the main growing areas. The 5′ harvested areas of
    EarthStat (Monfreda et al., 2008) could serve as weights.
- **Checks**: national yields (unweighted means over the cells with yields) for
  2010–2015 are close to FAOSTAT in most countries — the median ratio across
  the 99 maize countries is 0.97, and Brazil (0.53 for rice) and Mexico are
  the large outliers, so read those comparisons with care.

### 4.6 Site time series plots for the report (from the CY-Bench and FAOSTAT sites)

- **Script**: `site_series.R`, called by `ilamb_report.sh` after `ilamb-run`
  has written the report.
- **What**: for the crops of both site references (CY-Bench maize and wheat,
  FAOSTAT maize, wheat, rice and soybean), the reference series against the
  LPJmL `yield_<crop>`: for every reporting unit of the reference (a CY-Bench
  region, a FAOSTAT country) the model yield is the harvest-area weighted
  mean over the grid cells that fall within the unit - weighted by the
  Monfreda areas circa 2000, from the region polygons that CY-Bench
  publishes, the world boundaries for FAOSTAT - over the cells in which the
  crop is simulated, falling back to the nearest cell of the unit's centre
  when no cell centre falls within it (most CY-Bench regions are smaller
  than the 0.5° grid); units with no cell of the crop keep NA, which is the
  model's honest "no crop here". The units are averaged into countries
  weighted by their harvest area, as ILAMB does not aggregate site data
  itself. One panel per country plus an "all countries" panel, reference
  against one line per LPJmL run, for the years common to the reference and
  all model files. Each panel also gives per run, over the years in which
  both series have a value, the squared Pearson correlation `r2`, the same
  for both series detrended by subtracting a 3-year moving average
  (`r2_det`, which removes the management and technology trend and leaves
  the year-to-year variability), the RMSE
  and the bias of the run relative to the reference (the site-level
  equivalent of what ILAMB scores per region, 2.2), as colored text in the
  first corner of the panel that no line runs through - the bottom right in
  most panels, where the upward-trending series tend to leave space. The
  same statistics of all panels are tabulated above each figure, sorted like
  the panels by harvest area, with the runs of a row colored on the
  red-yellow-green scale ILAMB uses for its scores (best green, worst red;
  uncoloured for a single run and for runs whose values are
  indistinguishable at the two displayed decimals). Written to
  `_build/sites/<reference>_yield_<crop>_series.png` (2700 px wide, 150 dpi,
  readable when zoomed) with a page `_build/sites/index.html` that the script
  links into the report's `index.html`.
- **Why outside ILAMB**: ILAMB presents site data only as per-site marker
  plots of bias, RMSE and IAV; its own site time series page (the
  `HtmlSitePlotsPage` in `Post.py`) is no longer built in 2.7, and with up to
  10000 sites a per-site series would not be readable anyway. The reporting
  units of CY-Bench and FAOSTAT are the subject of their statistics, and a
  marker comparing each of them to the nearest model cell misrepresents them
  (4.3, 4.4), so these series are how the report compares the two.
- **Choices**:
  - **Harvest-area weights** from the sidecars (4.3, 4.4), missing areas
    weighted 1; in each mean, sites without a value in a year are skipped and
    the weights renormalised, for reference and model separately - so the
    two lines of a panel can refer to slightly different sets of regions in
    a year, e.g. where the model has no crop cell of some region.
    Panels in which reference and models have no value at all in the shared
    years - e.g. soybean in countries where LPJmL does not grow it and FAOSTAT
    reports only later years - are left out.
  - **Model at the reporting unit, not the centroid**: the single nearest
    cell of a centroid, which ILAMB uses to score site data, is one arbitrary
    cell - for China's centre it is the Qinghai, for Australia's the Outback,
    for large regions like Xinjiang the desert - where the crop is not
    simulated, so the earlier plots had all-NaN model lines for China, India,
    Canada, Australia and 722 CY-Bench regions. The cell-in-unit average with
    the nearest-cell fallback for units smaller than a cell avoids both, and
    for the same reason the two references are no longer confrontations in
    `lpjml.cfg`: these plots are now their only comparison in the report.
    The cell means are
    weighted by the Monfreda harvest area circa 2000 (equal weighting of the
    cropped cells dilutes the productive ones: for US maize it is ~1 t ha-1
    lower and clearly flatter, and only with area weighting do the model
    lines of the two references agree with each other, corr 1.00 vs 0.91).
    The joins
    need the sf package and run once per grid, with the spherical s2 engine
    switched off because it rejects some boundary and region polygons already
    when reading them, and with self-intersecting region polygons repaired by
    `st_make_valid()` (the CY-Bench files have them).
  - **Reads the converted NetCDF in `MODELS` and the reference data**, not the
    `_build` analysis files, so it also works after their deletion; runs
    without the `pft_harvestc` output just get a warning.

## 5. Deviations from ILAMB's ilamb.cfg

| Entry | ILAMB's ilamb.cfg | lpjml.cfg | Reason |
|---|---|---|---|
| `source` paths | `DATA/...` | without `DATA/` | `ILAMB_ROOT` is the data directory itself |
| Biomass | `alternate_vars = "cVeg"` | `derived = "vegc"` | LPJmL name (2.1) |
| Biomass/Thurner | included (also in the TRENDY report) | left out | carbon per forest area, not per cell (3.1) |
| Soil carbon | `alternate_vars = "cSoil"` | `derived = "soilc_1m"`, commented out | reference depth; disabled until `soilc_1m` covers the top metre (3.5) |
| Evapotranspiration | `alternate_vars = "evspsbl"` | `derived = "transp + evap + interc"` | LPJmL components (3.8) |
| Ecosystem respiration | `derived = "ra+rh"` | `derived = "gpp - npp + rh"` | `ra` ≠ GPP − NPP in LPJmL (3.3) |
| Net ecosystem exchange | `ra+rh-gpp`, FLUXNET2015 only | `rh - npp`, FLUXNET2015 only (FLUXCOM commented out) | LPJmL carbon balance (3.3) |
| Burned area | `alternate_vars = "burntFractionAll"` | converted `burntArea`, `skip_rmse = True` | annual output (3.4) |
| Nitrogen fixation | model variable `fBNF` | `derived = "bnf"` | LPJmL name (2.1, 3.6) |
| Methane | `alternate_vars = "ch4"` | `derived = "ch4_emissions_wet"` | LPJmL name; flux of the wetland stand, otherwise of the natural stand (2.1, 3.7) |
| GPP/FLUXCOM relationships | ET, Pr, SW down, SW net, Tas | ET/GLEAMv3.3a only | as in the TRENDY report |
| ET relationships | GLEAM, MODIS, MOD16A2 with Pr, Tas | MOD16A2 only | as in the TRENDY report |
| Runoff/CLASS | included | disabled | ILAMB 2.7.3 bug (section 6) |
| Leaf area index | included | left out | no LPJmL output |
| Albedo | `ctype = "ConfAlbedo"` | generic comparison | no shortwave fluxes in LPJmL (3.10) |
| Permafrost | `ctype = "ConfPermafrost"`, `tsl` | `ctype = "ConfPermafrostLPJmL"` (plugin of the shared ILAMB install), `alt` | no soil temperature by depth in the benchmark runs (3.12) |
| Soil carbon/Koven | included | left out | fixed model variable names (section 6) |
| Precipitation, temperature | several datasets, model variables `pr`, `tas` | GPCPv2.3, CRU4.02; `derived = "prec"`, `derived = "temp"` | needed for the relationships only; LPJmL names (2.1, 3.15) |
| Not in ilamb.cfg | – | active layer thickness (CALM), land cover, crop yields | sections 3.11, 3.13, 3.14 |

## 6. Known limitations and open questions

- **Leaf area index**: LPJmL has no grid cell LAI output, only per PFT
  (`pft_lai`, not weighted by area) and an annual mean of natural vegetation
  (`nv_lai`). A monthly grid cell LAI output would be needed for the TRENDY LAI
  comparisons.
- **Ecosystem respiration** is `gpp - npp + rh` until LPJmL's `ra` equals
  GPP − NPP (3.3).
- **Soil carbon is disabled** until `soilc_1m` covers the top metre (LPJmL
  issue 442); it holds the below-ground litter and the top 0.5 m only, in
  6.0.3 to 6.1.0 nearly everywhere the litter only (3.5).
- **Bare ground is not compared**: LPJmL counts the ice sheets as bare, ESA
  CCI as SNOWICE (3.13).
- **Months of 30.44 days**: ILAMB converts LPJmL's monthly totals with the
  UDUNITS month, so monthly rates are up to 8 % off (February), annual means
  less than 0.2 % (2.2).
- **Active layer thickness at sites without LPJmL permafrost** is the full
  soil column (13 m) and dominates the bias (3.11).
- **Evapotranspiration of lakes and reservoirs** is missing against GLEAM,
  which includes open water (3.8).
- **Crop yields**: only the first harvest of a calendar year is used, and
  `pft_harvestc` is assumed per m² of stand without a check (3.14); the Cao
  yields are unweighted means of the 5′ cells (4.5).
- **FAOSTAT unit**: `faostat_to_ilamb.R` assumes kg ha⁻¹ without checking
  the unit column (4.4).
- **Monfreda and Hansen reference files** were written by earlier versions of
  the scripts (section 4).
- **Runoff/CLASS** fails in ILAMB 2.7.3 with an `IndexError` when interpolating
  to the LPJmL grid. The file stores the standard deviation as the bounds of the
  data (`mrro:bounds = "mrro_sd"`), which ILAMB's nearest-neighbour
  interpolation cannot index (`Variable.interpolate`). The CLASS files of
  `hfls`, `hfss`, `pr` and `rns` have the same structure. Fixing it would need an
  ILAMB patch (`patches/` of the shared install).
- **Methane**: 33 of the 82 FLUXNET-CH4 sites lie in grid cells where LPJmL has
  no wetland stand: up to 6.2.0 the output is 0 there, in later runs the flux
  of the natural stand (3.7). At the 23 sites with an LPJmL wetland and data
  in 6.1.12, LPJmL's median is about 0 (−0.0003 against +0.047 gC m⁻² d⁻¹
  measured), because the wetland output is net of the soil sink and plant
  uptake. This is model
  behaviour worth a look by the methane developers, not a conversion issue.
- **Biomass of boreal and temperate forests**: with Thurner left out (3.1),
  only ESA CCI covers them. Thurner could be compared with the forest fraction
  of its 0.01° map, which the 0.5° file does not contain. XuSaatchi2021, in
  `ILAMB_DATA` and ILAMB's `ilamb.cfg` (live woody carbon above and below
  ground per cell area, yearly 2000–2019), would be an alternative.
- **Nitrogen fixation** includes crops in LPJmL but not in the reference (3.6).
- **Land cover**: FPC (leaf cover) and the ESA fractions (derived from land
  cover classes) are defined differently, so part of the bias is definitional.
- **Burned area and land cover are annual** in the benchmark runs, so no
  seasonal cycle and no RMSE. `convert_burntarea.R` already handles monthly
  `burntarea`.
- **`ConfPermafrostLPJmL`** is written for ILAMB 2.7.3 and lives in the shared
  ILAMB install. With another ILAMB (`ILAMB_RUN`), it must be put on
  `PYTHONPATH`, and it should be checked when ILAMB is upgraded.
- **Koven soil carbon relationships** (in the TRENDY report) are left out:
  ILAMB's `ConfSoilCarbon` reads the model variables by fixed names
  (`cSoilAbove1m`, `npp`, `tas`, `pr`; `ConfSoilCarbon.py`) and ignores
  `derived`, so LPJmL's `soilc_1m`, `temp` and `prec` would have to be renamed
  during the conversion, which this setup avoids.
- **Daily outputs** (e.g. `temp` in the 6.0.0 and 6.0.1 runs) are skipped
  (2.4), so these runs lack the comparisons that need them. Runs from 6.0.3 on
  have monthly outputs only.
- **Benchmark runs up to 5.8.6** name the variable in a `"variable"` field
  instead of `"name"` (and end in 2011), so `ilamb_report.sh` finds none of
  their outputs.
- **Total water storage (GRACE)**, wetland extent and nitrogen leaching are not
  evaluated: the benchmark runs have no `tws` output, no 0.5° wetland extent data
  is available, and there are no gridded leaching observations.

## 7. Constants and their origin

Fixed values in `lpjml.cfg` and the scripts, with their source. "Own choice"
marks values set for this setup without an external source.

| Constant | Value | Used for | Origin |
|---|---|---|---|
| `dmax` | 3.5 m | permafrost extent (3.12) | Slater and Lawrence (2013): a grid cell has permafrost if the soil within 3.5 m of the surface stays at or below 0 °C in the present and the prior year. ILAMB's `ConfPermafrost.py` quotes this definition, and ILAMB's `ilamb.cfg` sets `dmax = 3.5`. |
| `y0`, `yf` | 1985–2005 (Brown2002), 2000–2016 (Obu2018) | model period compared with the permafrost maps (3.12) | ILAMB's `ilamb.cfg`. Obu2018 is the ground temperature map for 2000–2016 (Obu et al., 2018). |
| land fraction mask | 30 % | cells left out of the permafrost extent, by LPJmL's land fraction (`sftlf.nc`, 2.3) | ILAMB's `ConfPermafrost.stageData`, kept in `ConfPermafrostLPJmL` |
| `scale_factor` of ESA CCI biomass | 0.714 = 0.5 / 0.7 | above-ground biomass → total carbon (3.1) | ILAMB's `ilamb.cfg`: 0.5 g carbon per g biomass, above-ground biomass 0.7 of the total |
| carbon per dry matter | 0.45 g C g⁻¹ | crop yields (3.14) | LPJmL's `biomass2c` (`include/units.h`) |
| dry matter fractions | wheat 0.88, rice 0.87, maize 0.88, soybean 0.91 | crop yields at standard moisture (3.14) | Müller et al. (2017), following Wirsenius (2000): water contents of 12 % (maize, wheat), 13 % (rice) and 9 % (soybean) |
| minimum crop fraction | 0.001 of the cell | crop yields, model and reference (3.14, 4.1) | own choice: excludes tiny crop areas, whose reference yields are unrealistic (up to 9·10²⁰ t ha⁻¹) |
| minimum land share | 1 % of the cell | land cover reference data (4.2) | own choice: avoids division artifacts at coasts |
| division by 12 | | burned area from annual outputs (3.4) | annual burnt area → mean monthly fraction, since ILAMB averages the monthly GFED data to annual means (`MakeComparable`) |
| days per month | 30.44 (365.24 / 12) | ILAMB's conversion of LPJmL's monthly totals to rates (2.2) | UDUNITS, which defines `month` as a twelfth of the year; LPJmL's months have 28 to 31 days |
| soil column | 13 m | active layer thickness where LPJmL has no permafrost (3.11) | sum of LPJmL's soil layers, `soildepth` in `par/lpjparam.cjson` (0.2 + 0.3 + 0.5 + 1 + 1 + 10 m) |
| full grid cell area | (111194.9 m × 0.5)² × cos(lat) per 0.5° cell | burned area (3.4), Monfreda yields (4.1), `areacella` and `sftlf` (2.3) | LPJmL's `cellarea()` (`src/tools/coord.c`), before LPJmL multiplies it with the land fraction (2.3); lpjmlkit's `calc_cellarea()` gives the same areas |
| daily outputs | more than 12 time steps per year | outputs skipped (2.4) | own choice: ILAMB's reference data are monthly or coarser |
| Monfreda period | 1997–2003 | time bounds of the yield reference (4.1) | Monfreda et al. (2008): statistics of 1997–2003, "circa 2000" |
| ESA CCI years | 1992–2019 | land cover reference (4.2) | data available 1992–2020, benchmark runs end in 2019 |
| Hansen year | 2000 | tree cover reference (4.2) | the `treecover2000` layer of Hansen et al. (2013) |
| ILAMB weights | `weight` in `lpjml.cfg` | how variables and datasets count in the overall scores | ILAMB's `ilamb.cfg` for all datasets it contains. Own choice for the others: 15 per dataset and 5 per main variable (the most common weights in `ilamb.cfg`: 31 datasets with 15, 12 variables with 5), 2 per land cover type. Without a weight (Methane, Permafrost, as in `ilamb.cfg`) ILAMB uses 1 (`Scoreboard.py`). Weights only affect the overall scores, not the comparisons. |
| conversion tasks | at most 32, 4 GB each | `ilamb_report.sh` (1) | `priority` QOS: 64 CPUs per user (`sacctmgr show qos`); the R converters need up to 2.5 GB (measured) |
| ILAMB tasks | at most 32, 8 GB each | `ilamb_report.sh` (1) | 8 GB per task as in the ILAMB install's README; `MaxMemPerCPU` = 5468 MB (`scontrol show config`) gives 2 CPUs per task, so 32 tasks use the 64 CPUs of the QOS |

## 8. References

- Adler, R. F. et al. (2003): The Version 2 Global Precipitation Climatology
  Project (GPCP) Monthly Precipitation Analysis (1979–Present). J.
  Hydrometeor., 4, 1147–1167, doi:10.1175/1525-7541(2003)004<1147:TVGPCP>2.0.CO;2
- Alemohammad, S. H. et al. (2017): Water, Energy, and Carbon with Artificial
  Neural Networks (WECANN). Biogeosciences, 14, 4101–4124,
  doi:10.5194/bg-14-4101-2017
- Brown, J., Ferrians, O., Heginbottom, J. A. and Melnikov, E. (2002):
  Circum-Arctic Map of Permafrost and Ground-Ice Conditions, Version 2. NSIDC,
  doi:10.7265/skbgkf16
- CALM: Circumpolar Active Layer Monitoring Network, https://www2.gwu.edu/~calm/
- Cao, J. et al. (2025): Mapping global yields of four major crops at 5-minute
  resolution from 1982 to 2015 using multi-source data and machine learning.
  Sci. Data, 12, 357, doi:10.1038/s41597-025-04650-4
- Collier, N. et al. (2018): The International Land Model Benchmarking (ILAMB)
  System: Design, Theory, and Implementation. J. Adv. Model. Earth Syst., 10,
  2731–2754, doi:10.1029/2018MS001354
- Dai, A. and Trenberth, K. E. (2002): Estimates of freshwater discharge from
  continents: latitudinal and seasonal variations. J. Hydrometeor., 3, 660–687
- Davies-Barnard, T. and Friedlingstein, P. (2020): The Global Distribution of
  Biological Nitrogen Fixation in Terrestrial Natural Ecosystems. Global
  Biogeochem. Cycles, 34, doi:10.1029/2019GB006387
- Delwiche, K. B. et al. (2021): FLUXNET-CH4: a global, multi-ecosystem dataset
  and analysis of methane seasonality from freshwater wetlands. Earth Syst.
  Sci. Data, 13, 3607–3689, doi:10.5194/essd-13-3607-2021
- FAO (2025): FAOSTAT - Crops and livestock products. Food and Agriculture
  Organization of the United Nations, Rome, https://www.fao.org/faostat/
  en/#data/QCL
- FAO/IIASA/ISRIC/ISSCAS/JRC (2012): Harmonized World Soil Database (version
  1.2). FAO, Rome, and IIASA, Laxenburg
- Hansen, M. C. et al. (2013): High-resolution global maps of 21st-century forest
  cover change. Science, 342, 850–853, doi:10.1126/science.1244693
- Harper, K. L. et al. (2023): A 29-year time series of annual 300 m resolution
  plant-functional-type maps for climate models. Earth Syst. Sci. Data, 15,
  1465–1499, doi:10.5194/essd-15-1465-2023
- Harris, I., Jones, P. D., Osborn, T. J. and Lister, D. H. (2014): Updated
  high-resolution grids of monthly climatic observations – the CRU TS3.10
  Dataset. Int. J. Climatol., 34, 623–642, doi:10.1002/joc.3711
- Hobeichi, S. (2018): Linear Optimal Runoff Aggregate v1.0. NCI National
  Research Data Collection, doi:10.25914/5b612e993d8ea
- Hugelius, G. et al. (2013): The Northern Circumpolar Soil Carbon Database.
  Earth Syst. Sci. Data, 5, 3–13, doi:10.5194/essd-5-3-2013
- Jung, M. et al. (2019): The FLUXCOM ensemble of global land-atmosphere energy
  fluxes. Sci. Data, 6, 74, doi:10.1038/s41597-019-0076-8
- Jung, M. et al. (2020): Scaling carbon fluxes from eddy covariance sites to
  globe: synthesis and evaluation of the FLUXCOM approach. Biogeosciences, 17,
  1343–1365, doi:10.5194/bg-17-1343-2020
- Koven, C. D. et al. (2017): Higher climatological temperature sensitivity of
  soil carbon in cold than warm climates. Nat. Clim. Change, 7, 817–822,
  doi:10.1038/nclimate3421
- Loeb, N. G. et al. (2018): Clouds and the Earth's Radiant Energy System (CERES)
  Energy Balanced and Filled (EBAF) Top-of-Atmosphere (TOA) Edition-4.0 Data
  Product. J. Climate, 31, 895–918, doi:10.1175/JCLI-D-17-0208.1
- Martens, B. et al. (2017): GLEAM v3: satellite-based land evaporation and
  root-zone soil moisture. Geosci. Model Dev., 10, 1903–1925,
  doi:10.5194/gmd-10-1903-2017
- Monfreda, C., Ramankutty, N. and Foley, J. A. (2008): Farming the planet: 2.
  Geographic distribution of crop areas, yields, physiological types, and net
  primary production in the year 2000. Global Biogeochem. Cycles, 22, GB1022,
  doi:10.1029/2007GB002947
- Mu, Q., Zhao, M. and Running, S. W. (2011): Improvements to a MODIS global
  terrestrial evapotranspiration algorithm. Remote Sens. Environ., 115,
  1781–1800, doi:10.1016/j.rse.2011.02.019
- Müller, C. et al. (2017): Global gridded crop model evaluation:
  benchmarking, skills, deficiencies and implications. Geosci. Model Dev., 10,
  1403–1422, doi:10.5194/gmd-10-1403-2017
- Obu, J. et al. (2018): Ground Temperature Map, 2000–2016, Northern Hemisphere
  Permafrost. PANGAEA, doi:10.1594/PANGAEA.888600
- Paudel, D. et al. (2025): CY-Bench: A comprehensive benchmark dataset for
  sub-national crop yield forecasting. Earth Syst. Sci. Data Discuss., 2025,
  1–28, doi:10.5194/essd-2025-83
- Reichstein, M. et al. (2007): Determinants of terrestrial ecosystem carbon
  balance inferred from European eddy covariance flux sites. Geophys. Res.
  Lett., 34, L01402, doi:10.1029/2006GL027880
- Saatchi, S. S. et al. (2011): Benchmark map of forest carbon stocks in tropical
  regions across three continents. PNAS, 108, 9899–9904,
  doi:10.1073/pnas.1019576108
- Santoro, M. and Cartus, O. (2021): ESA Biomass Climate Change Initiative
  (Biomass_cci): Global datasets of forest above-ground biomass. NERC EDS
  CEDA, doi:10.5285/5f331c418e9f4935b8eb1b836f8a91b8
- Sitch, S. et al. (2003): Evaluation of ecosystem dynamics, plant geography and
  terrestrial carbon cycling in the LPJ dynamic global vegetation model. Global
  Change Biol., 9, 161–185, doi:10.1046/j.1365-2486.2003.00569.x
- Slater, A. G. and Lawrence, D. M. (2013): Diagnosing present and future
  permafrost from climate models. J. Climate, 26, 5608–5623,
  doi:10.1175/JCLI-D-12-00341.1
- Thurner, M. et al. (2014): Carbon stock and density of northern boreal and
  temperate forests. Global Ecol. Biogeogr., 23, 297–310, doi:10.1111/geb.12125
- van der Werf, G. R. et al. (2017): Global fire emissions estimates during
  1997–2016. Earth Syst. Sci. Data, 9, 697–720, doi:10.5194/essd-9-697-2017
- Wirsenius, S. (2000): Human Use of Land and Organic Materials. PhD thesis,
  Chalmers University of Technology and Göteborg University, Göteborg, Sweden

Datasets whose files carry no reference (MODIS ET, GEWEX SRB albedo, the
FLUXNET-CH4 file) are cited through the publications above where the dataset
is known, or by their name in ILAMB's data collection
(https://www.ilamb.org/ILAMB-Data).

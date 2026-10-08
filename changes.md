# Current Tracked Changes

Updated on 2026-10-08 for branch `master_infiltration_bug`.

This document summarizes the current tracked-file modifications relative to `HEAD`. It excludes untracked run artifacts, output directories, and Codex setup files.

## Equilibrium diagnostics archive and cleanup (2026-10-07)

The experiment-specific pixel logging, transient counters and run/plot helpers
are preserved on branch `equilibrium-diagnostics` in this repository and
removed from the working model. Verified working copies of the archived
equilibrium outputs, plots and optimization logs were removed on 2026-10-08.
The reusable five-layer `soilo2_layer` output remains available.

The equilibrium/allocation/diffusion fixes are retained. The chosen 4,500-year
spinup uses relaxation 1.0, 30 calls, vegetation year 1000, interval 40,
averaging window 30 and fadeout 200. Both active parameter files receive this
schedule; the main and WIEMIP configurations explicitly disable the legacy
whole-column diffusion guards. See [EQUILIBRIUM_CHANGES.md](EQUILIBRIUM_CHANGES.md)
for the full history, file-level changes, results and limitations.

## Prescribed-saturation flag removal (2026-10-08)

Removed `fixed_wsat_pedotransfer` from configuration handling, the pedotransfer
interface and callers, the test stub and remaining experiment configs.
Pedotransfer always uses its ordinary SOM-dependent saturation estimate.
Archived diagnostics and historical run artifacts retain their original settings.

## SOM-dependent retention restored (2026-10-08)

`src/soil/pedotransfer.c` again mixes mineral and SOM `psi_sat` and `b`,
using SOM endpoints 10.3 mm and 2.7 and a bounded layer carbon fraction.
Matched static/restored 4500-year diagnostics for Pixels 2016 and 57311
confirm changed retention values and unchanged stock trajectories. Full
pool equilibrium remains unmet. Results and 19 plot pairs are preserved in
branch `equilibrium-diagnostics` under
`experiments/pedotransfer_som_retention_20261008/pedotransfer_som_retention_pixels2016_57311_20261008_run2/`;
see `EQUILIBRIUM_CHANGES.md` for details.

## Diagnostic branch and remaining local logging cleanup (2026-10-08)

The full archive history is now branch `equilibrium-diagnostics`; the duplicate
`local_repositories/` folder is removed. Remaining local grass/tree
`AUTO_FERTILIZER` stderr messages and the carbon-stock component stderr report
are removed with their log-only calculations; the locally enabled C-shift
soil-dump tables are disabled again. Existing model checks and
scientific changes remain. Artifact hashes were verified before deleting
working copies; the production rebuild succeeds. No model tests were run.

## Build Environment

- `benchmark/run_benchmark_default.sh`: changes the benchmark Intel module from `intel/oneAPI/2024.2.1` to `intel/oneAPI/2024.0.0`.

## Configuration And Parameters

- `lpjml_config.cjson`: renames many configured output paths, mostly removing monthly-style `m` prefixes from filenames. Examples include `mnpp` to `npp`, `mrunoff` to `runoff`, `mleaching` to `leaching`, and `flux_harvest` to `flux_harvestc`.
- `lpjml_config_WIEMIP.cjson`: sets `landuse` to `"yes"` only in the `FROM_RESTART` branch. This is required for the configured `fix_landuse: true` / `fix_landuse_year: 1850` settings to be active in restart runs; the non-restart branch keeps landuse disabled.
- `par/pft.cjson`: increases `MORT_MAX` from `0.015` to `0.02`.

## Soil And Hydrology

- `include/soil.h`: expands `forrootmoist(l)` from the first 3 soil layers to the first 5 soil layers, documented as the first 3 m.
- `src/soil/littersom.c`: increases the anoxic decomposition reduction parameter `k_red` from `6` to `10`.
- `src/soil/waterbalance.c`: extends the floating-point diagnostic check to include infinite values in `soil->w[l]`, `soil->w_fw[l]`, and `soil->ice_depth[l]`. The previous local edit accidentally nested an `isinf()` call inside a boolean expression; this has been corrected to independent finite-value checks and the diagnostic message now prints `ice_depth` cleanly.

## Nitrogen Uptake And Fertilization

- `src/crop/nuptake_crop.c`: clamps crop nitrogen uptake to non-negative remaining demand and compares available uptake against `nupsum`.
- `src/grass/nuptake_grass.c`: clamps grass nitrogen uptake to non-negative remaining demand and broadens auto-fertilizer handling by removing the previous land-use-type condition from the active `if`.
- `src/tree/nuptake_tree.c`: clamps tree nitrogen uptake to non-negative remaining demand and broadens auto-fertilizer handling by removing the previous non-natural stand condition from the active `if`.

## Land Use And Water Use

- `src/landuse/landuse.c`: uses simulation `year` instead of `actual_year` for sowing-date and crop-PHU year selection.
- `src/landuse/wateruse.c`: changes groundwater withdrawal accounting so `wd_gw` is recorded before `dmass_gw` is cleared, then writes `WD_GW` from that saved withdrawal amount.
- WIEMIP restart irrigation/wateruse assumption: `landuse` must be enabled for the existing annual setup path to apply `fix_landuse`. In `setupannual_grid.c`, the fixed `landuse_year` is also used as `wateruse_year`, so enabling landuse in the `FROM_RESTART` branch makes wateruse read from the fixed year instead of advancing through transient wateruse years.

## Methane And Output Accounting

- `src/lpj/iterate.c`: recalculates CH4 mass from `pch4` inside each simulation year after prescribed CH4 is read.
- `src/lpj/plant_gas_transport.c`: limits `CH4_EMISSIONS_WET` accumulation to explicit wetland stands and applies stand-fraction weighting.
- `src/lpj/update_daily_cell.c`: adds `fracsum` over stands and uses it for stand-weighted averaged outputs such as soil temperature, litter temperature, soil water content, root moisture, soil O2, and soil CH4. It also limits wetland CH4 output to explicit wetland stands and applies stand-fraction weighting to ebullition and litter methane contributions.
- `src/lpj/fwriteoutput.c`: folds additional annual NBP residual terms into `FLUX_ESTABC` for WIEMIP balance closure. This deliberately changes `FLUX_ESTABC` from pure establishment carbon flux to an establishment plus residual-balance term for annual output. The file also writes `WD_GW`.

## Tree Carbon Increment Accounting

- `src/tree/allocation_tree.c`: leaves `pft->bm_inc.carbon` unchanged at the end of tree allocation by commenting out the previous reset.
- `src/tree/mortality_tree.c`: resets `pft->bm_inc.carbon` during tree mortality after scaling nitrogen increment for killed individuals.

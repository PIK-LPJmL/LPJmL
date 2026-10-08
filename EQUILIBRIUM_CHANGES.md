# Soil and litter equilibrium: changes and retained settings

Initial report: 2026-10-07; updated 2026-10-08. Working branch: `master_infiltration_bug`.

## Decision

Keep a **4,500-year spinup** with the selected parameter schedule:

```json
{
  "equilsoil_relaxation": 1.0,
  "nequilsoil": 30,
  "veg_equil_year": 1000,
  "equisoil_interval": 40,
  "equisoil_years": 30,
  "equisoil_fadeout": 200
}
```

The six keys are kept in both `par/lpjparam.cjson` and
`par/lpjparam_noN.cjson`. Other values in these files remain different and
are preserved. The selected schedule was optimized using the Limited-N
setup, which includes `lpjparam_noN.cjson`; its performance with the other
parameter set or at other pixels has not been established by this comparison.

Both whole-column frozen diffusion guards must be **false** to reproduce the
tested setup. Missing guard keys default to **true** for compatibility.
They are explicitly set to false in `lpjml_config.cjson`,
`lpjml_config_WIEMIP.cjson` and `lpjml_config_WIEMIP_auto.cjson`. The main
configuration's spinup changes from 3,799 to 4,500 years; the two WIEMIP
spinup branches already use 4,500. Restart/transient lengths are preserved.
`ADJUST_CSHIFT` remains disabled, and
`EQUILSOIL_MIN_DECAY_RATE` remains `1e-12 day-1`.

This is a practical spinup choice. It does **not** satisfy the agreed full
equilibrium criterion of 0.1% per century for every individual soil, litter
and vegetation C/N pool.

## Why the original behavior was problematic

1. Belowground/incorporated litter continued to accumulate after SOM
   adjustments. Restricted oxygen transport was part of this behavior.
2. A legacy whole-column guard could stop all gas diffusion when one deep
   layer was frozen and had little gas-storage porosity. This also prevented
   transport in otherwise connected upper layers.
3. The diffusion solver did not handle a zero diffusivity safely when forming
   interface resistances.
4. Deep slow decay rates are much smaller than fast rates. The old allocation
   guard retained the previous slow allocation whenever a contributing layer
   had a rate below `1e-7 day-1`. Thus deep slow inputs could remain much too
   large, while fast allocation was recalculated successfully.
5. The same high threshold also prevented analytical replacement of deep
   slow stocks. Allocation correction and stock adjustment need separate
   rules.
6. Unavailable analytical targets previously risked clearing existing C/N
   pools. A missing target is not evidence that a pool should be zero.

## Retained model changes

### 1. Equilibrium call and hydraulic consistency

Files: `src/lpj/equilsom.c`, `src/lpj/updateannual_grid.c`, `include/cell.h`.

- Correct the order of `iswetland` and `nremove` in the `equilsoil()` call.
- Pass simulation year and configuration to `equilsom()`.
- Recalculate dynamic hydraulic parameters immediately after replacing SOM,
  including fixed-soil runs before their configured fix year.
- Keep the daily hydraulic recalculation after decomposition. The earlier
  pre-decomposition call remains disabled, as in the tested source.

### 2. Safe analytical C/N targets and relaxation

Files: `src/soil/equilsoil.c`, `include/pft.h`, `include/soil.h`.

For each layer and fast/slow pool:

```text
target_C = mean_allocated_C_input / mean_decay_rate
target_N = mean_allocated_N_input / mean_decay_rate
new_stock = (1 - relaxation) * old_stock + relaxation * target_stock
```

- Calculate fast and slow targets separately and adjust C/N together.
- Retain previous stocks for an empty accumulation window, invalid or too
  small rate, negative/nonfinite input, or an overflowing quotient.
- Check overflow before dividing, including builds with floating-point traps.
- Relaxation zero retains stocks; one applies the complete valid target.
- Keep mineral-N removal controlled by `nremove` at the first event.

`EQUILSOIL_MIN_DECAY_RATE` changed from `1e-7` to `1e-10`, then to `1e-12`
day⁻¹. It is retained as a numerical stock-target guard, not a physical cutoff
for decomposition. At Pixel 57311, measured slow rates were already above
`1e-10`; lowering it to `1e-12` therefore did not create extra updates in
that comparison.

### 3. Recalculate allocation with small positive rates

File: `src/soil/equilsoil.c`.

For each PFT, layer and pool:

```text
c_shift[layer] = decay_rate[layer] * socfraction[layer]
                 / sum(decay_rate * socfraction)
```

- Accept every finite nonnegative contributing rate for allocation.
- Give zero rates zero allocation weight.
- Retain the previous allocation when a contributing rate is invalid or the
  weighted sum is zero/nonfinite.
- Do not use the stock-target minimum rate to suppress allocation changes.

For the documented Pixel 57311 final normal event, deep slow allocation
changed from 0.1125 in each layer to approximately 0.00641 and 0.00435,
close to the corresponding fast allocation. This explains why the old slow
allocation was problematic while the fast allocation was already reasonable.

### 4. Keep `ADJUST_CSHIFT` disabled

File: `src/soil/update_wetland.c`.

The compile-time `ADJUST_CSHIFT` definition remains commented out. Daily
wetland adjustments must not overwrite the profile obtained from the
equilibrium rate-weighted calculation. Earlier experiments with this option
disabled improved the upper layers but still exposed the deep allocation
and target-threshold problems described above.

### 5. Zero diffusivity and optional whole-column guards

Files: `src/numeric/finite_volume_diffusion.c`, `src/soil/gasdiffusion.c`,
`src/soil/littersom.c`, `include/soil.h`, `include/config.h`,
`src/lpj/fscanconfig.c`, `src/lpj/fprintconfig.c`.

- Zero/nonpositive diffusivity gives infinite resistance and therefore zero
  interface flux; no artificial minimum diffusivity is imposed.
- Add independent configuration keys `frozen_oxygen_diffusion_guard` and
  `frozen_methane_diffusion_guard`.
- Both default to true when absent, preserving historical behavior.
- The chosen setup explicitly disables both guards.
- Ice, gas-storage porosity, local diffusivity and the other existing thaw
  restrictions still influence transport.

### 6. Restore accounting after rejected decomposition substeps

Files: `src/soil/daily_littersom.c`, `src/soil/soil_status.c`.

When a coarse substep is rejected and repeated with shorter steps, restore
the saved soil state, output buffer, methane-oxidation balance and affected
crop harvest-emission accumulators before retrying. Contributions from a
rejected trial must not be counted in addition to accepted contributions.
The scientific/accounting restoration stays after diagnostic counters are
removed.

### 7. Read relaxation from the parameter file

Files: `include/param.h`, `include/config.h`, `src/lpj/fscanparam.c`,
`src/lpj/fscanconfig.c`, `src/lpj/fprintparam.c`,
`src/lpj/fprintconfig.c`, `par/lpjparam*.cjson`.

- Add an optional `param.equilsoil_relaxation`, defaulting to one.
- Require a finite value in [0,1].
- Use it as the simulation default.
- Keep an explicit top-level simulation key as an override for older configs.
  Such overrides must be checked when adopting a new parameter-file value.

## Related changes retained from earlier investigations

These changes are documented in the archived
`SOIL_LITTER_EXPERIMENT_PROTOCOL.md` and were already present in the model
used for the equilibrium tests:

- Correct thaw-boundary root redistribution in `src/soil/getrootdist.c`;
  the existing root fraction had been counted twice. This correction alone
  did not resolve litter drift.
- Restore the LPJmL hydraulic formulation in `src/soil/pedotransfer.c`,
  initially retaining prescribed static `psi_sat` and `b` (the SOM mixing
  was restored on 2026-10-08; see the rerun below). Experimental Saxton-Rawls
  wrappers and older versions are archived separately.
- Initialize/copy/mix/reconstruct `organic_frac` across new soils, soil
  copying, stand merging and restart reads, without adding fields to the
  restart-file format. Keep the bedrock organic fraction zero.
- Keep the experimental SOM-dependent solid conductivity block disabled.
  Existing thermal option/signature support is preserved.
- The output-only root-moisture range expanded from the upper 1 m to 3 m.
  It does not change plant uptake or simulated soil state.
- Existing auto-fertilizer uptake changes allow demand compensation on
  natural vegetation. Limited N uses `fertilizer_input="no"`; all cases
  still use `with_nitrogen="lim"`. Biological fixation and deposition remain.

The branch contains many other pre-existing changes in hydrology, land use,
vegetation allocation, methane accounting and output weighting. The archive
records the complete dirty-source snapshot and its original Git base.
Those changes are preserved during diagnostic removal; their presence is
not evidence that this equilibrium investigation introduced them.

## Experiments and chosen result

The investigation compared gas guards, `ADJUST_CSHIFT`, allocation rules,
minimum decay rates, relaxation factors and equilibrium schedules. Historical
outputs retain their original configurations and thresholds.

The final comparison used the same Limited-N setup and executable for Pixels
2016 and 57311. Both schedules were run from cold starts for 4,500 and 6,500
years, ending in 1850. Adjustment times are measured from each spinup start;
the longer run adds 2,000 years after the same adjustment schedule.

| Pixel | Spinup | Current score | Selected score | Current SOM | Selected SOM |
|---|---:|---:|---:|---:|---:|
| 2016 | 4500 | 14.4994 | 12.8522 | 105.373590 | 101.273539 |
| 2016 | 6500 | 11.0376 | 8.8046 | 106.694012 | 101.056067 |
| 57311 | 4500 | 9.6396 | 10.5716 | 91.254609 | 90.709549 |
| 57311 | 6500 | 10.5724 | 10.0291 | 90.840370 | 90.579172 |

SOM is fast + slow C across five layers, in kg C/m² soil stand area. The
current schedule used relaxation 1, 20 calls, vegetation year 900, interval
60, averaging window 30 and fadeout zero. The combined score is the larger
score across the two spinup lengths: selected 12.8522 for Pixel 2016 and
10.5716 for Pixel 57311. Passing requires a score at most one.

At Pixel 2016, the selected 4,500-year run gives deep fast-C drift of
0.03343%/century (layer 4) and 0.02908%/century (layer 5). Deep slow-C drift
is 0.00144% and 0.00118%/century. These four C pools pass; other pools do not.
The worst selected 4,500-year pools are vegetation C at Pixel 2016 and
layer-3 fast N at Pixel 57311.

The review found no additional confirmed failure in the final runs.
All eight runs completed and passed checks for annual record counts,
nonnegative finite stocks, event timing/windows, threshold/relaxation,
analytical C adjustments and global-flux/methane output. Longer spinup
improves the worst drift for the selected setup, but does not meet the full
target and does not improve every individual pool.

### Meaning of the schedule

With 4,500 years ending in 1850, spinup starts in -2650. The 30 regular SOM
events occur from -1650 through -490, every 40 years. A counter reset occurs
at -450 and the final additional adjustment at -250. There are 2,100 years
after that final adjustment.

`equisoil_fadeout=200` is an additional 200-year averaging window and final
event, not a gradual reduction in relaxation. `equisoil_years=30` must remain
smaller than `equisoil_interval=40`; equality can reset accumulation before
an adjustment in the current implementation.

### Scoring

Each of the 28 soil/litter/vegetation C/N pools is assessed independently over
the final 500 years. The drift is the larger absolute rate from a trend of
20-year block means and a difference between the first/last 100-year means.
Relative drift uses mean stock, with floors of 1 g C/m² and 0.01 g N/m² for
nearly empty pools. Opposite changes in different pools cannot cancel.
Litter C is a year-end stock; litter N uses the existing annual-mean
diagnostic. Soil/litter use soil stand area and vegetation uses pixel area.

## Diagnostic branch

Archive branch in this repository: `equilibrium-diagnostics`.

The diagnostic branch contains the model source before diagnostic
removal, all experiment scripts/configurations and reports, the pixel output
directories, the plots, restarts and executable snapshots, and a SHA256
inventory. Provenance records the original branch, base commit, tracked-file
patch and pre-cleanup status. Copied symlink targets are materialized so the
archive does not depend on original experiment symlinks. External climate
and other input datasets remain prerequisites, not duplicated data.

The main working branch keeps the equilibrium fixes and this document.
Experiment logging, transient diagnostic counters and diagnostic-only run/
plot helpers are removed after the archived copies are verified. Existing
output directories, plots, logs and restarts in this workspace are preserved.
The reusable `soilo2_layer` output is retained. It reports five soil-layer
oxygen stocks using land-area weighting
and supports daily stocks and monthly/annual means.

The archived diagnostics include `EQUILSOIL_PIXEL` and per-PFT allocation
records, annual soil-property/C/N and vegetation/litter records,
`AGSUB_LEAF_PIXEL`, daily/annual oxygen stocks and blocked-time counters,
parameter optimization, scoring and plotting helpers, and their focused
regressions. Diagnostic C/N reads were bounded to the five SOM layers,
excluding bedrock. Transient accumulators were copied/reset during new soils,
restart reads and substep retries and were not serialized to restart files.
After their removal, the model no longer prints the pixel-specific logs or
calculates those temporary counters. The corresponding diagnostic-only
function arguments are removed consistently from declarations and callers.

Build configuration (`Makefile.inc`) and unrelated local changes are preserved.
Archive provenance and the cleanup patch make the two versions reviewable.

## Cleanup verification

- The initial archive commit is `d2ceca6`; it contains 4,421 versioned files,
  including the metadata generated around the 4,415-file snapshot.
- SHA256 checks verify every file in the source/artifact inventory. The 32
  symlinked files were materialized; the original targets remain recorded.
- Original pixel outputs, plots and the optimization SLURM logs remain
  byte-identical. Unrelated source/configuration files also remain identical
  to the snapshot. Build executables are regenerated; archived executables
  remain unchanged.
- Cleanup modifies 19 source/parameter/configuration files, removes 39
  archived experiment helper/config/report files, and updates `changes.md`.
  This document is retained in the working branch.
- `make -j4` succeeds using the existing MPI/SAFE/FPE/strict-JSON build.
  A full rebuild showed the existing unused-variable warnings in
  `plant_gas_transport.c` and `update_wetland.c`. A newly exposed unused
  local variable in `update_daily_cell.c` was removed; the final incremental
  rebuild introduced no warnings.
- Both parameter files and the main/WIEMIP spinup and restart configurations
  preprocess and parse as JSON with the selected schedule and explicit guard
  settings. Spinup branches use 4,500 years; restart/transient lengths stay
  as before.
- No experiment-specific logging/counter symbols remain in the working
  `src/` and `include/` trees. The reusable SoilO2 layer output remains.
- `git diff --check` passes. No new model simulations or regression runs
  were performed after diagnostic removal; the scientific results above
  come from the preserved pre-cleanup executable and completed comparisons.

The archive was initially an independent local repository; on 2026-10-08 its
complete history was imported into `equilibrium-diagnostics` in this repository
and the redundant folder was removed. The working branch remains
`master_infiltration_bug`; its existing uncommitted work is not committed
as part of creating the independent archive.

## 2026-10-08: remove the prescribed-saturation experiment flag

Removed `fixed_wsat_pedotransfer` from the configuration structure, parser,
configuration summary, pedotransfer interface, callers and test stub.
`pedotransfer()` now always uses its SOM-dependent Saxton-Rawls saturation
estimate, retaining the existing tillage adjustment and static `b`/`psi_sat`.
This matches the previous flag-false behavior used in the final equilibrium
comparison.

Both remaining experimental configuration files have the obsolete key removed.
The file named `lpjml_config_WIEMIP_auto_LPJmL_static_bpsi_pedotransfer_wsat.cjson`
keeps its historical filename but no longer applies prescribed saturation.
Historical outputs and the diagnostic branch retain their
original flag and settings. The equilibrium fixes and selected schedule remain.

The model rebuild (`make -j4`, existing configuration) succeeds with only the
previously recorded unused-variable warnings. No model runs or tests were run
for this removal.

## 2026-10-08: restore SOM-dependent suction and retention exponent

Restored `psi_sat=(1-f_sc)*psi_sat_mineral+10.3*f_sc` and
`b=(1-f_sc)*b_mineral+2.7*f_sc` in `src/soil/pedotransfer.c`.
`f_sc` is fast+slow soil carbon per layer volume divided by the existing
130000 g C/m³ maximum SOM carbon density, bounded to [0,1]. The five SOM
layers update after analytical adjustments and daily decomposition;
bedrock is unchanged. This supersedes the static-retention state described
in the earlier sections. The prescribed-saturation flag remains removed.

Repeated matched static/SOM-dependent Limited-N 4500-year cold spinups for
Pixels 2016 and 57311 with the selected schedule. All four runs succeeded.
Restored mixing changes every annual layer record of `psi_sat` and `b`,
but matched stock trajectories, oxygen and globalflux CSVs are unchanged.
Final soil C is 101.272816 and 90.712590 kg C/m² soil stand area, respectively.
Scores are 12.8674 (vegetation C, 2016) and 10.5668 (layer 3 fast N, 57311).
The full 0.1% per century target remains unmet. Layer 4/5 fast and slow C
meet the threshold; their fast N pools still exceed it.

Fresh static controls differ slightly from the October 7 executable results;
the cause is unverified. The matched new controls are the basis for this
retention comparison. No broader insensitivity is inferred from these pixels.

The full report, hashes, verification, raw runs and 19 PNG/PDF plot pairs are
on branch `equilibrium-diagnostics` at
`experiments/pedotransfer_som_retention_20261008/pedotransfer_som_retention_pixels2016_57311_20261008_run2/`.
The preliminary `run1` is retained and marked invalid for dynamic results
because an incremental build reused the static object. `run2` followed a
verified recompile/relink, with distinct executable hashes and changed
retention diagnostics. The isolated diagnostic source is preserved with
these artifacts; production logging remains removed. Production rebuild
succeeds using the existing build configuration.

## 2026-10-08: keep diagnostic artifacts on one branch

Imported the complete diagnostic archive history into this repository as
`equilibrium-diagnostics`, including the original snapshots and the corrected
SOM-retention rerun. The duplicate `local_repositories/` folder and verified
working copies of archived equilibrium output/plot directories and optimization
logs were removed. Diagnostic artifact checksums were checked before removal;
other output directories and unrelated local work remain in the working tree.
The branch retains all experiment scripts, configurations, plots, raw logs,
NetCDF data, restarts, executable snapshots and provenance. The current working
branch remains `master_infiltration_bug`, with its source edits uncommitted.

Removed four remaining local `AUTO_FERTILIZER` allocation warnings from
`src/grass/allocation_grass.c` and `src/tree/allocation_tree.c`, plus the
carbon-stock component printout from `src/lpj/check_fluxes.c` and calculations
used only by those messages. The locally enabled C-shift tables in
`src/soil/fprintsoil.c` are disabled again, restoring its original dump.
These additions are preserved on the diagnostic
branch. Existing model error/balance checks and configuration validation remain.
The equilibrium fixes, restored pedotransfer equations, selected parameters,
regular scientific outputs and `soilo2_layer` remain in production.

The incremental production build succeeds using the existing `Makefile.inc`.
No model simulations or tests were run for this logging/archive cleanup.

# Soil-Litter Equilibrium Experiment Protocol

Date: 2026-09-28

Detailed scientific concerns and the follow-up implementation plan are recorded
in [`LAWRENCE_SLATER_IMPLEMENTATION_NOTES.md`](LAWRENCE_SLATER_IMPLEMENTATION_NOTES.md).

## Problem

In the `AUTO_FERTILIZER` spin-up, `LitC` and `LitC_bg` continued to increase
after calls to `equilsoil()`, especially in permafrost regions. At the same
time, NPP, vegetation carbon, and soil carbon appeared approximately
equilibrated. Carbon accounting was checked separately and did not indicate a
missing flux. Nitrogen availability was sufficient, so the root-distribution
calculation is not considered the primary cause of this litter behavior.

## Current Findings

The historical output
`globalflux_spinup_ctrl_auto.csv`, completed on 2026-09-24 at 19:40, reaches
an approximately stable litter state. It was produced with
`FIXED_SOILPAR` and `soilpar_fixyear = -1750`, but it is not a controlled
confirmation that fixed soil parameters remove the litter increase. The
executable contained uncommitted source changes that are not identified by its
recorded Git hash, and several relevant source files changed afterward.

A later `FIXED_SOILPAR` run using the experimental `pedotransfer()` diverged
before the first `equilsom()` call. At year -1800, the historical and later
runs had respectively:

| Output | Historical run | Later fixed run |
|---|---:|---:|
| `LitC_bg` | 80.46 PgC | 331.78 PgC |
| `LitC` | 254.56 PgC | 441.69 PgC |

The first `equilsom()` call and `soilpar_fixyear` are both -1750. Therefore,
this divergence cannot have been initiated by the post-`equilsoil()` update.
With `soilpar_fixyear = -1750`, `FIXED_SOILPAR` still calls `pedotransfer()`
during the first 900 spin-up years (-2650 through -1751), so changes in that
function can alter the state before parameters are frozen.

Experiment C corrected the thaw-limited root redistribution in
`getrootdist()`, but litter carbon still increased. The correction therefore
does not resolve the post-`equilsoil()` behavior, and root redistribution is
not the primary cause of the litter trend.

The previous statement that `FIXED_SOILPAR` is a confirmed stable reference is
withdrawn pending a same-source reproduction run. The historical output shows
that a stable solution existed, but source differences prevent attribution to
the soil-parameter option alone.

## Implemented Code Changes

### `equilsom()` and `equilsoil()`

- Corrected the argument order in the `equilsoil()` call. Its final arguments
  are `iswetland` followed by `nremove`; they had previously been passed in the
  opposite order.
- Added `year` and `config` to `equilsom()` and updated all callers.
- Added a `pedotransfer()` call directly after `equilsoil()` when soil
  parameters are dynamic:
  `NO_FIXED_SOILPAR`, or `FIXED_SOILPAR` before `soilpar_fixyear`.
- Purpose: make hydraulic parameters consistent with the SOM pools changed by
  `equilsoil()`, instead of retaining parameters based on the old pools.

### `pedotransfer()` Experiments

- An experimental version replaced the direct `om_layer`/`wsat` calculation
  with a damped fixed-point iteration and explicitly preserved absolute liquid
  water and ice while capacities changed.
- A subsequent diagnostic commented out SOM contributions to the Saxton-Rawls
  equations and to `psi_sat` and `b`. That version produced the later fixed run
  described above and cannot be compared directly with the historical run.
- The complete experimental implementation is preserved as
  `src/soil/pedotransfer.c.experiment_D_2026-09-28`.
- The pre-replacement LPJmL pedotransfer routine, including its SOM terms and
  `f_sc` mixing, is preserved verbatim as `src/soil/pedotransfer_orig.c` and is
  not included in the build. The exact D-old-noSOM source is no longer archived
  in that file.
- For submission, active `src/soil/pedotransfer.c` restores the LPJmL
  `om_layer`, water-capacity, conductivity, tillage, and water/ice
  redistribution formulation. The only intentional difference from
  `pedotransfer_orig.c` is that `psi_sat` and `b` are kept static at their
  prescribed LPJmL soil-table values; the old `f_sc` mixture is not used.
- The independent published-equation wrapper is retained, but excluded from
  the production build, as `src/soil/pedotransfer_saxtonrawls.c`. Its isolated
  equations and regression check remain in `src/soil/saxtonrawls.c`,
  `include/saxtonrawls.h`, and `src/test/check_saxtonrawls.c`.

The current daily sequence has the pre-decomposition `pedotransfer()` call
commented out. The call immediately after `daily_littersom()` remains active,
so dynamic soil parameters are updated once per day after litter/SOM
decomposition.

### State Initialization and Land-Use Operations

- Initialized `organic_frac` to zero in `initsoil()` before dynamic soils are
  passed through `pedotransfer()`.
- Set the bedrock value to zero.
- Added `organic_frac` to `copysoil()` and to soil mixing in `setaside.c`.
- In `setaside.c`, stored area-weighted absolute water and ice before changing
  capacities and passed these amounts to `pedotransfer()`.
- Reconstructed `organic_frac` from the stored SOM pools in `freadsoil()`.
  This avoids undefined values after reading an existing restart and does not
  change the restart-file format.
- Earlier experimental `pedotransfer()` additions to `cultivate.c` and
  `landusechange.c` were undone; their original call structure is retained.

### Root-Zone Moisture Range

- Changed `forrootmoist(l)` from the first three soil layers (the upper 1 m) to
  all five root-soil layers (the upper 3 m).
- The macro is used only to accumulate the `ROOTMOIST` and crop-specific
  `CFT_SWC` outputs. It does not affect root distribution, water uptake,
  hydrology, litter decomposition, or any simulated state variable.
- This output-definition change is unrelated to the post-`equilsoil()` litter
  increase. It only changes those reported moisture values from an upper-1-m
  sum to an upper-3-m sum.

### Thermal Conductivity

- Added organic-soil constants and passed `soilpar_option` into
  `calc_soil_thermal_props()` and all its callers.
- The intended formulation keeps the original mineral-solid term for
  `PRESCRIBED_SOILPAR`:

  ```c
  tmp=K_SOLID_LOG*(1-por);
  ```

- For dynamic and fixed soil parameters, the implemented experimental
  formulation mixes solid conductivity from the mineral and organic endpoints:

  ```c
  k_solid=(1-organic_frac)*K_SOLID+
          organic_frac*K_ORGANIC_SOLID;
  tmp=log10(k_solid)*(1-por);
  ```

- This SOM-dependent block is disabled in the current source, which uses the
  original mineral-only expression for every soil parameter option. Re-enable
  the block only for the deferred thermal experiment E.
- When enabled, the new conductivity calculation is used only when both `johansen` and
  `with_conductivity` are true. In normal operation that is the daily call from
  `update_soil_thermal_state()`. Other calls mainly recalculate heat capacity
  and latent heat after initialization, percolation, or stand mixing.
- Existing thermal tests use `PRESCRIBED_SOILPAR` to retain their original
  mineral-only reference behavior.

### Diagnostic Scripts

- `scripts/getrootdist_ai.R` reproduces the current C implementation and the
  corrected root-distribution variant for comparison.
- `scripts/pedotransfer_ai.R` reproduces the pedotransfer calculations and
  visualizes the response before and after changes in SOM.
- `scripts/analyze_pedotransfer_orig.R` audits the complete preserved original
  routine over all non-rock textures and its SOM, tillage, fixed-point, and
  post-`equilsoil()` boundaries. Results and the recommended experiment matrix
  are documented in `PEDOTRANSFER_ORIG_BOUNDARY_ANALYSIS.md`.

### Thaw-Limited Root Distribution

- A likely bug was identified in the thaw-boundary-layer update:
  `rootdist_n[l-1] += rootdist_n[l-1] + redistribution` counts the existing
  root fraction in the boundary layer twice and can allow the adjusted root
  fractions to sum to more than one.
- This affects both nutrient uptake and `water_stressed()`. Even when nitrogen
  is sufficient, the bug can overestimate effective plant water access in
  thaw-limited permafrost soils and can therefore affect NPP and litter input.
- The correction is deliberately not included in experiments A and B.
  Experiment C applies only the `getrootdist()` correction on top of B, so its
  effect on water access, NPP, and litter can be identified separately.
- Experiment C still shows increasing litter carbon. The corrected
  `getrootdist()` implementation is retained for D-old-noSOM and subsequent
  experiments, but the root redistribution bug is no longer the main
  diagnostic target.

## Current Results

SR2006-LPJpar used `AUTO_FERTILIZER` and `NO_FIXED_SOILPAR`. The implementation
used for that historical experiment derived `wpwp`, `wfc`, `wsat`, `Ks`, and the
unsaturated-conductivity exponent from Saxton-Rawls while retaining LPJmL's
prescribed `psi_sat` and `b`. Its pre-equilibrium litter trajectory matches
A: `LitC_bg` is 79.51 PgC at -1800 and 79.57 PgC at -1750. After
`equilsom()`, it rises to 86.83 PgC at -1740, 113.88 PgC at -1700,
212.96 PgC at -1500, and 447.59 PgC at -1000. The partial run continues
increasing and had reached 617.64 PgC by -628 at the time of analysis.
The first post-equilibrium year also shows RH falling from 56.01 to
54.79 PgC/yr while NPP changes only from 56.89 to 56.65 PgC/yr.

The historical **SR2006-LPJpar-fixed** control used the paired run's executable
and source, with `FIXED_SOILPAR` and `soilpar_fixyear=-1750`. It has the same dynamic
Saxton-Rawls trajectory before -1750, then keeps `LitC_bg` between 77.06 and
80.22 PgC for more than 1200 analyzed years after `equilsom()` (mean
78.82 PgC). The fixed control therefore succeeds: the published Saxton-Rawls
implementation does not itself cause the litter drift. The failure requires
dynamic hydraulic recalculation from SOM pools that `equilsoil()` has
analytically replaced. Run files are:

- config: `lpjml_config_WIEMIP_auto_SR2006_LPJpar_fixed.cjson`
- launcher: `slurm_WIEMIP_SR2006_LPJpar_fixed.jcf`
- output suffix: `SR2006_LPJpar_fixed`
- restart: `restart_1850_nv_spitfire_auto_SR2006_LPJpar_fixed.lpj`

Result from the 2026-09-28 rebuild: D-old-noSOM completed successfully but did
not recover the stable litter trajectory. The divergence is already present
before the first `equilsom()` call at -1750: `LitC_bg` is 331.8 PgC in D at -1800,
compared with 80.4 PgC in the A run from the same day. By 1850, D reaches
1601.8 PgC `LitC_bg`, while A remains near 80.5 PgC. Because A also updates
pedotransfer dynamically before -1750, the divergence implicates the noSOM
hydraulic formulation rather than a fixed-versus-dynamic difference. The
problem is not caused by the post-`equilsoil()` pedotransfer call; it is in the
pre-equilibrium daily pedotransfer/decomposition trajectory.

The subsequent run using the restored LPJmL pedotransfer routine, with
prescribed soil-table `b` and `psi_sat` held static, has a different timing:
litter is stable during the dynamic pre-equilibrium phase, including up to the
first `equilsoil()` call, and begins increasing after `equilsoil()` is started.
This is evidence that the pre-equilibrium behavior of A-adjusted is recovered
by the LPJmL formulation with static `b` and `psi_sat`, but it does not resolve
the post-equilibrium litter drift. This qualitative result is distinct from
the D-old-noSOM result above; the corresponding run has not yet been
quantified here with year-by-year values.

Continue to use the mineral-only conductivity equations in
`calc_soil_thermal_props.c`:

```c
por=soil->wsat[layer];
tmp=K_SOLID_LOG*(1-por);
```

### Prescribed Pedotransfer `w_sat` Run

Historical experiment: `fixed_wsat_pedotransfer` was removed from the working
model on 2026-10-08. The following describes the earlier experiment. Its
original implementation/configurations remain in the local diagnostic archive;
current configurations no longer offer this override.

The post-`equilsoil()` litter increase persists with the restored LPJmL
pedotransfer formulation, despite static table `b` and `psi_sat`. The current
diagnostic enables `fixed_wsat_pedotransfer`, which replaces only the
Saxton-Rawls `w_sat` estimate with the prescribed soil-table `w_sat` in
`pedotransfer()`. The existing tillage adjustment remains
active, as do the SOM-dependent `wpwp` and `wfc` calculations and the rest of
the LPJmL parameter updates. Thermal calculations are unchanged. This tests
whether the SOM-dependent saturation estimate contributes to post-`equilsoil()`
litter increase.

- Baseline config: `lpjml_config_WIEMIP_auto_LPJmL_static_bpsi.cjson`
  (`fixed_wsat_pedotransfer: false`)
- Diagnostic config: `lpjml_config_WIEMIP_auto_LPJmL_static_bpsi_pedotransfer_wsat.cjson`
  (`fixed_wsat_pedotransfer: true`)
- Launcher: `slurm_WIEMIP_LPJmL_static_bpsi_pedotransfer_wsat.jcf`
- Output and restart prefixes are unique to `LPJmL_static_bpsi_pedotransfer_wsat`.

The earlier fixed-thermal run (job 2362071) is not a valid test of this
hypothesis. It produced NaNs beginning at -2647 (CH4 sink and soil nitrate),
followed by soil carbon at -2646, because table `w_sat` had not been loaded for
`NO_FIXED_SOILPAR`. That run config is retained as a record, but the thermal
switch has been removed from the source. The pedotransfer-`w_sat` variant now
loads and validates table `w_sat` in `fscansoilpar()` when this option is
enabled. The corrected experiment is currently running; results are not yet
available for interpretation.

Do not comment out the complete `calc_soil_thermal_props()` call: heat
capacity, latent heat, and conductivity are required by the enthalpy solver.
Do not comment out the assignment of `por`; both `por` and `tmp` must be set
for every `soilpar_option`.

The existing `bin/lpjml` was rebuilt on 2026-09-29 at 14:24 and produced the
SR2006-LPJpar result. Reuse it without rebuilding for SR2006-LPJpar-fixed so
the configuration switch is the only difference. The root correction, daily
call ordering, and `equilsom()` implementation remain unchanged.

## Comparison Matrix

| Run | Soil parameters | Root distribution | SOM-dependent hydraulics | SOM-dependent solid conductivity | Result or purpose |
|---|---|---|---|---|---|
| A-old | `FIXED_SOILPAR` | Original implementation | Enabled until -1750, then fixed | Disabled | Historical stable output; source state not preserved |
| A-adjusted | `FIXED_SOILPAR` | Corrected `getrootdist()` | Dynamic until -1750, then fixed | Disabled | Stable litter trajectory |
| SR2006-LPJpar (historical) | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Published Saxton-Rawls capacities and conductivity; prescribed LPJmL `psi_sat` and `b` | Disabled | Historical result: stable before -1750; litter increases after `equilsom()` |
| SR2006-LPJpar-fixed (historical) | `FIXED_SOILPAR` at -1750 | Corrected `getrootdist()` | Same Saxton-Rawls implementation until -1750, then fixed | Disabled | Historical result: stable after `equilsoil()` |
| LPJmL static-`b`/`psi_sat` (observed) | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Restored LPJmL `om_layer`, capacities, `Ks`, tillage, and redistribution; prescribed soil-table `b` and `psi_sat` held static | Disabled | Litter stable before the first `equilsoil()`; increases after `equilsoil()` begins |
| B | `NO_FIXED_SOILPAR` | Original implementation | Enabled | Disabled | Historical dynamic hydraulic test |
| C | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Enabled | Disabled | Litter carbon still increases |
| D-old-noSOM | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Old direct calculation without SOM terms | Disabled | Completed: litter diverges before first `equilsom()` |
| E | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Enabled | Enabled | Deferred: add the SOM thermal feedback |
| LPJmL static-`b`/`psi_sat` + prescribed pedotransfer `w_sat` (running) | `NO_FIXED_SOILPAR` | Corrected `getrootdist()` | Prescribed `w_sat`; other LPJmL SOM-dependent calculations and tillage remain active; table `b` and `psi_sat` static | Disabled | Testing whether prescribed `w_sat` prevents the post-`equilsoil()` litter increase; results pending |

Submission run files:

- Config: `lpjml_config_WIEMIP_auto_LPJmL_static_bpsi.cjson`
- Launcher: `slurm_WIEMIP_LPJmL_static_bpsi.jcf`
- Results and preprocessed configs use unique `LPJmL_static_bpsi_` filenames
  inside the existing `/p/tmp/sibylls/WIEMIP/spinup/` directory.
- Restart output: `/p/tmp/sibylls/WIEMIP/restart/*_LPJmL_static_bpsi.lpj`
- Input restart, when compiled with `FROM_RESTART`: the existing shared
  `restart_1850_nv_spitfire_auto.lpj`

Prescribed-pedotransfer-`w_sat` diagnostic run files:

- Config: `lpjml_config_WIEMIP_auto_LPJmL_static_bpsi_pedotransfer_wsat.cjson`
- Launcher: `slurm_WIEMIP_LPJmL_static_bpsi_pedotransfer_wsat.jcf`
- Output and restart names use the distinct `LPJmL_static_bpsi_pedotransfer_wsat`
  suffix.

Use identical restart state, climate, spin-up length, `AUTO_FERTILIZER`
configuration, and output period throughout. Do not interpret A-old as a
single-factor comparison because its exact uncommitted source state was not
archived. Because A-adjusted is also dynamic before -1750, D-old-noSOM shows
that the mineral-only noSOM formulation changes the pre-equilibrium trajectory.
Further comparisons should use the same rebuilt source except for the one
switch named in the matrix.

## Evaluation

Compare at least:

- `LitC`, `LitC_bg`, and above-ground litter carbon
- fast and slow SOM carbon by layer
- heterotrophic respiration and litter decomposition
- NPP, vegetation carbon, and soil carbon
- `wsat`, `wfc`, `wpwp`, `Ks`, `b`, and `psi_sat`
- soil temperature, freeze depth, and maximum thaw depth
- liquid water, ice, and water-table depth
- the year and day immediately before and after every `equilsoil()` call
- permafrost and non-permafrost cells separately

The key diagnostic is whether litter begins to diverge immediately after an
`equilsoil()`-induced jump in SOM and soil parameters, or only after the altered
temperature and freeze-thaw state has accumulated over subsequent years.

## Pixel 57311 Diagnostic

Pixel 57311 is being used to inspect a location with steadily increasing
litter. Three scratch runs use the same climate and spin-up settings:

- `lpjml_config_WIEMIP_pixel57311_normal.cjson`: dynamic soil parameters and
  SOM-derived `w_sat`.
- `lpjml_config_WIEMIP_pixel57311_fixedsoil.cjson`: `FIXED_SOILPAR`, fixed
  after year -1750.
- `lpjml_config_WIEMIP_pixel57311_fixedwsat.cjson`: dynamic soil parameters
  with prescribed table `w_sat` in pedotransfer.

The three-case launcher is
`run_pixel57311_pedotransfer_diagnostics.sh`; it is prepared for manual
submission by the user. Do not submit jobs from the coding environment.
Outputs and per-case logs use distinct `pixel57311_*` names. The annual
`PEDOTRANSFER_PIXEL` trace in each
run log records SOM, table and realized `w_sat`, `wfc`, `wpwp`, `whc`, `Ks`,
`beta`, `b`, `psi_sat`, bulk density, dry conductivity, liquid water, ice, and
`maxthaw_depth`, plus separate annual C stocks for `agtop`, `agsub`, and `bg`
litter and their combined total. The plotting wrapper selects the newest
matching log for each case and prints the selected paths. The spin-up output
config also contains the annual `maxthaw_depth` variable for the transient run
period. Logs from runs before the compartment fields were added still contain
only combined litter; rebuild and rerun before expecting the compartment plot.

### Latest Pixel Observations (2026-10-02)

The current plots show similar first-layer `om_layer` for the normal and
fixed-soil cases, while fixed-soil has more soil carbon in the upper three
layers. The fixed-`w_sat` case has lower `w_sat` and `wpwp`, and is the only
case with higher maximum thaw depth. These qualitative differences do not yet
identify a causal pathway. In particular, `om_layer` is capped at 8% and is a
pedotransfer diagnostic, so similarity in that value does not imply similar
soil-carbon stocks.

The first-layer comparison matters for `agsub`: its decomposition uses
layer-0 moisture response, temperature, water and oxygen. The previous log
field combined `agtop`, `agsub`, and BG, so it could not show which pool was
changing. The updated annual diagnostic writes their separate C totals. Use
those fields to see whether the rise is in incorporated litter, surface litter,
or BG litter; do not infer this from the combined stock.

## Diagnostic Update (2026-10-05)

The previous `PEDOTRANSFER_PIXEL` trace was emitted on day 365, so the old
response and soil-property plots were single end-of-year samples, not annual
means. At that snapshot, upper-layer `gtemp_soil` can be zero and
`littersom.c` floors its response at `2e-7`; layer 6 is outside the litter/SOM
processing loop. This explains why the old response plot looked zero in some
layers. Do not interpret those historical plots as annual means.

The current diagnostic code accumulates daily soil properties, water/ice,
`gtemp_soil`, `littersom_response`, and litter N, then writes annual means.
`response_agsub_wood` is the daily PFT response weighted by remaining agsub
wood C and averaged over the year. Vegetation C, litter C pools, and fast/slow
soil C remain year-end stocks. Rows identify the sample count with
`annual_mean_days`. The plotting wrapper rejects old logs without this marker
and uses a fresh output directory to prevent overwrites.

Focused C syntax/format and shell syntax checks passed. Full model execution and
R-script parsing were not possible locally because `mpiicx` and `Rscript` are
unavailable. Existing logs/plots remain untouched; rebuild and rerun before
using the revised annual-mean plots. Submit cluster runs manually.

## BG Litter Thaw-Boundary Test

The latest source change redistributes each PFT's `socfraction` profile using
`soil->mean_maxthaw` before applying the methane-enabled BG litter decomposition
and methane-production terms in `src/soil/littersom.c`. This makes BG litter
decomposition act only in thaw-accessible soil layers, with the existing
`getrootdist()` behavior at a partially thawed boundary layer. The experiment
does not alter the BG pool initialization or aboveground litter decomposition.
It is an experimental source change and should be interpreted separately from
the pre-existing local edits in `littersom.c` (including decomposition/O2
changes).

The output definitions are distinct: global `LitC` sums surface and
incorporated aboveground litter (`agtop` + `agsub`); BG litter is reported as
`LitC_bg`. The pixel diagnostic that sums `agtop`, `agsub`, and BG litter is a
combined litter stock, not the globalflux `LitC` variable. Thus simultaneous
increases in combined litter and global `LitC` require checking the aboveground
components independently; the new thaw restriction directly targets BG
decomposition, not aboveground `LitC`.

Prepared pixel 57311 run files use a separate `pixel57311_bgthaw_*` prefix:

- `lpjml_config_WIEMIP_pixel57311_bgthaw_{normal,fixedsoil,fixedwsat}.cjson`
- `run_pixel57311_bgthaw_diagnostics.sh`

They retain the shared 1850 input restart and the three parameter treatments
from the existing pixel diagnostic, but all output, restart, preprocessed
config, and scheduler-log names are unique. The run is prepared, **not
submitted**; submit manually after confirming the current executable includes
the intended source changes.

## Open Points

- `K_ORGANIC_DRY` and `C_ORGANIC_SOLID` are defined but are not yet used. The
  prescribed-pedotransfer-`w_sat` experiment does not change thermal
  calculations.
- `om_layer` and `organic_frac` represent different quantities. `om_layer` is
  an estimated organic-matter mass percentage, depends on `wsat`, and is capped
  at 8%. `organic_frac` is a carbon-density interpolation factor normalized by
  130 kg C m-3.
- The upper initial soil layer can already reach the 8% `om_layer` cap while
  `organic_frac` remains below one. Consequently, hydraulic Saxton-Rawls
  parameters and Lawrence-Slater interpolation can respond differently to the
  same SOM change.
- The stable historical `fixed_soilpar` output is not yet attributable to
  parameter fixing because its exact source state was not preserved.
- Experiment C has ruled out the root correction as a sufficient solution.
- The adjusted fixed run diverged before `equilsoil()`, showing that the
  pre-fixyear implementation of `pedotransfer()` or another daily source change
  can establish the litter imbalance before the equilibrium calls begin.

# Changes in `master_infiltration_bug` compared with `master`

## R9/R11 integration - 15 October 2026

The accompanying source change integrates R9 and R11 in `infil_perc.c`.
R9 uses the CLM spatial coefficient `1e-8 mm^-1`, retains the LPJmL slope
function/floor, and applies the dimensionless managed factor `maxdrain/50.0`.
The user accepts the existing porosity-based head and layer-boundary updates.
R11 changes `dt_h` to `24.0/ts` and exits the pulse loop after the MAXITER
fallback routes remaining infiltration to surface runoff.

The configured build and 11 focused R11 regression cases passed, including
undefined-behavior/bounds sanitizers with GCC 14.1.0. The pre-fix source fails
both the elapsed-time and iteration-cap regressions. Run with
`python3 tests/run_r11_timestep.py`; add `--sanitize` with the GCC module loaded.
The tests exercise production pulse setup/control and check 24-hour duration,
linear-reservoir decay, and routed-input plus fallback-runoff conservation.
For more than 1000 requested pulses, the retained fallback exports the
remaining input and stops; it does not simulate the unused portion of the day.

The [R9 three-pixel strict test](experiments/r9_check_balance_3pixel_20261015/REPORT.md)
and [55 PNG plots](experiments/r9_check_balance_3pixel_20261015/plots/index.html)
predate R11 and do not validate its combined full-model response. W0 was
committed separately at `24ae7e214`. No new three-pixel R11 run is claimed.
R6/L1-L6, R10, R12 and R13 remain separate review items. Earlier status
statements below retain their dated baseline; use this update and the
[current review index](HYDROLOGY_REVIEW_STATUS.md) for integration status.

## Scope and comparison

Written on 8 October 2026. This document explains the committed changes in the branch, using local `master` as the baseline:

| Reference | Commit |
| --- | --- |
| Baseline: `master` | `572e2b906ac2c55b2ee6661a93e4633b126254e4` |
| Compared branch: `master_infiltration_bug` | `ea23514d06108b368001346bcf12f78e809f2276` |

The comparison contains 26 changed files, including seven changed C routines. Local `master` is an older reference; some release and input-check changes in this comparison also belong to upstream development. It must not be treated as the latest remote master.

The working directory contains additional uncommitted changes. Those are outside this comparison. In particular, the subsequent equilibrium work is described in [EQUILIBRIUM_CHANGES.md](EQUILIBRIUM_CHANGES.md), and [changes.md](changes.md) describes additional local work. A value described below is the value in the committed branch, which may differ from the current working file.

Reasons explicitly established by the discussion or changelog are identified below. Where only the implementation is available, the likely purpose is described as an inference; the exact experimental justification is not established.

## Routine overview

| File and routine | Change | Purpose or reason |
| --- | --- | --- |
| `src/soil/infil_perc.c`: `infil_perc()` | Equal infiltration pulses and a per-step duration replace the slug-controlled loop. | Correct the repeated application of 24 hours of percolation within one day. Confirmed in our discussion. |
| `src/soil/daily_littersom.c`: `daily_littersom()` | Seven methane calculation steps per day instead of six. | Smaller numerical steps; stability or accuracy is the inferred purpose. |
| `src/soil/littersom.c`: `littersom()` | Soil anoxic reduction divisor `k_red` changes from 10 to 6. | Increase potential soil methane production; the calibration justification is not recorded. |
| `src/lpj/plant_gas_transport.c`: `plant_gas_transport()` | Change the stand selection and exclude uptake from wetland methane emissions. | Provide a natural-stand fallback and report emissions separately from uptake; inferred from the code. |
| `src/lpj/update_daily_cell.c`: `update_daily_cell()` | Apply the same methane reporting changes and remove cell area from `SWC_VOL`. | Adjust reported quantities and their area convention; inferred from the code. |
| `src/lpj/fwriteoutput.c`: `fwriteoutput()` | Remove the hardcoded methane-to-carbon conversion for wetland emissions. | Remove hardcoded output scaling, consistent with the commit message. |
| `src/lpj/filesexist.c`: `filesexist()` | Disable year-coverage checks for lightning and human ignition inputs. | Avoid rejection of standard input files by `lpjcheck`, documented in the changelog. |

## 1. `infil_perc()` — infiltration and percolation

### Previous calculation

The old loop split incoming water into slugs of at most 4 mm:

```c
while((infil > epsilon || freewater > epsilon) && maxit < MAXITER)
{
  slug=min(4,infil);
  infil-=slug;
  /* ... */
  perc=excess*(1-exp(-24/TT));
}
```

Here `excess` abbreviates the water expression used in the source. The issue was the constant `24`: each slug caused another full-day percolation calculation. With 10 mm of incoming water, the routine processed 4, 4 and 2 mm and applied the 24-hour expression three times. The water state changed between applications, but the elapsed time represented by the drainage calculation exceeded one day.

### Committed change and intended effect

The branch defines `SLUG_A` as 4 mm and calculates a fixed number of equal pulses:

```c
Real slug=0;
int ts,dt_h;

ts=ceil(infil/SLUG_A);
if(ts>0)
  slug=infil/ts;
else
  ts=1;
dt_h=24/ts;
```

The new `for` loop runs `ts` times. The percolation expression becomes:

```c
perc=excess*(1-exp(-dt_h/TT));
```

The intention is to distribute one day over all pulses. For 10 mm, this gives three pulses of approximately 3.33 mm and three drainage steps of 8 hours. The 4 mm maximum already existed; the macro gives it a name. Equal pulse sizes are an additional change from the previous 4 + 4 + 2 mm partition and can affect intermediate saturation and runoff.

The fixed loop also replaces the old termination condition based on remaining infiltration and `MAXITER`. Any positive infiltration now starts the loop, whereas the old condition used `epsilon`. With initial free water and no incoming infiltration, one step with a zero slug is retained. The original routine already supported processing initial free water.

The committed diff introduces no new hydraulic conductivity, travel-time, nitrogen transport or thermal equation. Thermal properties are still recalculated every second loop iteration. Much of the large file diff is indentation caused by the loop replacement.

### Issue found: integer timestep

Both `ts` and `dt_h` are integers. Therefore `24/ts` truncates fractional hours:

| Number of steps | Intended hours per step | Actual hours per step | Total actual hours |
| --- | ---: | ---: | ---: |
| 3 | 8 | 8 | 24 |
| 5 | 4.8 | 4 | 20 |
| 7 | approximately 3.429 | 3 | 21 |
| 25 | 0.96 | 0 | 0 |

For infiltration greater than 96 mm at this point in the routine, `ts` exceeds 24 and `dt_h` becomes zero. This suppresses the percolation term using this duration. Other water movements in the routine can still occur.

The required correction would be:

```c
int ts;
Real dt_h;
/* ... */
dt_h=24.0/ts;
```

This is a proposed correction, not a change made while writing this document. Changing only `24` to `24.0` would still truncate the result when assigning it to an integer `dt_h`.

### Issue found: iteration limit

The old loop stopped at `MAXITER`, which is 1000. The new loop has no corresponding limit, but the existing block that sends remaining infiltration to surface runoff when `maxit==MAXITER` remains inside it. If `ts` exceeds 1000, later iterations continue applying the fixed slug after that runoff assignment. This can double-count water. Such a step count requires more than 4000 mm of infiltration at the loop entry, but the control-flow inconsistency remains and should be resolved when correcting the timestep.

## 2. `daily_littersom()` — methane calculation steps

The committed change is:

```c
int timesteps=6;  /* previous */
int timesteps=7;  /* branch */
```

The methane-enabled calculation therefore uses seven regular steps per day instead of six: approximately 3.43 hours instead of 4 hours per step. The existing refinement factor `faststep=6` remains unchanged. If every regular step needs refinement, the maximum becomes 42 substeps per day instead of 36.

The existing criterion for refinement, based on a change larger than 20% of the saved methane or oxygen stock, is unchanged. Rates passed to the calculation are divided by the corresponding step count, so increasing the number of steps still represents one day.

Smaller steps can improve numerical stability or accuracy; that is the inferred reason. The available commit messages do not provide a convergence experiment supporting the specific choice of seven. The non-methane `littersom_nomethane()` path is unchanged by this diff. Later uncommitted changes to rollback and flux accounting are separate.

## 3. `littersom()` — anoxic soil methane production

The branch changes `k_red` from 10 to 6. `k_red_litter` remains 2. The affected soil production expression includes:

```c
methaneflux_soil =
  soil->pool[l].fast.carbon*k_soil10.fast/k_red/timesteps
  *gtemp_soil[l]
  *exp(-(soil->O2[l]/soil->wsat[l]/soildepth[l]*1000)/O2star);
```

`k_red` is a divisor. Reducing it weakens the reduction of soil methane production under anoxic conditions. At identical pool sizes, temperature, oxygen and timestep, the expression increases by `10/6`, or approximately 66.7%.

This does not imply a 66.7% increase in final emissions: carbon availability, oxygen, oxidation and transport respond during a simulation. The change is a process parameter adjustment. The exact reason for selecting 6 and its supporting calibration are not recorded in the available commit messages. The current working file has subsequent edits and must be checked separately before interpreting a new run.

## 4. `plant_gas_transport()` — reporting methane transported through plants

The branch first checks whether the cell contains an explicit `WETLAND` stand. It then adds plant methane emissions to `CH4_EMISSIONS_WET` from:

- `WETLAND` stands when an explicit wetland stand exists;
- `NATURAL` stands when no explicit wetland stand exists.

Previously, only `WETLAND` stands contributed. The inferred purpose is to provide this diagnostic in configurations where natural stands represent the relevant methane source without a separate wetland stand.

The quantity added also changes from `CH4_plant_all + CH4_sink` to `CH4_plant_all`. Positive plant emissions therefore enter the wetland emissions diagnostic without subtracting uptake. Uptake remains separately accounted for in the sink output and balance.

The physical transport equations are unchanged by this committed diff. Total methane emissions continue to use `stand->frac`; the wetland diagnostic remains unweighted by stand fraction. Its area convention needs explicit review for cells with several contributing stands. The fallback also means the output name alone does not identify an explicit wetland stand in every configuration.

## 5. `update_daily_cell()` — methane and soil water outputs

### Wetland methane reporting

Ebullition and litter/soil methane emissions receive the same stand-selection rule as plant transport: explicit wetland stands when present, otherwise natural stands.

Ebullition still adds `ebul`. The litter/soil contribution changes from `CH4_em + CH4_sink` to `CH4_em`, separating emissions from uptake in this diagnostic. The inferred purpose is consistent reporting across the different methane pathways.

The affected physical flux calculations and their existing balance accounting are unchanged by this diff. As in plant transport, total methane emissions are weighted by `stand->frac`, while `CH4_EMISSIONS_WET` is not. Any interpretation as a grid-cell mean needs to account for that distinction.

### Soil water output

The accumulation of `SWC_VOL` changes from:

```c
(w*whcs + w_fw + wpwps + ice_depth + ice_fw)
  *stand->frac*cell->coord.area
```

to:

```c
(w*whcs + w_fw + wpwps + ice_depth + ice_fw)
  *stand->frac
```

These are schematic versions of the source expressions with the common `stand->soil` prefix omitted. The change removes multiplication by cell area. Previously, water depth in mm multiplied by area in square metres represented a volume in litres, or `dm3`. The new expression represents stand-fraction-weighted water depth.

The likely purpose is to report water per unit area rather than total cell volume. However, the committed `par/outputvars.cjson` still labels this output as `dm3` and describes a soil water volume. The normal writer does not automatically restore cell-area multiplication. The output definition and unit metadata therefore need to be reconciled. This reporting change does not itself change soil water storage or the water balance.

## 6. `fwriteoutput()` — wetland methane output conversion

The output writer changes:

```c
writeoutputvar(CH4_EMISSIONS_WET,WC/WCH4);
```

to:

```c
writeoutputvar(CH4_EMISSIONS_WET,1);
```

The previous factor converted methane mass to carbon mass, approximately `12/16`. Removing it leaves the accumulated methane mass unconverted unless the output configuration supplies a conversion. For the same accumulated flux, the numerical output increases by approximately `16/12`, or 33.3%.

The commit message says output writing was adjusted to avoid hardcoding, which supports removing a conversion from the writer. However, the committed default metadata for this output remains `gC/m2/month`, with a scale of 1. Since the accumulators represent methane mass, the default label and scaling require review together. The change affects reported values, not internal methane production or transport.

## 7. `filesexist()` — lightning and human ignition input checks

The calls to `checkclmfile()` for lightning and human ignition change the `check` argument from `TRUE` to `FALSE`.

The 6.1.2 changelog explains that the last-year check should be disabled so `lpjcheck` does not reject standard input. The implementation disables the year-coverage block, including both first-year and last-year checks, for these two inputs. This applies in the relevant NetCDF and CLM paths. File-opening and other applicable type or unit checks remain.

This is an upstream input-check correction included because local `master` is older. It does not change infiltration, soil equilibrium or methane process equations.

## 8. Parameter and configuration changes

### Atmospheric methane: `par/lpjparam.cjson`

- `pch4` changes from 801 to 808.2 ppb, changing the default preindustrial atmospheric methane concentration.
- The extra `ch4_ip: 1790` entry is removed. The committed parameter reader reads `pch4`; the reason for removing the extra key is not documented in the commit message.
- The comment beside `pch4` still says 801 ppb and is inconsistent with the new value.

The dataset or calibration used to select 808.2 ppb is not established by the available history.

### Photosynthesis and root distribution: `par/pft.cjson`

`ALPHAA` changes from 0.70 to 0.72. This parameter describes the fraction of photosynthetically active radiation assimilated at ecosystem level relative to leaf level. It changes photosynthesis parameterization; the specific calibration reason is not recorded.

Seven `beta_root` values change:

| PFT or crop | Previous | Branch | General root-profile effect |
| --- | ---: | ---: | --- |
| Tropical broadleaved evergreen tree | 0.942 | 0.962 | Deeper |
| Flood-tolerant tropical broadleaved evergreen tree | 0.942 | 0.952 | Deeper |
| Tropical broadleaved raingreen tree | 0.981 | 0.971 | Shallower |
| Temperate broadleaved summergreen tree | 0.966 | 0.976 | Deeper |
| Temperate C3 grass | 0.93 | 0.94 | Deeper |
| Sphagnum moss | 0.90 | 0.92 | Deeper |
| Rice | 0.91 | 0.94 | Deeper |

The reader calculates layer fractions from differences of powers of `beta_root` at the layer boundaries and normalizes over the rooting domain. Increasing the parameter generally shifts the distribution deeper. These changes can affect access to water and nitrogen and therefore vegetation and soil carbon indirectly. They are additional parameter adjustments whose effects should be distinguished from the infiltration correction in a controlled comparison.

### PNV configuration: `lpjml_config_pnv.cjson`

`landuse_year_const: 2100` is removed. This configuration has land use disabled, so removing an irrelevant land-use setting is the inferred reason. It is not a change to the equilibrium algorithm.

## 9. Remaining changed files

The following account for the remaining files in the 26-file comparison:

- Release metadata: `.zenodo.json`, `CITATION.cff` and `VERSION` update to 6.1.2; `INSTALL.md` updates the version heading and archive name.
- `CHANGELOG.md` records the 6.1.2 input-check correction and associated credits.
- Version headers only: `input.cjson`, `input_netcdf.cjson`, `lpjml_config.cjson`, `par/hydro.cjson`, `par/manage_irrig_systems_with_dummy_laimax_data.cjson`, `par/netcdf.cjson`, `par/outputvars.cjson`, `par/soil.cjson` and `par/soil_rock_ice.cjson`.
- Reference-output sidecars: `testcase_2cell/globalflux.csv.json` and `testcase_2cell/globalflux_spinup.csv.json` update version and provenance metadata. No numerical CSV changes are present in this comparison. These metadata updates do not demonstrate correctness of the model changes.

## 10. Items to resolve before interpreting a comparison run

1. Correct the integer `dt_h` in `infil_perc()` so the drainage steps sum to 24 hours.
2. Reconcile the fixed timestep loop with the remaining `MAXITER` runoff fallback.
3. Define whether wetland methane output represents methane mass or carbon mass, then align output scaling and metadata.
4. Define the area convention for wetland methane output and its natural-stand fallback, especially for multiple contributing stands.
5. Align `SWC_VOL` accumulation with its documented units and name.
6. Document the calibration evidence for seven methane steps, `k_red=6`, atmospheric methane and the PFT parameter changes. They can independently change simulation results.

These are findings from code inspection. This document does not claim that the branch has been validated by a new run. No source code was modified and no simulation, build or test was run for this documentation task.

## Reproducing the comparison

```bash
# Committed branch changes relative to local master.
git diff --stat master...master_infiltration_bug
git diff master...master_infiltration_bug

# Inspect infiltration changes while ignoring indentation differences.
git diff -w master...master_infiltration_bug -- src/soil/infil_perc.c

# Read the committed file rather than the modified working copy.
git show master_infiltration_bug:src/soil/infil_perc.c

# Inspect the associated commit history.
git log --oneline master..master_infiltration_bug
```

For a comparison against the locally cached remote reference, use `origin/master...master_infiltration_bug` instead. That comparison has a different baseline and omits changes already shared with remote master. No fetch was performed for this document.

# Original LPJmL Pedotransfer Boundary Analysis

## Scope and conclusion

This audit reproduces the preserved historical routine in
`src/soil/pedotransfer_orig.c`. It evaluates all 13 non-rock LPJmL soil classes
over 0--130 kg C m-3, the complete range used by that routine's SOM mixing
fraction. The submission version in `src/soil/pedotransfer.c` now uses the same
LPJmL water-capacity and conductivity formulation while keeping `b` and
`psi_sat` static at their prescribed soil-table values.

The original formulation is numerically finite over this domain, and its
implicit organic-matter/porosity mapping has one attracting solution. The
problem is therefore not an unstable algebraic fixed point. The important
behavior is instead a strong, piecewise coupling:

1. `equilsoil()` abruptly replaces the fast and slow SOM pools.
2. `pedotransfer()` converts that pool change into new pore volume, wilting
   point, field capacity, plant-available storage, conductivity, bulk density,
   dry thermal conductivity, and retention parameters.
3. It immediately repartitions the existing absolute water and ice and books
   storage that no longer fits as `balance.excess_water`.
4. Those changes affect hydrology, temperature, gas diffusion, oxygen stress,
   litter decomposition, and plant water availability on following days.

The stable `FIXED_SOILPAR` result is consistent with this chain. It does not
show that any one equation is solely responsible, but it establishes that the
dynamic SOM-to-hydraulics coupling is required for the observed post-
`equilsoil()` litter drift.

## Reproduced calculation

For each root-zone layer, the old routine first diagnoses organic matter from
the current carbon pools and the *previous* saturation value:

```text
rho_C   = (C_fast + C_slow) / layer_depth       [g C m-3]
OM (%)  = clamp(rho_C / (13500 (1 - wsat_old)), 0, 8)
```

It then evaluates the Saxton--Rawls regressions for `wpwp`, `wfc`, and `wsat`.
For the top tillage layer it applies `df_tillage` to saturation and a 0.2
field-capacity correction. Separately, it uses

```text
f_sc    = clamp(rho_C / 130000, 0, 1)
psi_sat = (1 - f_sc) psi_sat_parameter + f_sc 10.3
b       = (1 - f_sc) b_parameter       + f_sc 2.7
```

Thus `b` and `psi_sat` remain SOM-dependent in the original routine. They use
the LPJmL soil-table values as mineral endpoints and Letts organic values as
the other endpoints; they are not calculated by the Saxton--Rawls retention
equations.

The audit solves the `wsat_old -> OM -> wsat_new` map from both 0.1 and 0.9.
This represents the value approached by repeated daily calls. It also retains
the first post-drop step, because the call directly after `equilsoil()` uses
the pre-equilibration `wsat`.

## Numerical boundaries

Across all soil classes and the full carbon-density range:

| Test | Result |
|---|---:|
| Invalid ordering (`wpwp < wfc < wsat`) | 0 cases |
| Non-finite hydraulic states | 0 cases |
| Maximum dependence on low/high initial solution | 5.4e-12 |
| Maximum absolute fixed-point derivative | 0.746 |
| Iterations needed at 1e-12 tolerance | 2--82 |
| Carbon density where the 8% OM cap starts | 29--52 kg C m-3 |
| Activation of the 0.05 `wsat-wfc` clamp | none |
| Maximum capacity contraction after a 23% C drop | 61.7 mm m-1 |

The solution is unique, but the derivative of 0.746 means that the previous
porosity can materially affect the first several daily recalculations. The
largest one-step versus converged difference after the test drop is 9.73
percentage points in `wsat`.

### Three carbon regimes

For each texture, let `rho_cap` be the carbon density at which OM reaches 8%.
It is texture-dependent because porosity is part of the conversion.

1. **Below `rho_cap`:** capacities respond continuously to SOM. A carbon
   decrease generally contracts porosity and available storage, with a
   texture-dependent response.
2. **Crossing the cap:** if `rho_before >= rho_cap` but
   `0.77 rho_before < rho_cap`, a 23% decrease moves the layer from the plateau
   onto the steep regression. This is the highest-sensitivity interval.
3. **Above `rho_cap / 0.77`:** the tested decrease leaves OM capped, so
   `wpwp`, `wfc`, `wsat`, and `Ks` do not change through the OM regressions.
   However, `b` and `psi_sat` still change until 130 kg C m-3 because `f_sc`
   has a separate, much higher cap.

The largest tested contraction occurs for silt loam at 30 kg C m-3. A 23%
drop gives:

| Variable | Before/response |
|---|---:|
| OM before | 8.00% |
| OM after first recalculation | 6.48% |
| OM after repeated recalculation | 4.04% |
| `delta wpwp` | -0.90 percentage points |
| `delta wfc` | -2.32 percentage points |
| `delta wsat` | -6.17 percentage points |
| `delta Ks` | -29.5% |
| Potential displaced water at saturation | 61.7 mm m-1 |

The displaced-water value is an upper bound: it assumes the layer was
saturated. Actual displacement depends on liquid and ice content at the call.
Even without displacement, changing denominators and storage thresholds alters
normalized moisture, free water, gas-filled porosity, and decomposition state.

At 40 kg C m-3, representative one-step responses to the same drop are:

| Texture | `delta wfc` | `delta wsat` | `delta Ks` | Potential excess |
|---|---:|---:|---:|---:|
| Sand | -3.43 pp | -4.75 pp | -8.0% | 47.5 mm m-1 |
| Loam | -2.22 pp | -4.52 pp | -21.5% | 45.2 mm m-1 |
| Clay | +0.69 pp | -0.22 pp | -23.7% | 2.2 mm m-1 |

The sign is not uniform. In clay, the old field-capacity equation can increase
`wfc` while `wsat` decreases, reducing free pore space from both sides.

## Departures from published Saxton--Rawls

The preserved routine is a hybrid LPJmL implementation, not a literal
Saxton--Rawls implementation.

### Field-capacity coefficient is squared

Line 93 evaluates:

```text
wfc = wfct + (1.283 wfct)^2 - 0.374 wfct - 0.015
```

The published/Table-3 form implemented in `src/soil/saxtonrawls.c` is:

```text
wfc = wfct + 1.283 wfct^2 - 0.374 wfct - 0.015
```

The old expression therefore multiplies the quadratic term by `1.283^2`
instead of `1.283`. It raises both `wfc` and `wsat`; the maximum difference is
5.89 percentage points (clay at 0% OM). This is the largest clear equation-
level discrepancy and should be tested independently from SOM coupling.

### Additional LPJmL choices

- The old minimum `wsat-wfc` gap is 0.05, while the isolated published
  implementation uses 0.005. Neither clamp activates for the 13 parameterized
  textures over the tested SOM and tillage ranges, so this is not implicated
  in the current result.
- `b` and `psi_sat` are linear mineral/organic mixtures, not Saxton--Rawls
  outputs.
- `beta_soil = -2.655/log10(wfc/wsat)` is calculated independently from the
  mixed `b`.
- The OM regressions stop changing at 8%, while mixed `b` and `psi_sat`
  continue changing to 130 kg C m-3. This creates two different transition
  scales inside one function.

## Tillage boundary

`NTILLLAYER` is one, so density adjustment applies only to the uppermost soil
layer. Across the full tested domain, changing `df_tillage` from 1 to the
full-tillage value 0.667 produces:

| Quantity | Range |
|---|---:|
| Increase in `wsat` | 8.80--20.11 percentage points |
| Increase in `wfc` | 1.76--4.02 percentage points |
| Change in `Ks` | +74.6% to +2834% |

This is important for agricultural stands but is unlikely to explain a
natural/permafrost litter signal by itself. It should be stratified out rather
than mixed into the primary diagnosis.

## Downstream pathways

The routine does more than assign pedotransfer coefficients:

- `wpwp`, `wfc`, and `whc` define absolute plant-available storage and the
  suction response used in `water_stressed()`.
- `wsat`, `Ks`, `beta_soil`, `b`, and `psi_sat` control infiltration,
  percolation, perched water, and water-table equilibrium in `infil_perc()`.
- `wsat` changes pore volume, O2/CH4 diffusion, and the oxygen limitation terms
  used directly by `littersom()`.
- `wsat`, `bulkdens`, and `k_dry` alter the thermal calculation and therefore
  frozen/unfrozen decomposition conditions.
- Lines 134--223 repartition absolute water and ice after every parameter
  change. Storage above the new capacity is removed in the order free water,
  free ice, available water, and available ice, then recorded as
  `balance.excess_water`.
- `wpwps` is included as an implicit always-filled store in `soilwater()`.
  A changing wilting point therefore changes represented storage even when no
  meteorological flux occurred; the `excess` term is used to close that
  accounting change.

`pedotransfer()` does not modify litter directly. The evidence supports an
indirect feedback through these hydraulic, gas, and thermal pathways.

For the pixel 57311 diagnosis, the pathway from the upper layer deserves
specific attention: methane-enabled `agsub` decomposition uses layer-0 soil
moisture response, temperature, water, and oxygen. `agtop` uses litter
moisture and litter temperature, so hydraulic effects are more indirect; BG
litter is a separate belowground pathway. The first-layer `om_layer` diagnostic
is capped at 8%, so compare it alongside actual fast/slow soil-carbon stocks,
not as a substitute for them.

## Recommended bounded experiments

Use the original formulation as the baseline and change one parameter group at
a time. Keep the executable, forcing, restart, root distribution, and
equilibration schedule identical.

1. **Instrument the first transition.** For every layer, write values
   immediately before `equilsoil()`, immediately after it but before
   `pedotransfer()`, after `pedotransfer()`, and daily for at least the next
   year: fast/slow C, diagnosed OM, all hydraulic outputs, absolute liquid and
   ice stores, `excess`, soil temperature, O2, litter decomposition, RH, NPP,
   and litter input. Write litter stocks separately for `agtop`, `agsub`, and
   BG; do not rely on a combined litter total to identify which pool drifts.
2. **Classify layers by cap crossing.** Compare layers below `rho_cap`, inside
   `[rho_cap, rho_cap/0.77)`, and above `rho_cap/0.77`. The hypothesis predicts
   the largest immediate hydraulic response in the middle group.
3. **Capacity branch only.** Dynamically update `wpwp`, `wfc`, `wsat`, `whc`,
   `Ks`, `beta_soil`, `bulkdens`, and `k_dry`, while holding `b` and `psi_sat`
   at their LPJmL parameter values.
4. **Retention branch only.** Freeze capacities, conductivity, and thermal
   properties at -1750, while dynamically updating only mixed `b` and
   `psi_sat`.
5. **Equation test.** In the original routine only, replace the squared
   coefficient on line 93 with `1.283*wfct*wfct`. Do not combine this with any
   other change.
6. **Jump versus gradual response.** Compare the immediate update with a
   bounded ramp from old to new parameters over 30, 365, and 1825 days. This
   tests whether the failure is caused by the discontinuity or by the eventual
   hydraulic state.
7. **Water-repartition diagnostic.** Retain the standard water-conserving
   repartition, but separately output each contribution to `excess` and each
   source pool. This distinguishes a storage jump from subsequent ecosystem
   feedback without violating the water balance.

The existing `FIXED_SOILPAR` run is the required negative control. The next run
should use the selected submission formulation with dynamic LPJmL capacities
and conductivity and static prescribed `b` and `psi_sat`. The archived
SR2006-LPJpar experiment shows that dynamic capacities can coincide with
post-equilibration drift even when `b` and `psi_sat` are prescribed.

Pixel 57311 annual traces now include distinct `agtop`, `agsub`, and BG C
stocks. The plotting wrapper chooses the newest matching log per experiment
and reports the selected paths. Existing logs without the new fields must not
be treated as pool-resolved; rebuild and rerun to generate the separate
compartment plot. Cluster jobs are submitted manually by the user, not by the
coding environment.

## Reproducible outputs

- Script: `scripts/analyze_pedotransfer_orig.R`
- Main figure: `figures/pedotransfer_orig_sensitivity.png`
- Hydraulic branches: `figures/pedotransfer_orig_hydraulic_branches.png`
- Complete sweep: `analysis/pedotransfer_orig/carbon_density_sweep.csv`
- Per-texture bounds: `analysis/pedotransfer_orig/boundary_summary.csv`
- Field-capacity comparison:
  `analysis/pedotransfer_orig/field_capacity_formula_comparison.csv`
- 23% SOM-drop test:
  `analysis/pedotransfer_orig/equilsoil_23pct_drop_sensitivity.csv`
- Tillage test: `analysis/pedotransfer_orig/tillage_boundary_sweep.csv`

The 23% perturbation is a global run-level approximation. Layer-specific pool
changes and actual water/ice states must be captured in the instrumented run
before assigning the observed litter increase to a particular equation.

# Lawrence-Slater SOM Implementation: Concerns and Work Plan

Date: 2026-09-28

## Purpose

This document records concerns about the partial implementation of
Lawrence-Slater organic-soil physics in LPJmL. It is intended as a working note
for diagnosis, implementation, and controlled experiments. These points are
hypotheses unless explicitly marked as confirmed.

Primary references:

- Lawrence, D. M. and Slater, A. G. (2008), *Incorporating organic soil into a
  global climate model*, Climate Dynamics 30, 145-160,
  DOI: [10.1007/s00382-007-0278-1](https://doi.org/10.1007/s00382-007-0278-1)
- [CTSM soil and snow thermal properties](https://escomp.github.io/CTSM/tech_note/Soil_Snow_Temperatures/CLM50_Tech_Note_Soil_Snow_Temperatures.html)
- [CTSM hydraulic properties](https://escomp.github.io/CTSM/tech_note/Hydrology/CLM50_Tech_Note_Hydrology.html)

## Current Observation

In the `AUTO_FERTILIZER` spin-up, `LitC` and `LitC_bg` increased after
`equilsoil()` calls, particularly in permafrost regions. NPP, vegetation carbon,
and soil carbon appeared approximately equilibrated, nitrogen was sufficient,
and carbon accounting did not indicate a missing flux.

The 24 September output produced with `FIXED_SOILPAR` reaches an approximately
stable litter state. This is now treated only as a historical reference, not
as confirmation that fixing soil parameters removes the increase. The exact
uncommitted source state used to build that executable was not archived.

A later `FIXED_SOILPAR` run used the experimental `pedotransfer()` and already
diverged before the first `equilsom()` call at year -1750. At year -1800,
`LitC_bg` was 331.78 PgC in the later run versus 80.46 PgC in the historical
run; `LitC` was 441.69 versus 254.56 PgC. This demonstrates that the two runs
differ during the first 900 spin-up years and cannot isolate the effect of
`FIXED_SOILPAR`.

With `soilpar_fixyear = -1750`, the fixed option still updates hydraulic
parameters through `pedotransfer()` from spin-up year -2650 through -1751.
Thus an altered pedotransfer formulation can establish a different litter,
water, and freeze-thaw state before parameters are frozen.

The original litter problem predates the proposed SOM-dependent thermal
extension. Therefore, that extension cannot be the original cause, although it
could strengthen or weaken the feedback in future experiments.

## Pixel 57311 Follow-up (2026-10-02)

The current pixel plots show similar first-layer `om_layer` in the normal and
fixed-soil cases, while fixed-soil has higher soil-carbon stocks through the
first three layers. The fixed-`w_sat` case has lower `w_sat` and `wpwp`, and is
the only case with higher maximum thaw depth. These are qualitative
observations, not evidence that one parameter alone caused the carbon or
litter differences. `om_layer` is an 0--8% pedotransfer estimate derived from
soil carbon and the previous porosity; values clipped at the 8% cap can hide
differences in carbon stocks.

The upper-layer result is especially relevant to `agsub`, whose decomposition
uses layer-0 moisture response, temperature, water and oxygen in
`littersom()`. `agtop` decomposition instead uses litter moisture and litter
temperature, with indirect links to soil hydraulic and thermal properties.
BG litter is a separate pathway. The global `LitC` stock sums `agtop` and
`agsub`; `LitC_bg` is separate. Therefore the earlier combined pixel litter
trace could not explain why aboveground `LitC` and BG litter both changed.

The pixel diagnostic now records separate annual C totals for `agtop`,
`agsub`, and `bg` in addition to the combined total. The plotting wrapper picks
the newest matching log for each case and reports which files it used. Existing
logs were produced before these fields were added; rebuilding and rerunning is
required for a pool-resolved plot. Cluster submission remains manual by the
user; do not submit jobs from the coding environment.

### Diagnostic Averaging Update (2026-10-05)

The prior `PEDOTRANSFER_PIXEL` trace was emitted on day 365 and was a single
end-of-year sample for soil state and decomposition responses. New code
accumulates soil properties, water/ice, `gtemp_soil`, `littersom_response`, and
litter N over daily updates and reports annual means. It also records
`response_agsub_wood`, weighted daily by remaining incorporated wood C across
PFTs and then averaged over the year. Vegetation C, litter C pools, and fast/
slow soil C remain year-end stocks. New rows carry `annual_mean_days`; existing
logs and plots are snapshots and must be regenerated from the rebuilt model.

## What Appears Correct

### Carbon-density normalization

The implemented fraction is

```c
organic_frac = clamp(carbon_density / 130000.0, 0, 1);
```

with carbon density in `g C m-3`. This is dimensionally equivalent to the
Lawrence-Slater expression

```text
f_sc = soil carbon density / 130 kg C m-3.
```

The normalization constant and units therefore appear correct. No factor of
two should be applied here. The factor of two in `om_layer` serves a different
purpose: it converts carbon approximately to organic-matter mass for the
Saxton-Rawls equations.

## Main Concern: A Hybrid Parameterization

Lawrence-Slater/CLM uses one organic fraction consistently to mix mineral and
organic endpoints for hydraulic and thermal properties. The current LPJmL
implementation combines two approaches:

| Property | Historical LPJmL treatment before the submission choice below |
|---|---|
| `wsat`, `wfc`, `wpwp` | Saxton-Rawls using `om_layer`, capped at 8% |
| `Ks` | Derived from Saxton-Rawls capacities |
| `b`, `psi_sat` | Linear Lawrence-Slater-style mixing using `organic_frac` |
| saturated solid conductivity | Currently mineral-only; partial SOM mixing deferred |
| dry conductivity | Mineral formulation |
| solid heat capacity | Constant mineral value |

Consequently, the parameters describing one layer may represent different
effective mineral-organic mixtures. For example, `om_layer` can already be
capped at 8% while `organic_frac` continues to increase toward one. In that
case, `b` and `psi_sat` continue changing while `wsat`, `wfc`, and `wpwp` may
change little or not at all.

## Hydraulic Concerns

### 1. Organic `b` is constant at every depth

The current code uses

```c
#define b_som 2.7
soil->b[l]=(1-f_sc)*soil->par->b+b_som*f_sc;
```

In CLM, the organic endpoint represents the transition from fibric surface
peat to sapric material with depth:

```text
B_organic = min(2.7 + 9.3 * z / 0.5, 12.0)
```

Approximate endpoint values at the LPJmL layer midpoints are:

| Layer midpoint | CLM organic `B` | Current LPJmL endpoint |
|---:|---:|---:|
| 0.10 m | 4.56 | 2.7 |
| 0.35 m | 9.21 | 2.7 |
| 0.75 m and deeper | 12.0 | 2.7 |

This is a large discrepancy. The current implementation assigns surface-like
fibric peat behavior to deep organic-rich soil. Because `b` influences the
soil-water retention curve and unfrozen water below 0 degrees C, this is a
leading candidate for the permafrost-specific response.

### 2. Porosity is not mixed as in Lawrence-Slater

CLM calculates porosity using

```text
theta_sat = (1-f_sc) * theta_sat_mineral
          + f_sc     * theta_sat_organic,
```

where the organic endpoint varies approximately from 0.93 near the surface to
0.83 for deeper sapric material. LPJmL instead obtains `wsat` from
Saxton-Rawls using `om_layer`.

This is not necessarily invalid as an independent parameterization, but it is
not a consistent Lawrence-Slater mixture when `b` and `psi_sat` use `f_sc`.

### 3. Saturated conductivity is not mixed as in CLM

CLM treats organic saturated hydraulic conductivity separately because it can
be orders of magnitude larger than mineral conductivity. It also uses a
connected/unconnected organic-fraction treatment. LPJmL derives `Ks` from the
Saxton-Rawls capacities:

```c
soil->Ks[l]=1930*pow(soil->wsat[l]-soil->wfc[l],3-lambda);
```

The LPJmL equation may be retained as a model choice, but it should not be
described as a complete Lawrence-Slater implementation.

### 4. `psi_sat` uses a constant organic endpoint

LPJmL uses `psi_som = 10.3 mm` in all layers. CLM applies a comparatively small
depth dependence toward sapric peat. This discrepancy is probably less
important than the `b` discrepancy but should be resolved for consistency.

## Dynamic Feedback Concern

Lawrence and Slater derived the organic fraction from a prescribed global soil
carbon-density dataset and used it as a soil physical property. LPJmL derives
it from prognostic fast and slow SOM pools:

```c
f_sc = (fast.carbon + slow.carbon) / layer_volume
       / MAX_SOM_C_DENSITY;
```

This creates the following feedback:

```text
SOM changes
  -> organic_frac changes
  -> hydraulic parameters change
  -> water and freeze-thaw conditions change
  -> vegetation and decomposition change
  -> litter input and SOM change
```

The concern is strongest at `equilsoil()`: that routine replaces SOM pools
analytically, so a long-term carbon adjustment becomes an instantaneous change
in physical soil properties. This dynamic use is not necessarily impossible,
but it was not the implementation evaluated by Lawrence and Slater and needs
independent validation.

Possible alternatives to test later include:

1. A prescribed, time-invariant physical organic fraction.
2. A slowly varying physical fraction with a bounded annual rate of change.
3. Separation of passive peat/soil material controlling physics from active
   fast and slow carbon pools controlling biogeochemistry.

These alternatives should not be introduced during experiments A-D because
they change the scientific question.

## Thermal Concerns

### 1. Mineral solid conductivity is fixed

LPJmL uses

```c
K_SOLID = 8 W m-1 K-1.
```

CLM calculates the mineral solid conductivity from sand and clay, producing a
range between the clay and quartz-rich endpoints rather than one global value.
The proposed interpolation

```c
k_solid=(1-f_sc)*K_SOLID+f_sc*K_ORGANIC_SOLID;
```

has the correct mixing structure but retains this simplified mineral endpoint.

### 2. Dry conductivity remains mineral-only

CLM mixes dry conductivity as

```text
k_dry = (1-f_sc) * k_dry_mineral + f_sc * 0.05.
```

LPJmL currently changes only the proposed saturated solid conductivity. At low
saturation, the Kersten interpolation approaches the mineral `soil->k_dry`, so
the insulating effect of organic soil is omitted precisely under dry
conditions.

### 3. Solid heat capacity remains mineral-only

LPJmL currently uses

```c
c_mineral = 1.9259e6 J m-3 K-1
```

for all soil solids. CLM mixes the mineral endpoint with

```text
c_organic = 2.5e6 J m-3 K-1.
```

Adding this dependence is not only a local parameter substitution. LPJmL uses
enthalpy as a state variable, so changing heat capacity requires careful energy
conservation and potentially enthalpy remapping when the physical fraction
changes.

### 4. The current thermal extension is partial

Changing only `k_solid` is useful as a controlled sensitivity experiment, but
it should be labelled partial. It does not represent the complete
Lawrence-Slater thermal formulation until dry conductivity, heat capacity, and
the mineral texture dependence are handled consistently.

## Leading Hypotheses for the Litter Problem

The most plausible chain is currently:

1. `equilsoil()` changes prognostic SOM pools abruptly.
2. Daily or post-`equilsoil()` pedotransfer converts this jump into new
   `om_layer` and hydraulic parameters.
3. Under the selected submission formulation, capacities and conductivity
   follow the LPJmL Saxton-Rawls regressions, while `b` and `psi_sat` stay at
   the prescribed LPJmL soil-table values.
4. The inconsistent parameter set alters unfrozen water, plant water access,
   and decomposition in permafrost soil.
5. Litter input and decomposition no longer balance after the equilibrium
   reset.

This remains a testable hypothesis, not a demonstrated mechanism. The later
fixed run adds a second finding: substantial litter divergence can arise before
`equilsoil()` when the daily pedotransfer formulation differs. Therefore, the
post-`equilsoil()` feedback cannot be evaluated until the pre-equilibrium
trajectory is reproduced with a controlled source version.

Relevant source differences introduced after the historical run include:

- the experimental fixed-point and water/ice redistribution changes in
  `pedotransfer.c`;
- removal of the pre-decomposition daily `pedotransfer()` call while retaining
  the post-decomposition call;
- moving `killstand()` from before the stand loop to the end of the daily
  update;
- correction of the `equilsoil()` argument order and addition of an immediate
  post-`equilsoil()` pedotransfer call;
- correction of `getrootdist()`.

The root correction alone did not remove the litter increase. The active
thermal-conductivity equation remains mineral-only, so the partial organic
thermal extension is not responsible for the current comparison.

## Recommended Work Sequence

### Current controlled experiments

1. **A-old:** Historical `FIXED_SOILPAR` run; stable litter, but exact source
   state not preserved. Use as a reference only.
2. **A-adjusted:** `FIXED_SOILPAR`; pedotransfer remains dynamic before the
   -1750 fix year and the litter trajectory is stable.
3. **D-old-noSOM:** Use the restored old pedotransfer structure, comment out
   only its SOM contributions to hydraulic parameters, and run
   `NO_FIXED_SOILPAR`. The 2026-09-28 rebuild completed, but litter already
   diverged before the first `equilsom()` call: `LitC_bg` was 331.8 PgC at
   -1800 and 1601.8 PgC at 1850, compared with about 80 PgC in the same-day A
   run. Since A is also dynamic in this interval, this implicates the noSOM
   hydraulic formulation and rules out the post-`equilsoil()` pedotransfer call
   as the first cause.
4. **B:** `NO_FIXED_SOILPAR` with the old pedotransfer and mineral-only
   conductivity.
5. **SR2006-LPJpar:** `NO_FIXED_SOILPAR` with an independent implementation of
   the published Saxton-Rawls 2006 water-content, density, and conductivity
   equations, prescribed LPJmL `psi_sat` and `b`, and mineral-only thermal
   conductivity. The trajectory matches A before the first `equilsom()` call,
   but `LitC_bg` increases from 79.57 PgC at -1750 to 86.83 PgC at -1740,
   113.88 PgC at -1700, 447.59 PgC at -1000, and 617.64 PgC at -628 in the
   analyzed output snapshot.
6. **SR2006-LPJpar-fixed:** The control uses the identical executable and
   Saxton-Rawls implementation with `FIXED_SOILPAR` at -1750. The litter
   trajectory remains stable for more than 1200 simulated years after the
   first `equilsom()` call: `LitC_bg` stays between 77.06 and 80.22 PgC
   (mean 78.82 PgC in the analyzed output). This confirms that the published
   Saxton-Rawls implementation is stable when fixed and isolates the drift to
   recomputing hydraulic capacities from analytically replaced SOM pools.
7. **C:** Same as B with the `getrootdist()` correction. This correction did
   not remove the litter increase.
8. **D/E:** Further hydraulic and thermal sensitivity experiments are deferred
   until a reproducible fixed-parameter reference is established.

The fixed-point experimental implementation is preserved as
`src/soil/pedotransfer.c.experiment_D_2026-09-28`. The pre-replacement LPJmL
routine, including its SOM terms and `f_sc` mixing, is preserved verbatim as
`src/soil/pedotransfer_orig.c`; it is not the D-old-noSOM variant. The active
submission version in `src/soil/pedotransfer.c` restores that LPJmL hydraulic
formulation but keeps `psi_sat` and `b` static at their prescribed LPJmL
soil-table values. Consequently, its only scientific difference from
`pedotransfer_orig.c` is removal of the `f_sc` retention-parameter mixture.

The independent published Saxton-Rawls wrapper is archived as
`src/soil/pedotransfer_saxtonrawls.c` and excluded from the production build.
Its helper in `src/soil/saxtonrawls.c` reproduces all twelve rounded reference
rows in Saxton and Rawls (2006), Table 3. The executable used for the historical
SR2006-LPJpar experiment was rebuilt on 2026-09-29 at 14:24.
Reuse that executable unchanged for SR2006-LPJpar-fixed so the soil-parameter
option is the only behavioral difference.

The full boundary audit of the preserved original hybrid routine is in
`PEDOTRANSFER_ORIG_BOUNDARY_ANALYSIS.md`. It finds a unique attracting
OM/porosity solution, but strong threshold sensitivity when an `equilsoil()`
SOM decrease crosses the 8% OM cap. In the 23% test perturbation, saturation
capacity contracts by up to 61.7 mm per metre. It also identifies the squared
field-capacity coefficient on original line 93 as a separate equation-level
departure from published Saxton--Rawls that must be tested independently.

### Diagnostics before further implementation

Record values immediately before and after every `equilsoil()` call for each
soil layer:

- fast and slow SOM carbon
- carbon density, `organic_frac`, and `om_layer`
- `wsat`, `wfc`, `wpwp`, `Ks`, `b`, and `psi_sat`
- liquid water and ice in absolute millimeters
- soil temperature, freeze depth, and maximum thaw depth
- litter input, litter decomposition, and heterotrophic respiration

Compare permafrost and non-permafrost cells separately.

### Subsequent implementation experiments

Make one scientific change per experiment:

1. Replace constant `b_som` with the depth-dependent organic endpoint.
2. Test Lawrence-Slater porosity mixing instead of Saxton-Rawls `wsat`.
3. Evaluate a consistent treatment of `wfc`, `wpwp`, and `Ks`.
4. Test prescribed versus prognostic `organic_frac`.
5. Complete thermal mixing for solid conductivity and dry conductivity.
6. Design an energy-conserving implementation before changing solid heat
   capacity.

Each experiment must preserve absolute water and ice when hydraulic capacities
change and must retain carbon, nitrogen, water, and energy balance checks.

## Decisions Still Required

- Is `organic_frac` intended to describe current biogeochemical carbon or a
  slower physical soil/peat fraction?
- Should LPJmL retain Saxton-Rawls hydraulics, adopt Lawrence-Slater mixing, or
  define and validate an explicit hybrid?
- Should organic endpoints vary with absolute depth, layer midpoint, or degree
  of decomposition?
- How should abrupt physical-property changes after `equilsoil()` be avoided?
- How should restart compatibility and energy conservation be handled when
  thermal properties become dynamic?

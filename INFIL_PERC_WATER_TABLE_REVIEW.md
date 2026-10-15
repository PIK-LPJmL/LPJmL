# Review of water-table dynamics and vertical flow in `infil_perc.c`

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

## Verdict

**The implementation is not yet internally consistent.** Several individual equations have a sound basis, but the branches that combine them contain sign, indexing, geometry and accounting errors. I would resolve these before interpreting a water-table or equilibrium comparison as evidence that the hydrology is correct.

The clearest errors are:

1. Removing water from `wa` can raise the water table instead of lowering it.
2. The perched-drainage stopping condition fails when the requested drainage has been satisfied.
3. The equilibrium water-content calculation uses incorrect top-layer geometry and mixes parameters from different layers within one integral.
4. Water-table movement and aquifer storage use different recharge amounts below the soil.
5. The normal drainage loop skips the fifth soil layer and can omit nitrate accounting on its final iteration.

There are also differences from the published parameterization. A closed total water balance does not establish that water-table depth, vertical redistribution and flux attribution are correct.

## Scope and evidence

Review date: 8 October 2026. Primary scope: the current working copy of [infil_perc.c](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:525), from line 525 to the end. Earlier infiltration/percolation, soil storage definitions, initialization, pedotransfer, daily callers, thermal adjustment, nitrate transport and runoff routing were inspected for context.

- Branch HEAD: `ea23514d06108b368001346bcf12f78e809f2276`.
- Reviewed file SHA-256: `277c51dd38afabf5b09c27f9243d3c0144756e038ede36a88c6fd118c6fd134a`.
- Line numbers refer to this working copy, including its uncommitted edits.
- The block after line 525 is unchanged from HEAD in the inspected diff. These findings should not all be attributed to the recent timestep-loop change.
- Evidence consists of code inspection, mathematical derivations and arithmetic examples. No model simulation, build or test suite was run. No model source was edited.

The publication comparison uses Schaphoff et al. (2026), [Implementing methane dynamics into the LPJmL6 model](https://gmd.copernicus.org/articles/19/7615/2026/), sections 2.2.1–2.2.4. I also consulted the cited [CLM4.5 technical description](https://files.cesm.ucar.edu/models/clm/4.5/CLM45_Tech_Note.pdf), sections 7.4.2.1, 7.5 and 7.6. The derivations below are my analysis of the code, with an explicit sign convention.

## Findings overview

“High” means the issue can change water-table direction, equilibrium, storage consistency or associated transport. “Medium” means an integration or parameterization issue that needs resolution, with impact depending on the configuration.

| ID | Priority | Location in `infil_perc.c` | Finding |
| --- | --- | --- | --- |
| R1 | High | 919–935 | Wrong sign when residual drainage removes aquifer water. |
| R2 | High | 813–832 | Perched-drainage completion is tested against positive `epsilon` despite a nonpositive residual. |
| R3 | High | 593–619 | Incorrect equilibrium averaging in the upper layer; mixed hydraulic parameters in the deeper-layer integral. |
| R4 | High | 28–39, 653–755 | `lwt` is used both for the layer above the table and for the layer through which the table moves. |
| R5 | High | 643–646 | Darcy-flow distance is discontinuous and does not consistently represent the sampled layer's location. |
| R6 | High | 559, 658–689 | Below-soil table movement includes a Darcy term absent from the aquifer storage update. |
| R7 | High | 897–916 | Drainage skips soil layer 5; a `break` bypasses its nitrate-flux bookkeeping. |
| R8 | Medium | 794, 840–865 | Slope dependence and agricultural depth decay differ from the publication. |
| R9 | Medium | 805–824 | Perched-drainage coefficient has unresolved dimensions; table movement uses porosity rather than drainable storage. |
| R10 | Medium | 941–1017 | Inundation and negative-water repairs change geometry or redistribute water without a defined local flux. |
| R11 | High | 199, 335 | Earlier timestep division still uses integer operands, despite `dt_h` now being `Real`. |
| R12 | Medium | 507–522, 1141–1156 | Rainwater harvesting and tillage consolidation are each applied twice. |
| R13 | Medium | 705–751, 957–976, 1032–1168 | Later water movements do not consistently update tracers, heat transport and flux diagnostics. |

## 1. Storage, coordinates and layer indices

### Coordinates and units

The code defines `soil->wtable` as depth below the surface in mm. Therefore:

- Positive depth: water table below the surface.
- Negative depth: nominal inundation above the surface.
- Recharge that increases saturated storage should decrease depth.
- Drainage that decreases saturated storage should increase depth.

For this report, let `z_w` denote that depth, `p = psi_sat > 0` the suction magnitude, `B = b`, and `theta_s = wsat` the volumetric porosity. Actual matric head in the code is negative:

$$
\psi(\theta)=-p\left(\frac{\theta}{\theta_s}\right)^{-B}.
$$

`Ks` is in mm/hour. Multiplication by 24 in the groundwater calculation gives a daily conductivity. A conductivity multiplied by a dimensionless head gradient and one day gives a water amount in mm. The one-day interval is implicit in this block.

### Stored water

[soilwater()](/p/projects/open/sibyll/LPJmL6_revision/src/soil/soilwater.c:21) counts all six layer stores, snow, litter water, the rainwater buffer and `wa`. In each layer:

$$
W_l=w_l\,whcs_l+w_{fw,l}+ice_{depth,l}+ice_{fw,l}+wpwps_l.
$$

The `allwater` and `allice` macros split this quantity into liquid and ice, including water below the wilting point. `wtable` itself is not a water store. Changing only `wtable` cannot be detected by a total water-mass check.

The default configuration has five soil layers and a sixth bedrock layer:

| C index | Physical layer | Top–bottom depth, mm |
| ---: | --- | --- |
| 0 | Soil 1 | 0–200 |
| 1 | Soil 2 | 200–500 |
| 2 | Soil 3 | 500–1000 |
| 3 | Soil 4 | 1000–2000 |
| 4 | Soil 5 | 2000–3000 |
| 5 | Bedrock | 3000–13000 |

`BOTTOMLAYER` is 5, an index, not the number of the deepest root layer. Consequently, `layerbound[BOTTOMLAYER-1]` is 3000 mm and `layerbound[BOTTOMLAYER]` is 13000 mm. This distinction matters throughout this routine.

### Meaning of `findwtlayer()`

For a table deeper than 200 mm, the helper returns the last layer whose bottom is at or above the table. For example:

| `z_w`, mm | Returned `lwt` | Layer containing the table |
| ---: | ---: | ---: |
| 100 | 0 | 0 |
| 400 | 0 | 1 |
| 700 | 1 | 2 |
| 1500 | 2 | 3 |
| 2500 | 3 | 4 |
| 3200 | 4 | 5 |

Thus `lwt` usually means the fully unsaturated layer immediately above the containing layer. The top layer is a special case: there is no separate layer above it, and the helper still returns 0. Using this convention is possible, but each subsequent calculation must distinguish these roles explicitly.

## 2. Mathematical derivations and derivatives

### 2.1 Retention curve and hydrostatic water content

The derivative of the matric head is:

$$
\frac{\partial\psi}{\partial\theta}
=\frac{pB}{\theta_s}
\left(\frac{\theta}{\theta_s}\right)^{-B-1}>0.
$$

Wetter soil has a less negative matric head. Under the hydrostatic profile used by this code, the water content at a point `z` above the table is:

$$
\theta_E(z;z_w)=\theta_s
\left(1+\frac{z_w-z}{p}\right)^{-1/B},\qquad z<z_w.
$$

Below the table, use `theta_s`. The associated unsaturated matric head is `-p-(z_w-z)`. With depth positive downward, total head is `H = psi - z`, which is constant in this profile. The constant air-entry offset does not affect the gradient.

Its sensitivity to water-table depth is:

$$
\frac{\partial\theta_E}{\partial z_w}
=-\frac{\theta_s}{Bp}
\left(1+\frac{z_w-z}{p}\right)^{-1/B-1}<0.
$$

A deeper table means a drier hydrostatic profile at a fixed point.

### 2.2 Correct layer averaging

For a layer with top `a`, bottom `c` and thickness `c-a`, define:

$$
r=1-\frac1B,\qquad
F(d)=\frac{p\theta_s}{r}
\left[\left(1+\frac d p\right)^r-1\right],\qquad d\ge0.
$$

Integrating the hydrostatic profile gives:

$$
\overline\theta_E=
\begin{cases}
\theta_s,&z_w\le a,\\[3pt]
\dfrac{F(z_w-a)+\theta_s(c-z_w)}{c-a},&a<z_w<c,\\[8pt]
\dfrac{F(z_w-a)-F(z_w-c)}{c-a},&z_w\ge c.
\end{cases}
$$

Each integral uses the parameters of the layer being averaged at both endpoints. This formulation is continuous when the table crosses either layer boundary. For `B=1`, the corresponding integral is logarithmic; the inspected default mineral and organic values have `B>1`.

These expressions describe the code's air-entry-shifted equilibrium profile for a homogeneous material or an individual layer. A fully layered hydrostatic reference also needs a common total-head datum across interfaces. Independently changing the air-entry offset in each layer does not by itself establish that global condition.

### 2.3 Darcy-flow sign

With depth positive downward:

$$
q_{down}=-K\left(\frac{\partial\psi}{\partial z}-1\right).
$$

Writing `delta_psi = psi - psi_E` removes the hydrostatic gradient:

$$
q_{down}=-K\frac{\partial\delta\psi}{\partial z}.
$$

If the deviation at the table is zero and the layer above has deviation `delta_psi_u`, a finite-difference approximation is:

$$
q_{down}\simeq K\frac{\delta\psi_u}{L},\qquad L>0.
$$

This is the sign structure of `wh=smp1-zq` and `-ka*(0-wh)/L` in the code. It gives downward recharge for soil wetter than its equilibrium profile and upward tendency for soil drier than that profile. **This sign is reasonable.** Adding another gravity term to this deviation formulation would require rederivation.

However, the mean water content used to obtain `zq`, the actual sampled water content and the distance `L` must describe compatible locations or volumes. That condition is not consistently satisfied here.

For fixed receiving-layer conductivity and fixed geometry:

$$
\frac{\partial q_{down}}{\partial\theta_u}
=\frac{K}{L}\frac{pB}{\theta_s}
\left(\frac{\theta_u}{\theta_s}\right)^{-B-1}>0.
$$

The conductivity expression itself is `K = Theta_ice * 24 * Ks * s^(2B+3)`, so `d ln K / d ln s = 2B+3`. This strong dependence makes phase and layer selection consequential.

### 2.4 Specific yield and table movement

For a homogeneous profile of total depth `D`, with a table inside the profile:

$$
W(z_w)=F(z_w)+\theta_s(D-z_w).
$$

Differentiation gives:

$$
\frac{dW}{dz_w}
=-\theta_s\left[1-\left(1+\frac{z_w}{p}\right)^{-1/B}\right]
=-S_y(z_w).
$$

Therefore, for downward recharge `R` and outward drainage `D_r`, both positive amounts:

$$
\Delta W=R-D_r,\qquad
\Delta z_w\simeq-\frac{R-D_r}{S_y}.
$$

In particular, drainage alone gives `Delta z_w = +D_r/S_y`: the table moves down. Also:

$$
\frac{dS_y}{dz_w}
=\frac{\theta_s}{Bp}
\left(1+\frac{z_w}{p}\right)^{-1/B-1}>0.
$$

The code's `S=max(S,0.02)` is a numerical regularization. For large changes, a more consistent update solves the finite storage change, `R-D_r = integral from z_new to z_old of S_y(z) dz`, rather than using one initial value of `S_y`. Layer-specific parameters require piecewise treatment or a derivative of the complete layered storage profile.

For ponded water above the surface, an explicit pond store has unit storage response: lowering pond height by 1 mm removes 1 mm of water. Extrapolating a soil specific-yield floor of 0.02 into this region does not describe that store.

### 2.5 Drainage sensitivity

For a depth-decay drainage law written in code units as `q = A exp(-f*z_w/1000)`:

$$
\frac{\partial q}{\partial z_w}=-\frac f{1000}q.
$$

Greater depth should reduce drainage. Changes in the slope factor and `f` alter drainage independently of the water-table algorithm.

## 3. Detailed findings

### R1 — Residual aquifer drainage has the wrong sign

Location: [lines 919–935](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:919).

After layer drainage, `rsub_top_tot` is negative if water still needs to be removed. The code decreases `wa`, then executes:

```c
soil->wtable+=rsub_top_tot/S;
```

Adding a negative amount decreases positive-down depth and raises the table. This contradicts the storage derivative above. The branch that exhausts `wa`, at line 930, has the same direction error for the amount actually removed.

For a hand trace, take `z_w=2500 mm`, `wa` sufficient, and residual drainage of 1 mm. With loam values `theta_s=0.439`, `p=354.8 mm`, `B=5.39`, `S_y=0.140839`. Expected movement is approximately **+7.10 mm**; the code gives **−7.10 mm**. At this depth the preceding layer-drainage loop is empty, so this branch is directly reachable.

Correction direction: use the positive amount actually withdrawn from `wa` to increase depth. Do not use the requested amount if the store is exhausted. Apply the same convention in both branches.

### R2 — Perched drainage does not stop when satisfied

Location: [lines 813–832](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:813).

`drain_perched` is made negative. Each withdrawal is also negative and is subtracted from this residual. With nonnegative available water, the residual approaches zero from below. The completion test is:

```c
if(drain_perched>=epsilon)
```

It is false when the requested drainage has just been met exactly. The `else` then assigns `wtable=layerbound[l]`, and later layers can assign still deeper boundaries despite having no drainage left to remove.

Example: request 1 mm from a layer containing 100 mm free water. Withdrawal is −1 mm; residual becomes zero; the condition fails; the table is moved to the layer bottom. This is not a small-timestep approximation to a storage change.

Correction direction: recognize a residual within tolerance of zero, update the table from the actual withdrawn amount, record all fluxes, then stop. Flux bookkeeping must occur before any `break`.

### R3 — Equilibrium water-content averaging is inconsistent

Location: [lines 578–619](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:578).

There are four distinct problems.

**Top-layer partial saturation.** For `0 < z_w < 200 mm`, `findwtlayer()` returns 0 and `z_w-layerbound[0] < epsilon`. Line 593 therefore assigns full saturation to the entire layer. The unsaturated part above the table is ignored.

**Top layer with table below it.** For `200 < z_w < 500 mm`, `lwt` is still 0. Lines 599–602 integrate a gap of `z_w-200` but weight it using `z_w`; the supposed saturated thickness `200-z_w` is negative. This is not the average over the top layer.

Using the loam parameters above:

| Table depth, mm | Correct mean for layer 0 | Current expression |
| ---: | ---: | ---: |
| 100 | 0.43381662 | 0.43900000 |
| 400 | 0.39216142 | 0.40098195 |

These are evaluations of the equations, not simulated output.

**Mixed hydraulic parameters.** Lines 617–619 use `psi_sat[lwt]` and `b[lwt]` at one endpoint and the preceding layer's parameters at the other endpoint, with only the current layer's prefactor. That expression is not an integral of either layer's retention curve. Restoring organic-matter-dependent `psi_sat` and `b` makes this especially relevant because adjacent layers need not share these values.

For a loam current layer spanning 200–500 mm with `z_w=700 mm`, and a preceding layer with organic endpoint values `p=10.3 mm`, `B=2.7`, the correct current-layer mean is approximately 0.387163. The mixed expression gives approximately 6.52414 and is clipped to 0.439. Clipping hides the integration error and changes the calculated equilibrium head.

**Virtual versus actual volume.** When the table is below 13000 mm, lines 584–586 average over the gap between the bottom boundary and the table. But line 565 still obtains actual wetness from the fixed sixth layer. These are different volumes. Comparing their averages does not provide a consistent equilibrium diagnostic without a separate virtual-layer state or a mapping between them.

Correction direction: calculate the equilibrium average for an explicitly named layer or virtual volume, using its own boundaries and parameters throughout. Compare it with an actual water content for that same volume.

### R4 — The layer index changes meaning between calculations

Location: [helper](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:28) and [table movement](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:691).

For a table at 1500 mm, `lwt=2`: layer 2 is above the table; layer 3 contains it. Using layer 2 for the unsaturated head and layer 3 for conductivity is a defensible pairing.

However, the rising-table loop starts at `l=lwt` and uses layer 2's `S`, capacity and freezing condition while moving the table from 1500 toward 1000 mm, through layer 3. It also places `outflux` water into layer 2. The initial specific yield at lines 653–657 likewise uses the layer above the table. The falling-table loop starts with the same index.

For a table inside the top 200 mm, line 637 instead takes conductivity from layer 1 even though the table is in layer 0. The partial-layer branch at line 606 is unreachable for `lwt>0` under the helper's current definition: it requires `z_w < layerbound[lwt]`, whereas the helper selects that index only after `z_w >= layerbound[lwt]`.

Correction direction: distinguish an above-table layer, a containing layer and any virtual aquifer layer. Determine geometry, specific yield and freezing restrictions from the relevant containing interval. Changing the helper alone would break callers that currently expect an above-table index.

### R5 — The Darcy gradient distance is not consistent

Location: [lines 643–646](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:643).

The denominator switches between `z_w+1` and `2*(z_w-layerbound[lwt])`. Neither is generally the distance from the sampled layer to the water table, and they do not match at the switching point.

Example: `lwt=2`, lower boundary 1000 mm, `p=354.8 mm`. At `z_w=1035.48 mm`, the denominator jumps from approximately 1036.48 mm to 70.96 mm. Holding the head difference and conductivity fixed, this introduces an approximately **14.61-fold flux jump**. The ±10 mm cap can obscure the discontinuity in output but does not remove it.

Correction direction: derive a continuous distance from the locations used by the discretization. For a fully unsaturated layer represented by its midpoint, `z_w-midlayer[lwt]` is a possible starting point. A table within a layer needs separate treatment; this expression should not simply be substituted everywhere.

### R6 — Table movement and storage use different below-soil recharge

Location: [lines 559–689](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:559).

Call the calculated Darcy amount `Q_D` and the bottom percolation `P_b=outflux`. The code sets:

```text
qcharge_tot1 = P_b
qcharge_tot  = Q_D + P_b
```

When the table is below 3000 mm, it then performs, before overflow handling:

```text
Delta wa     = P_b
Delta wtable = -(Q_D + P_b)/S
```

The geometry and storage therefore respond to different amounts. With `P_b=0`, `Q_D` alone moves the table while `wa` remains unchanged before drainage. If `Q_D` is an additional physical exchange, the corresponding withdrawal and addition are missing. If it diagnoses exchange already represented by bucket flow, adding it to `P_b` needs justification to avoid counting the same process twice in table movement.

**An important CLM distinction:** inside the soil column, a diagnostic recharge calculation does not necessarily require a second transfer to the underlying aquifer. CLM4.5 separates this case from recharge below the soil and solves soil moisture with its own vertical-flow equations. Its below-soil aquifer increment uses the actual recharge-minus-drainage balance. Thus “`Q_D` is not added to `wa` everywhere” is not by itself a valid criticism. Here the specific inconsistency is the below-soil pairing above and its coupling to the bucket solver. See [CLM4.5, section 7.6](https://files.cesm.ucar.edu/models/clm/4.5/CLM45_Tech_Note.pdf#page=188).

The earlier bucket loop routes water through all six layers, not just to the water-table interface. Only percolation out of layer 5 becomes `outflux`. When the table is inside the soil, lines 705–751 can put that bottom outflow back into upper layers. The implementation therefore needs an explicit description of how bottom percolation, diagnosed recharge and internal saturated-zone redistribution relate.

**Vertical-flow conclusion:** downward bucket percolation exists. The negative Darcy amount does not itself add water to a dry upper layer or withdraw it from a donor. Consequently this block does not establish a conservative implementation of upward capillary water supply. Changing table depth alone does not provide that water to roots.

### R7 — Fifth-layer drainage and nitrate bookkeeping are skipped

Location: [lines 897–916](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:897).

The loop condition is `l<BOTTOMLAYER-1`, or `l<4`. It excludes soil layer 5 at index 4. Yet `active_wa` previously includes that layer's free water, so water counted as available can be skipped during withdrawal.

For a table at 2500 mm, `lwt=3`; the loop starts at 4 and runs zero times. Residual drainage goes directly to `wa`, including the wrong-sign update in R1, even if layer 4 has abundant free water.

When a shallower layer satisfies the drainage request, `break` executes before `nrsub_top[l]-=rsub_top_layer`. Actual water removal from that layer is absent from the nitrate-transport driver at line 1046. A total nitrogen balance can still close because the nitrate simply remains in the layer.

Correction direction: include all intended soil donor layers, and record actual withdrawals before checking whether to exit. Changing just the loop bound is insufficient; final aquifer handling and layer geometry need adjustment together.

### R8 — Drainage parameters differ from the published description

Location: [lines 794 and 840–865](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:840).

The implementation uses `maxdrain*max(0.001,tan(beta))`. Its slope dependence is linear in the tangent and has a positive floor. The publication's Eq. (9) specifies `maxdrain*tan(beta)^2`. This changes rates substantially. [Schaphoff et al., section 2.2.2](https://gmd.copernicus.org/articles/19/7615/2026/).

For `maxdrain=50`, at the surface, with no ice or availability limit:

| Slope | Current maximum, mm/day | Eq. (9), mm/day |
| ---: | ---: | ---: |
| 1° | 0.87275 | 0.01523 |
| 5° | 4.37443 | 0.38271 |
| 10° | 8.81635 | 1.55456 |

The current code also assigns `fff=0.5` to managed non-rice stands, versus 2 for natural/wetland/rice. The publication specifies a decay factor of 2 and increases agricultural `maxdrain`. At 2 m depth, changing `f` from 2 to 0.5 increases the exponential factor by `exp(3)`, approximately 20.1, independently of the maximum-rate change. [Schaphoff et al., section 2.2.2](https://gmd.copernicus.org/articles/19/7615/2026/).

These are parameterization discrepancies. Neither choice can be declared scientifically superior from this review alone; code and documentation must agree on the intended scheme before calibration.

### R9 — Perched-drainage dimensions and storage response need definition

Location: [lines 794–824](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:794).

`k_perch` is a thickness-weighted conductivity in mm/day. It is multiplied by a saturated thickness in mm and by `q_perch_max`, which is derived from `maxdrain` described in mm/day. Taken literally, the product has units `mm^3/day^2`, not a drainage rate. Even interpreting the numeric coefficient as dimensionless leaves an extra length factor.

The empirical coefficient must therefore contain an appropriate inverse-length normalization, with its units and calibration stated. This also needs clarification for the corresponding published perched-drainage expression; matching its algebra alone is insufficient. [Schaphoff et al., Eq. (10)](https://gmd.copernicus.org/articles/19/7615/2026/).

Line 824 divides a withdrawal by ice-adjusted porosity, whereas this branch withdraws only free water above field capacity. A saturated thickness change should be tied to the water released by the assumed drained profile. Using porosity assumes the full liquid-filled volume is emptied and generally gives a different response from specific yield.

The conductivity uses liquid plus ice in relative saturation, while ice impedance separately suppresses flow. That choice needs a phase-specific definition and availability limits; a nonzero conductivity estimate does not demonstrate that liquid water is available. The completion error R2 currently prevents the intended partial-withdrawal update from being used normally.

### R10 — Inundation and negative-water repairs are not a physical closure

Location: [lines 941–1017](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:941).

Rice forces `wtable=-200 mm`, and the routine limits negative depth to −500 mm. Neither assignment creates or removes a corresponding pond-water store. These depths can be useful prescribed indicators, but they should not be interpreted as conserved pond heights without a storage relation.

The later `runoff_neg` repairs first consume overflow and then water from arbitrary layers, including water held below field capacity. They can restore nonnegative stores and a total mass balance while moving water between locations without a defined hydraulic flux or matching table adjustment.

Correction direction: limit each proposed withdrawal by its actual donor before changing state. Keep any exceptional balance repair explicit. A geometric inundation indicator and a prognostic pond-water level need different interpretations.

### R11 — Floating-point timestep correction is incomplete

Location: [line 199](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:199), outside the requested starting block but directly relevant to its input water state.

The working copy now declares `Real dt_h`, but still evaluates:

```c
dt_h = 24/ts;
```

Both operands are integers, so division truncates before assignment. With five pulses the expression gives 4 hours rather than 4.8; with more than 24 pulses it gives zero. The needed expression is `24.0/ts`. The earlier `MAXITER` fallback also remains incompatible with an uncapped fixed-count loop, as documented in [BRANCH_ROUTINE_CHANGES.md](BRANCH_ROUTINE_CHANGES.md).

This affects the water state entering the calculation at line 525. Correct groundwater equations cannot compensate for incorrect upstream percolation time.

### R12 — Harvesting and tillage updates occur twice

Location: [lines 507–522](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:507) and [1141–1156](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:1141).

Both blocks store a fraction of surface runoff in the rainwater buffer. If its capacity does not bind and the configured fraction is `r`, the combined stored fraction is `r+(1-r)r = 2r-r^2`. For `r=0.5`, 75% is stored instead of 50%. Water can remain globally conserved despite this management error.

Both blocks also apply `df += f*(1-df)` using the same infiltration-derived `f`. Applying it twice gives an effective factor `2f-f^2`. This affects subsequent tillage-dependent hydraulic properties. Each process should have one defined update per event.

### R13 — Later water shifts have incomplete companion accounting

Location: [lines 705–751](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:705), [957–976](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:957) and [1032–1168](/p/projects/open/sibyll/LPJmL6_revision/src/soil/infil_perc.c:1032).

- Water returned from `outflux` into an upper layer does not mix its green/blue fraction with `stand->frac_g[l]`. The early bucket transfers do perform that mixing.
- The final overflow loop moves water to the next layer without updating `pperc`, its associated nitrate transfer, green/blue mixing or the `PERC` output.
- Water shifts after line 525 do not use the enthalpy-transfer helper used in the early percolation loop. The next daily thermal update handles untracked mass changes using local water enthalpy, so this is not necessarily an unhandled thermal mass change. It does, however, omit explicit donor-to-receiver advective heat transport for these later transfers.
- `lrunoff[l]` is reset inside every infiltration pulse at line 272. Its final nitrate use can omit runoff from earlier pulses, even though the scalar runoff accumulator retains that water.
- `rsub_top` is routed through returned runoff or `lateral_water`; it is absent from the `RUNOFF_LAT` accumulation at line 1167. Its reporting convention should be documented.

These mismatches can affect nitrate loss, irrigation-water attribution and heat redistribution even when water and nitrogen totals pass their balance checks.

## 4. Comparison with the publication

The following table compares the current implementation against the indicated equations. The equations are the reference; the assessment is this review's interpretation of the code. [Schaphoff et al. (2026), section 2.2](https://gmd.copernicus.org/articles/19/7615/2026/).

| Published equation or section | Code assessment |
| --- | --- |
| (5)–(7), infiltration | Recognizable implementation before line 525; timestep truncation remains. |
| 2.2.1, recharge location | Bucket flow continues through all six layers; coupling at the table is not explicit. |
| (8)–(9), drainage | Depth-decay form present; slope power and agricultural decay differ. |
| (10)–(12), perched flow and ice | General factors present; units, withdrawal response and stopping logic need correction or clarification. |
| (13)–(15), hydraulic exchange | Equilibrium-deviation head is used; layer averaging and gradient distance are inconsistent. |
| (16)–(17), organic hydraulic properties | Current pedotransfer includes the weighted `b` and `psi_sat` expressions. Mixed-layer integration undermines their later use. |
| (18)–(19), storage and table change | Specific-yield form present; R1 reverses the drainage response in one branch. |
| (20), aquifer | Below-soil storage and geometry respond to different recharge amounts. |
| 2.2.4, groundwater pool | Separate cell groundwater stores and recession exist downstream; routing needs to be distinguished from stand `wa`. |

The publication's Eq. (18) needs an explicit interpretation of the sign of `Delta z`; Eq. (20) needs an increment or time-derivative interpretation. Its 5000 L wording also requires an area basis: the code stores `wa` in mm. These are documentation issues distinct from R1. [Schaphoff et al., section 2.2.3](https://gmd.copernicus.org/articles/19/7615/2026/).

CLM4.5 provides a useful structural comparison, not a requirement to replace LPJmL's bucket scheme. Its equilibrium averages distinguish fully unsaturated, partially saturated and virtual layers. Its soil water solution supports the diagnosed table dynamics. Copying the specific-yield and recharge expressions alone does not establish equivalent coupling. [CLM4.5, sections 7.4.2.1 and 7.6](https://files.cesm.ucar.edu/models/clm/4.5/CLM45_Tech_Note.pdf#page=182).

## 5. Fit with the rest of the routine

### Current flow of information

```mermaid
flowchart TD
    A[Rain, melt, irrigation and lateral input] --> B[Litter absorption and infiltration pulses]
    B --> C[Downward bucket flow through six layers]
    C --> D[Bottom outflux]
    C --> E[Updated layer water contents]
    E --> F[Equilibrium head and Darcy diagnostic]
    D --> G[Water-table and aquifer update]
    F --> G
    G --> H[Perched or normal drainage]
    H --> I[Overflow and negative-water repairs]
    I --> J[Nitrate calculations and water outputs]
    J --> K[Cell groundwater or lateral runoff]
    G --> L[Daily and annual water-table statistics]
    L --> M[Annual wetland-area adjustment]
```

### What fits

- The `psi_sat` sign conversion to a negative matric head is consistent with the stored positive suction magnitude.
- The equilibrium-deviation Darcy sign gives the expected wet-versus-dry tendency when geometry and averages are correct.
- Converting `Ks` from hourly to daily units is appropriate for this once-per-call daily block. It should not automatically use the infiltration pulse duration unless the block is moved inside that loop.
- Reallocating excess field-capacity water to `w_fw` can conserve layer water.
- The normal deep-table drainage branch at lines 868–875 removes `wa` and increases table depth with the correct sign.
- Transfers to cell groundwater use `stand->frac`, and `dmass_gw` additionally uses cell area. These conversions are consistent with stand water depths versus cell storage.

### What does not yet fit

The early part of the routine conservatively passes a water quantity from one layer to the next, records percolation, mixes irrigation-water fractions and records enthalpy. The later groundwater block partly diagnoses geometry and partly edits physical stores, without consistently using those same transfers or accounting paths.

The transition between a table inside the soil and below it is especially important. The recharge branch uses `>3000 mm`; deep drainage uses `>=3000 mm`; virtual equilibrium averaging starts only below 13000 mm. Some distinctions are legitimate because the sixth layer is bedrock, but the state and boundary treatment need a single explicit definition. Also, `wa` starts at 6000 mm in `initsoil()`, above the later 5000 mm cap; the cap is applied conditionally rather than being an initialization invariant.

`hydrotopes()` converts positive-down mm to negative-below-surface metres. Its daily values feed annual wetland adjustment. Therefore a table-depth error can alter stand fractions later, even if the instantaneous water balance closes.

### Why the existing balance checks are insufficient

The final check compares changes in total stored water with inputs, returned runoff and cell-groundwater increments. That is necessary, but:

- A change in `wtable` alone leaves `soilwater()` unchanged.
- Removing the right amount from the wrong layer can conserve the total.
- Reversing the table-depth response to a real withdrawal can conserve water.
- Omitting nitrate transport leaves total nitrogen conserved in the soil.
- Applying harvesting twice can conserve water while changing management behavior.

A second check is needed for consistency among layer water contents, aquifer storage, pond storage if represented, and the diagnosed table depth.

## 6. Recommended correction sequence

1. **Fix the definite control and sign errors:** R1, R2, the incomplete floating-point division, duplicate updates and bookkeeping before `break`.
2. **Define the state and indices:** distinguish the layer above the table, its containing layer, bedrock and any virtual aquifer layer; specify the boundary at 3000 mm and treatment of ponding.
3. **Replace equilibrium averaging with one consistent helper:** use the piecewise integral above and parameters from the volume being averaged.
4. **Derive one compatible Darcy distance:** remove the denominator switch and demonstrate zero exchange for the chosen equilibrium profile.
5. **Define the groundwater coupling:** choose what is diagnostic and what is an actual transfer. Below the soil, storage and table movement must respond to the same accepted recharge and drainage. Inside the soil, do not add a diagnostic flux a second time.
6. **Make physical transfers explicit:** constrain each by donor water and receiver capacity; update water, tracers, nitrate, heat and outputs together.
7. **Resolve published parameter differences and perched-flow units**, then assess their numerical and scientific effects separately from the bug corrections.

Changing only the Darcy sign or specific-yield value would not resolve these findings.

## 7. Focused validation cases for subsequent implementation

These are proposed cases, not tests added or run during this review.

| Case | Required result |
| --- | --- |
| Constructed hydrostatic layer means | Darcy diagnostic is zero to tolerance for homogeneous parameters. |
| Adjacent layers with different organic fractions | Each layer integral uses its own parameters; no clipping caused by mixed endpoints. |
| Table immediately above and below each boundary | Equilibrium averages and physical fluxes have justified, continuous limits. |
| One millimetre drainage from `wa` | Storage decreases by 1 mm and positive-down depth increases. |
| Perched request smaller than first donor store | Stop after actual withdrawal; no jump to a deeper layer boundary. |
| Table in soil layer 5 | Its available free water is considered before drawing an unrelated store. |
| Upward physical exchange, if implemented | Donor loses exactly the amount received by the upper soil; no water is supplied by geometry alone. |
| Crossing 3000 mm | No duplicated or discarded recharge; storage and table definitions remain consistent. |
| Frozen and partially frozen profiles | No withdrawal beyond available liquid water; perched coefficient has defined units. |
| Five, seven and more than 24 infiltration pulses | Drainage durations sum to 24 hours. |
| Multiple stands and irrigation | Stand weighting, green/blue water, nitrate and groundwater changes agree. |
| Rainwater harvesting and tillage | One update per event, including capacity-limited cases. |

After these local checks, compare representative wetland, upland, irrigated and permafrost pixels. Pixel 2016 and pixel 57311 are useful equilibrium cases, but they cannot by themselves cover all groundwater and freezing branches.

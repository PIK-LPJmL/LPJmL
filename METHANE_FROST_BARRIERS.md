# Methane Frost Barriers

Integrated on `equilibrium-fixes` on 15 October 2026, following user approval.
The remaining reaction-gate removal, regression tests and this note are
committed together on top of `946efc3e8`.

## Complete Integration

The user confirmed retention of all discussed `littersom.c` and
`gasdiffusion.c` fixes in the current branch. Earlier fixes are already in
the branch history and are retained, not reapplied from experiment copies:

- The litter/SOM changes include the 8/1 reduction factors, corrected fast/slow
  C:N assignment, oxygen-consumption ordering, methane-to-carbon conversion
  in the effective decay rate, revised surface/incorporated-litter gates,
  separate woody-litter decay correction and thaw-dependent belowground
  litter distribution.
- Air/liquid diffusion includes Bunsen partitioning and tortuosity in the
  aqueous transport term (`eb7516886`), without multiplying gas storage
  capacity by tortuosity. Closed local interfaces retain zero flux.
- `daily_littersom.c` retains rollback of rejected-step output, oxidation and
  crop accounting. Experimental read-only observers are not production fixes
  and are not copied into active source.

The active `littersom.c` and `gasdiffusion.c` match the scientific source
used in the completed local-master three-pixel comparison. R6, wa handling
and groundwater coupling are outside this integration.

## Scope

The active `src/soil/littersom.c` removes exactly three conditions that
previously required `freeze_depth[l]<soildepth[l]`:

- Methane oxidation retains its water-table condition and CH4 threshold,
  temperature response, air-volume factor and O2/CH4 availability limits.
- Fast-SOM methanogenesis retains the outer temperature gate, temperature
  response, oxygen inhibition, substrate dependence and ice-fraction-dependent
  decomposition coefficient. The redundant conditional block is unwrapped.
- Belowground-litter methanogenesis retains `wtable<WTABTHRES`, temperature
  and oxygen controls, substrate dependence and the existing distribution
  based on mean maximum thaw depth.

No kinetic parameters, mass conversions, stoichiometry, heat terms, output
weighting or adaptive-timestep accounting were changed. Removing a binary
gate does not establish that the remaining rate law adequately represents
frozen-soil microbial activity or substrate accessibility.

## Diffusion

`lpjml_config.cjson`, `lpjml_config_WIEMIP.cjson` and
`lpjml_config_WIEMIP_auto.cjson` already explicitly set both
`frozen_oxygen_diffusion_guard` and `frozen_methane_diffusion_guard` to false.
These settings prevent a single frozen layer from disabling diffusion for
the whole column. No additional diffusion source/config edit was needed.

The legacy options remain available: omitted keys still default to true in
`fscanconfig.c`, and explicitly true keys still enable the old guards.
Thus this is not unconditional removal of the legacy options from all runs.
The independent `maxthaw_depth>0` diffusion-call condition remains unchanged.
Local liquid/air capacity, ice effects on air volume, diffusivity and zero
interface flux at a closed local connection also remain unchanged.

## Verification

Run from the repository root:

```bash
python3 tests/run_methane_freeze_gates.py
python3 tests/run_r7_drainage.py
module load intel/oneAPI/2024.0.0 udunits/2.2.28 json-c/0.17 netcdf-c
make -j4 LPJROOT="$PWD"
```

All passed. The reaction test links the complete production `littersom.c`
with real stock, water, root-distribution and temperature-response routines.
Only gas diffusion and error/coordinate reporting are isolated with test stubs.
It checks 180 reaction cases across all five root layers and three frozen
thickness fractions, both plain and with SAFE/CHECK_BALANCE/DEBUG_N/MICRO_HEATING.
It verifies retained temperature, O2, CH4 and water-table controls, oxygen
inhibition of production, C/N/water closure, oxidation output weighting and
the unchanged diffusion-call thaw gate. The previous HEAD correctly fails
the frost-invariance assertion. All 1011 existing R7 cases also passed.

The frost tests vary `freeze_depth` while holding the other stores and rate
inputs fixed to isolate the removed conditions. They are counterfactual
logic tests, not thermally reconstructed frozen profiles or validation of
frozen-soil physics. Actual diffusion transport is not tested by this new
reaction fixture. The configured incremental MPI/SAFE/FPE model build
completed without warnings; this is not a fresh whole-model CHECK_BALANCE run.

The subsequent [three-pixel local-master comparison](experiments/master_3pixel_20261015/REPORT.md)
completed six cold starts with 4500 spinup years plus 1850, identical common
parameters and configured flags without CHECK_BALANCE. Calendar, finite
values, stand weighting and component/native-output checks passed. An
independent accepted-step oxidation observer separates the master's native
rejected-trial overcount. This is a comparison of all branch changes, not
isolated frost attribution, equilibrium proof or strict balance validation.
The historical freeze and pore-diffusion experiments tested other isolated
variants; the older R7 runs retain the reaction gates. R6, percolation, wa,
cell groundwater and the pending pedotransfer CHECK_BALANCE correction remain
untouched by this barrier integration and comparison.

# Hydrology Review Status

## Rice pond storage and water-table management committed - 16 October 2026

This commit integrates the tested rice changes on `equilibrium-fixes`.
Rice water-table height now follows actual pond storage; a negative depth
means water above the soil surface. Irrigation fills the soil saturation
deficit plus a 200 mm pond target, crediting all existing pond water.
Daily surface drainage releases 10% of pond storage above 200 mm after
soil filling; a separate 500 mm bund limit spills any remaining excess.

Rice phenology latches `isdrainage` when maturity is expected within ten
days, using recent heat-unit increments and the season limit. This stops
rice irrigation and enables normal soil drainage. Non-rice retains normal
drainage. Pond water supplies soil deficits and unrestricted potential
surface evaporation; stand death routes the remaining pond to surface runoff.
Water/source/advected heat/N bookkeeping, balance inventories, total water
storage output, initialization, copying, mixing, printing and restart fields
are included. Old restarts without the new state must be regenerated.

Validation already completed: configured build; strict tropical pixel 17726
with potential irrigation, 500-year cold spinup and 1850–1879 comparison;
1001 sanitized excess-drainage cases and 10,201 irrigation-demand cases.
Earlier pond-state restart continuations reproduce the corresponding native
outputs byte for byte. The final source matches the tested drainage manifest.
Mean live-rice pond depth is 199.875 mm, maximum 263.064 mm; annual irrigation
is 281.667 mm, crop-season runoff 279.362 mm and field methane including
wetland fallow 29.109 g CH4/m2. Earlier drainage increases irrigation demand;
the rule does not empty the base pond before harvest. Frozen-pond physics
and a separate dissolved pond methane pool are outside this warm-pixel test.

[Local report](experiments/rice_pond_drain10_20261016/REPORT.md) and
[plots](experiments/rice_pond_drain10_20261016/plots/index.html) remain ignored,
as do all diagnostic observers. Active `infil_perc.c` SHA-256:
`fb9879c58efc9ae8d8a35399bf3457ab1b901df18d90ca9e3b5c89f5c35c87b9`. Earlier dated source anchors and integration notes are historical.

Experiment scripts, diagnostics, reports and plots are retained locally under
`experiments/` and excluded from new Git tracking. The recent WA_MAX and
R13 pulse-comparison artifact folders are untracked; model fixes and review
status remain committed on `equilibrium-fixes`.

## R13 part 3: POEM heat adaptation implemented and tested - 16 October 2026

Working `infil_perc.c` adapts the donor/receiver enthalpy handling in the
user-supplied `infil_perc_irr_POEM.c`. This commit separates
incoming runoff heat from resident-layer runoff heat, accounts supplied
enthalpy for melt/irrigation as well as precipitation, carries mixed heat
with pending bottom outflux into retained soil placements, and books later
soil-layer drainage/overflow heat at its donor. Internal downward correction
uses equal donor debit and receiver credit. Water/head laws and nitrate
routing are unchanged; subsequent heat feedback changes trajectories.

The upload has no aquifer/water-table redistribution section. Adaptation is
therefore explicit for defined soil-column donors. `wa`/cell groundwater
have no heat state and retain their existing external-boundary treatment;
wa overflow and roundoff mass corrections retain local thermal
reconciliation. No new aquifer temperature or public coupled-energy API is
introduced. This addresses R13 part 3 for the modeled soil-column transfers,
not the separate aquifer/cell coupling formulation.

The [matched report](experiments/r13_heat_poem_3pixel_20261016/REPORT.md)
and [83 PNG plots](experiments/r13_heat_poem_3pixel_20261016/plots/index.html)
compare a fresh current-branch baseline `d11a26415` against the heat candidate.
Both builds compile 850 units with CHECK_BALANCE/SAFE/FPE; all six matched
4500-year-spinup-plus-1850 runs pass with unchanged tolerances and
fail_on_balance=true. Every baseline globalflux reproduces the previous
pulse-accumulation candidate byte for byte. Source/config/binary hashes,
calendar, finite values and complete native monthly/annual outputs pass.
Fourteen focused checks pass with GCC 14.1.0 undefined/bounds sanitizers.
The main configured build passes. No model-wide energy-budget proof is claimed.

Annual MAXTHAW_DEPTH is now saved in both versions. It is the native
terrestrial stand-area mean of annual stand maxima in mm. Final-500 means
change 986.787→987.210 mm in 2016, 1008.004→1008.026 mm in 57311, and remain
13000 mm in tropical 17726 (the represented column limit). Full-run maximum
annual differences reach 95.474/129.925 mm during spinup. Final-500 GPP
changes are +0.04562%/+0.00183%/-0.02273%; gross CH4 changes are
+1.08977%/-0.02566%/-0.18556% for 2016/57311/17726. No equilibrium result is
claimed. Experiment artifacts remain local and ignored.

## R13 part 4 resolved: runoff accumulation across pulses - 16 October 2026

This commit removes only the per-pulse `lrunoff[l]=0.0` reset from `infil_perc.c`;
once-per-call root-layer initialization remains. This preserves all pulse
runoff for the later nitrate calculation. R13 part 4 is resolved.

The [matched three-pixel report](experiments/r13_runoff_pulses_3pixel_20261016/REPORT.md)
and [74 PNG plots](experiments/r13_runoff_pulses_3pixel_20261016/plots/index.html)
compare fresh baseline `c886522e3` with the one-line correction. Each build
compiled 850 units with CHECK_BALANCE/SAFE/FPE. All six 4500-year-spinup-plus-1850
cold starts pass with unchanged tolerances and fail_on_balance=true; source,
config, hashes, calendar and finite-value checks pass. Both permafrost
baseline globalflux files reproduce the previous WA_MAX test byte for byte.
The configured main build passes too. Neither comparison build has observers.

Final-500 nitrate export changes are +28.05% (2016), -0.79% (57311) and
+30.53% (17726); absolute changes are +9.84e-6, -3.10e-4 and +3.32e-5
g N/m2 cell/year. Cumulative nitrate export over the whole run increases in
all three pixels. Final-500 GPP changes are below 0.001%; tropical gross CH4
rises 2.33%. Larger transient differences appear in the full-run plots.
All plotted values use whole-cell area. No equilibrium result is claimed.
R13 parts 2-3 and aquifer attribution remain open.

## R13 part 5 resolved: lateral drainage output - 16 October 2026

User-approved output definition: `RUNOFF_LAT` includes `rsub_top` alongside
`runoff+runoff_neg`, weighted by `stand->frac`. The working output now
records `(runoff+runoff_neg+rsub_top)*stand->frac`, consistent with the
subsurface contribution already routed through returned runoff or
`lateral_water`. This changes reporting only; water routing and stores
are unchanged. Configured build passed; no full-model repeat was run.
R13 parts 2-3 and aquifer attribution remain open; part 4 is resolved above.

## Shared wa capacity resolved and retested - 16 October 2026

Committed at `041dad56b`: `WA_MAX=5000.0` mm in `include/soil.h` is used
for stand aquifer initialization and both overflow branches. This resolves
the initial 6000-versus-5000 mm inconsistency. The separate cell groundwater
stores retain their existing initialization; storage/head questions under
R6 remain open.

The [fresh permafrost repeat](experiments/wa_max_permafrost_20261016/REPORT.md)
tests that exact scientific commit. Both pixels 2016/57311 pass all 4501
annual records with unchanged CHECK_BALANCE/SAFE/FPE thresholds and
fail_on_balance=true. First-call wa is 5000 mm; final overflow entries and
routed amounts are exactly zero in both runs. The main configured build
also passes. Changing the initial inventory changes trajectories: final-500
gross methane emissions decrease 5.22%/4.87%; this is not an equilibrium
result. Diagnostics remain isolated. The previous overflow observation
below describes the pre-cap-initialization source and is historical.

## R13 part 2 overflow observation - 16 October 2026

The [isolated three-pixel observer test](experiments/r13_overflow_3pixel_20261016/REPORT.md)
uses committed source `293092675` and unchanged CHECK_BALANCE/SAFE/FPE
thresholds. All three 4500-year-spinup-plus-1850 runs pass. Final overflow
branch entries are 613, 310 and 344226 for pixels 2016, 57311 and 17726.
Neither frozen pixel transfers water between layers; each has one event
above 1e-7 mm, routed from layer 4 to runoff_out. Tropical transfers are
roundoff only (maximum 1.4211e-13 stand mm). No physically significant
between-layer overflow is demonstrated in these configurations. Event dates
were not recorded. This observation does not resolve broader R13 companion
accounting. Active scientific source is unchanged; diagnostics are isolated.

## R13 part 1 resolved: known-source outflux redistribution - 16 October 2026

This commit resolves the user-approved direct outflux-to-soil mixing issue.
The source now accumulates green water in bottom outflux across pulses
and carries its mixed fraction into both soil-placement branches. Each
receiver mixes only the amount retained after capacity limits; the pending
outflux keeps the same source fraction. Retained blue water is subtracted
from the early return-flow counter. Existing drip/rice excess remains blue
under that branch's current convention. Water amounts and head updates are
unchanged.

Aquifer (`wa`) composition and overflow attribution remain open alongside
R6; no persistent tracer or restart change is included. R13 parts 2-4 remain
open; part 5 was subsequently resolved above. This is a partial implementation, not a resolution of all R13 issues.

Validation: configured build passed. A temporary source-extraction harness
passed 2000 receiving-layer cases plus mixed donor pulses and sequential
capacity-limited receivers with GCC 14.1.0 undefined-behavior/bounds
sanitizers. Hydraulic states and pending outflow matched the pre-change
blocks exactly. No full-model trajectory or strict balance run was performed.

## R12 resolved - 16 October 2026

User-approved correction: remove the final duplicate rainwater-harvesting
and tillage-consolidation blocks from `infil_perc()`. The earlier blocks
remain unchanged, so each process is applied once per call. No tests or
build were run for this change, as requested. Earlier experiment results
below predate this correction.


## Resolved-item commit - 16 October 2026

W0 is committed at `24ae7e214`; R9/R11 are committed at `be42f5bad`.
This commit records the user-approved rice subsurface-drainage exclusion.
R1-R5/R7 and methane fixes remain committed; R8 requires no code change.
R6/L1-L6, the broader R10 repair question and R13 remain open.
R12 was subsequently resolved as recorded above.
The later R10 observer experiment below covers the combined R9/R11 source
under strict balance checks, but contains no rice calls and no matched
observer-off repeat. Older statements that no combined run exists describe
the earlier R9/R11 integration stage only.

Validation repeated for this commit: all 11 R11 cases and all 1011 R7
cases pass. The prior configured build and eight rice branch-selection
checks passed; a full-model rice test remains outstanding.

## R10 runoff_neg observation - 15 October 2026

The [isolated observer test](experiments/r10_runoff_neg_20261015/REPORT.md)
repeated all three pixels for 4500 spinup years plus 1850 with current
R9/R11, committed W0 and the working rice exclusion. All three passed
CHECK_BALANCE/SAFE/FPE with unchanged thresholds. Across 6,204,635 infil_perc
calls, no negative-water origin, repair or residual exceeded epsilon=1e-7.
Frozen pixels 2016/57311 exhibited only roundoff-scale repairs (largest
1.1730756333e-13 mm); tropical 17726 had none. Ordinary initialization overflow
was observed separately and is not a deficit-repair failure.

The repair concern is not demonstrated at a physically significant magnitude
in these tests. No repair logic was changed. Other climates, land uses and
initial states are not ruled out. These natural-vegetation runs contain no
rice calls. Diagnostics exist only in the isolated build; removing observer
lines reconstructs the scientific source. No observer-off matched repeat was
performed. Three PNG counter plots and raw event tables accompany the report.

## Rice drainage decision - 15 October 2026

The user confirmed that rice should have no subsurface drainage. Working
`infil_perc.c` now excludes rice from both perched and normal subsurface
drainage; the prescribed `wtable=-200` remains. Vertical percolation and
surface/overflow routing are unchanged. The configured build and eight
production-predicate branch-selection cases passed; no rice full-model run
has been performed. This change is included in this commit. The separate R10
`runoff_neg` donor/repair question remains open.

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
R6/L1-L6, R10 and R13 remain separate review items; R12 is now resolved above. Earlier status
statements below retain their dated baseline; use this update and the
[current review index](HYDROLOGY_REVIEW_STATUS.md) for integration status.

Updated: 15 October 2026. Source baseline: `24ae7e214` plus the accompanying
R9/R11 integration. Older reports retain their original source and results.

## Resume Here

1. W0 is integrated at `24ae7e214`: the initial pedotransfer inventory includes
   wa. Its exact source passed the three-pixel strict test; wa policy is unchanged.
2. Define the R6 receiving domains, storage budget and head update together
   with L1-L3 below. Preserve the existing percolation law and selected
   frozen-at-bottom geometry; unused pore capacity is not accepted recharge.
3. Resolve pressure sampling and boundary/yield consistency (L4-L6), without
   a global replacement of `lwt` by `lc`.
4. Resume R10, R12 and R13 using the source anchors below. R9/R11 are resolved;
   their changes are separate from the unimplemented R6 proposal.

For each item: record the assumption, actual donors/receivers, units, a minimal
counterexample, proposed change and focused tests before a matched model run.
Keep each scientific change separately attributable. A balance pass is not
approval of a physical formulation or proof of equilibrium.

## Integrated Baseline

| Item | Current state | Evidence / limits |
| --- | --- | --- |
| R1 | Aquifer withdrawal increases positive-down water-table depth. | Present in committed source; see the original finding for its historical diagnosis. |
| R2 | Perched drainage stops at satisfied demand and records its last nitrate driver before stopping. | Retained in `d0c6ff3aa`; this does not resolve R9 geometry/units. |
| R3 | Layer-local equilibrium integral uses actual layer bounds and retention parameters, including the b=1 limit. | `d0c6ff3aa`; 216 numerical-integration checks and matched model comparison. |
| R4 | Containing-layer properties and directional water-table traversal. | `946efc3e8`; L1-L6 are remaining assumptions, not an instruction to revert R4. |
| R5 | Geometric shallow branch and midpoint Darcy distance. | `5b023ba7f`; sampling and boundary continuity remain under L4-L5. |
| R7 | Normal drainage includes root layer 4, excludes rock, and records the final nitrate driver. | `b7b95fef2`; 1011 focused cases and the matched R7/R5 comparison. |
| Methane | Earlier litter/SOM, gas-diffusion and rejected-step accounting fixes retained; three reaction frost gates removed. | Remaining gate removal/tests committed at `e249e1166`; [integration note](METHANE_FROST_BARRIERS.md). |

R8 is resolved by the user decision on 15 October 2026: retain the code;
the drainage description in the paper is incorrect (details below).
R9 is resolved for this review: the rate coefficient is implemented in active
source and the user accepts the existing porosity-based head update.
Frozen-domain questions remain under L1-L3. R6, R10 and R13 remain open; R12 is resolved above. There is no blanket
claim that all hydrological errors are fixed.


R9 resolution, 15 October 2026 (user-approved): active perched drainage
now uses `1e-8 mm^-1 * (maxdrain/50.0)` with the existing linear-tangent slope
factor and floor. This converts the CLM `1e-5 m^-1` coefficient to LPJmL mm
units; natural/wetland/rice use factor 1 and other managed stands factor 2. This is a CLM-coefficient adaptation, not the full CLM scheme
(CLM uses sine). Normal drainage and head/storage updates are unchanged.
The user accepts the existing porosity-based head update, layer-boundary
assignment and residual bookkeeping; no yield replacement is requested.
Frozen-domain geometry remains under L1-L3. Earlier model-run
reports and the `728ba523...` source hash describe the pre-change baseline.
The fresh [R9 three-pixel CHECK_BALANCE test](experiments/r9_check_balance_3pixel_20261015/REPORT.md)
is complete: active source passes 2016/57311 (4501 annual records each), while
17726 reproduces the known missing-wa pedotransfer check failure after 1005
records. An isolated repeat with only the check-inventory correction passes
all three complete runs with unchanged thresholds and fail_on_balance=true.
All six native globalflux files reproduce the matching previous strict runs
byte-for-byte (including the failed run's partial output); all 180 compared
final-500 means are unchanged. Both fresh builds compiled 850 units with
CHECK_BALANCE/SAFE/FPE. Source/config, calendar and finite-value checks passed.
This is limited regression evidence, not full perched/frozen/managed coverage
or an equilibrium result. The active pedotransfer check remains unchanged.
[The PNG gallery](experiments/r9_check_balance_3pixel_20261015/plots/index.html)
contains 55 figures: all native annual series, final-500 views, explicit
differences and six-run completion. All plotted baseline/R9 series coincide.
No daily water-table or layer-water diagnostics were saved in this strict test.
This evidence predates R11; it is not a test of the newly combined source.

## W0: Check Inventory

Current anchor: [pedotransfer.c:55](src/soil/pedotransfer.c:55), the abswmm
branch of `w_before`; compare [soilwater.c:27](src/soil/soilwater.c:27).
Before W0, the initial inventory omitted wa. Both inventories now include wa.

The [current strict test](experiments/current_check_balance_3pixel_20261015/REPORT.md)
passes unmodified pixels 2016/57311, but 17726 aborts after 1005 annual
records with 4999.9996564611 mm discrepancy. The
[isolated check-only patch](experiments/current_check_balance_3pixel_20261015/pedotransfer_check_wa.patch)
allows all three complete 4501-record runs to pass with unchanged thresholds
and fail_on_balance=true. Non-CHECK_BALANCE preprocessing is byte-identical;
frozen outputs are identical between strict stages.

Integrated at `24ae7e214`, with only pedotransfer.c in the commit. No physical
wa amount, 5000 mm cap,
water flux, initialization or groundwater exchange is fixed by it.

## R6: Storage and Head

Current anchors in [infil_perc.c](src/soil/infil_perc.c):
`qcharge_tot1=outflux` at 597, diagnostic Darcy term at 629/631,
`qcharge_tot+=qcharge_tot1` at 643, deep wa credit at 647,
and later cell-groundwater recharge at 1186. The code is unchanged by this review.

Questions to settle:

- Which actual incoming water reaches a connected saturated domain after
  permitted matrix retention, and which water stays in a donor at a barrier?
- Which store receives each amount, and which net accepted amount drives head?
  Do not label the Darcy and bucket terms duplicates without defining boundaries.
- How are matrix `w`, free `w_fw`, regional/perched head, wa and cell
  groundwater related without crediting the same water twice?
- What physical condition permits lateral export, groundwater recharge or
  surface overflow? A surface trial head alone does not prove saturated pores.
- How are subsequent drainage, evapotranspiration, heat, nitrate and green/blue
  water kept consistent with the accepted storage and head?

Decisions already retained: use the existing HC/TT/perc law and receiver
correction; any barrier interception precedes donor subtraction. Blocked
attempts stay in the donor and are not new pending inflow. Include the upper
thawed part under the selected basal-frozen-slab assumption. Keep wa and the
cell stores separate until their exchange/head relation is agreed. Keep the
logic inline except `findwtlayer`, `findcontainingwtlayer` and equilibrium-layer
calculation. Unrestricted pore filling and an extra independent Darcy water
transfer were rejected/withdrawn.

Latest discussion direction, not an approved implementation: retain the
existing analytical specific-yield update, driven by net accepted connected
recharge minus drainage, with bounded layer/domain transitions. A whole-column
bisection is not a prerequisite. This direction has no complete C implementation
or production test. The [longer proposal](R6_PERCOLATION_PROPOSAL.md) also retains
earlier sharp-interface derivations as design alternatives, not settled choices.

The [matrix/profile full C draft](experiments/infil_r6_profile_review_20261013/README.md)
still contains the older bisection and rejects frozen states; it is not a
drop-in patch. Its dry-upper-layer/surface-head inconsistency is unresolved.
The [frozen geometry block](experiments/infil_r6_frozen_geometry_20261014/README.md)
is separately tested geometry/capacity only, with no percolation gate or head
closure. Its all-liquid-above/all-ice-below allocation is an additional assumption.

Required tests: zero/limited/excess incoming water; matrix and free-water limits;
actual storage supporting head; exact boundaries in both directions; partial
freezing/perched water; 3000 mm crossing; initial wa=6000; later extraction;
NO3, heat and green/blue companions. Earlier rejected R6 runs validate none of
these new closures.

## Layer Index Questions

Zero-based root indices: 0-4; rock: 5. Bounds: 200, 500, 1000, 2000, 3000,
13000 mm. Midpoints: 100, 350, 750, 1500, 2500, 8000 mm.
`lwt=findwtlayer` is the last whole above-table layer, with a shallow-layer
exception. `lc=findcontainingwtlayer` selects the containing interval; an
exact boundary selects the lower interval. Beyond the explicit column, the
clamped rock index is only a parameter proxy.

| ID | Current source anchor | Open decision and minimal test |
| --- | --- | --- |
| L1 | Recharge traversal, `if(l>=icet)` at [696](src/soil/infil_perc.c:696) and [733](src/soil/infil_perc.c:733). | A partly frozen containing layer is treated as wholly blocked. Test head=1500, lc=icet=3, frozen thickness=100, assumed front=1900: the table lies in the upper thawed interval. Define accessible intervals before changing the gate. |
| L2 | Perched conductivity/donors starting at lwt, [829](src/soil/infil_perc.c:829). | Define a separate perched domain/head if needed and partial saturated thickness. At head=1500, lwt=2 is the whole 500-1000 mm layer above the table; do not count it automatically as a saturated donor. |
| L3 | Normal `icesum`, `depthsum`, `active_wa` loop, [882](src/soil/infil_perc.c:882). | Decide which whole/partial intervals actually supply mobile water; test partly saturated and disconnected domains rather than replacing all lwt occurrences. |
| L4 | Pressure sample `s_node`, `vol_eq`, `smp`, `wh`, [605](src/soil/infil_perc.c:605). | At head=1700, containing midpoint 1500 is above the table, but lwt=2 samples midpoint 750. Define the pressure datum and consistent actual/equilibrium sample. |
| L5 | R5 denominators, [629](src/soil/infil_perc.c:629). | At the 200 mm boundary the distance changes from about 201 to 100 mm. Test both one-sided limits and their sampled pressures; a geometric index fix alone is insufficient. |
| L6 | Deep normal yield at [897](src/soil/infil_perc.c:897), versus recharge/continuation using rock parameters. | Normal drainage uses index 4; other head transitions use index 5. Define a common storage/head law and test crossing 3000 mm in both directions. Review compound `l<lwt` runoff predicates with all OR terms, not in isolation. |

The early lwt-based ice factor is overwritten before effective Darcy use;
it is not independently an effective-flux bug. Preserve the committed R7 loop
`for(l=lc;l<BOTTOMLAYER;l++)` and its bookkeeping before `break`.

## Remaining R8-R13 Reviews

These are current code anchors, not revalidated publication claims. The
[original review](INFIL_PERC_WATER_TABLE_REVIEW.md#3-original-detailed-findings)
contains the historical reasoning. Recheck any publication comparison before
deciding which scientific formulation to adopt.

| Item | Current code / question | Next check |
| --- | --- | --- |
| R8 — resolved | [infil_perc.c:819](src/soil/infil_perc.c:819), 869 and 890: slope floor/linear tangent and managed `fff=0.5`. | User decision, 15 October 2026: retain the existing code. The paper incorrectly describes these choices; this is a paper-description correction, with no model change. R9 remains separate. |
| R9 — resolved | [infil_perc.c:819](src/soil/infil_perc.c:819), [838](src/soil/infil_perc.c:838), [852](src/soil/infil_perc.c:852) and [856](src/soil/infil_perc.c:856): perched rate and head response. | CLM spatial coefficient converted to mm units, scaled by maxdrain/50.0; original slope factor retained. User accepts the existing porosity-based head response and layer-boundary update. Strict three-pixel test complete: active 2/3 pass (known missing-wa check); isolated check-corrected 3/3 pass. Native globalflux unchanged from prior strict runs. Frozen-domain geometry remains under L1-L3. |
| R10 — partly resolved | Rice pond/head and drainage gates in `src/soil/infil_perc.c`; later `runoff_neg` repairs. | Rice now uses actual pond storage and normal drainage enabled by pre-harvest phenology; the strict warm-rice full-model test passes (see committed rice section above). Earlier three-pixel observer deficit repairs were roundoff only (maximum 1.1731e-13 mm), absent in tropical 17726. Broader configurations remain untested. |
| R11 — resolved | [infil_perc.c:237](src/soil/infil_perc.c:237), `dt_h=24.0/ts`, and [423](src/soil/infil_perc.c:423), MAXITER fallback with break. | User-approved implementation: preserve fractional hours and stop pulses after exporting remaining infiltration. Eleven focused source-extraction cases pass, plain and sanitized; pre-fix source fails both regressions. Configured build passes. The later three-pixel R10 observer run includes R11 and passes strict checks; no matched observer-off repeat was performed. |
| R12 — resolved | [infil_perc.c:546](src/soil/infil_perc.c:546): retained rainwater-buffer and tillage updates. | User decision, 16 October 2026: remove the final duplicate blocks; retain the first application of each process. Tests and build omitted at user request. |
| R13 — parts 1, 3, 4 and 5 resolved for their stated scope | Known-source mixing and soil-column heat transport in `infil_perc.c`; see the latest POEM heat section above. | Part 3 passes six matched strict runs, 14 focused checks and the configured build; maximum thaw depth is included in the local comparison. Part 2 is accepted as negligible for the tested configurations. Aquifer attribution/coupling remains active with R6. |

## Evidence and Worktree

- [R9 strict test](experiments/r9_check_balance_3pixel_20261015/REPORT.md):
  active 2/3 pass; isolated check-only correction 3/3 pass. All matching prior
  strict native outputs reproduced byte-for-byte. No equilibrium assessment.
- [Pre-R9 strict test](experiments/current_check_balance_3pixel_20261015/REPORT.md):
  unmodified 2/3 pass; isolated check-only correction 3/3 pass. Not an active 3/3 pass.
- [Current branch versus local master](experiments/master_3pixel_20261015/REPORT.md):
  six completed runs without CHECK_BALANCE; whole-branch comparison, not frost-only attribution.
- [R7 versus R5](experiments/infil_r7_3pixel_20261013/REPORT.md): historical matched
  strict pair with identical check correction and retained reaction frost gates.
- [Frozen geometry tests](experiments/infil_r6_frozen_geometry_20261014/README.md):
  isolated assumptions/geometry, not an implemented R6 routine.

Pre-rice infil_perc SHA-256 (historical):
`ee61342f49c97a6a7e91b4840de497425418f0f0fec42678466190f779a79f8d`.
R9/R11 source and focused regression are committed at `be42f5bad`.
The rice exclusion is committed at `ce359740c`, R12 at `14713761a`.
This commit resolves direct outflux mixing under R13 part 1. Other
documentation and experiment artifacts may remain
local/uncommitted. No push has been performed. Preserve outputs, failed
attempts, logs, restarts and PNGs; do not recreate deleted PDFs or run configure.

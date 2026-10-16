# Shared WA_MAX: permafrost overflow repeat

16 October 2026. Scientific source commit: `041dad56bc064bc84e9b6135f1be81cd5dcf058e`.

## Change

WA_MAX=5000.0 mm is defined in include/soil.h and used by initsoil and both aquifer-overflow branches. Stand aquifer initialization now starts at its runtime capacity rather than 6000 mm. The separate cell groundwater stores and their initialization remain unchanged. This changes initial water inventory by -1000 stand mm, rather than exporting that water after initialization. Existing restart inventories are not rewritten.

## Test protocol

Fresh isolated observer build, 850 compilation units with CHECK_BALANCE/SAFE/FPE, fail_on_balance=true, unchanged tolerances. Pixels 2016 and 57311 each run 4500 spinup years plus 1850 (-2650 through 1850). Numerical configurations, forcing and seeds match the previous three-pixel overflow experiment. All 4501 annual records per pixel are checked for calendar and finite values. The observer records wa at the first infil_perc call, overflow branch entries, excess before deficit repair and actual transfer afterwards.

All other scientific files match the recorded commit. Removing observer lines reconstructs active infil_perc token for token. No observer-off matched trajectory repeat is included. These are natural-vegetation cold starts, not restart migration, rice or a global test.

## Results

Both runs pass all strict checks. First-call wa is exactly 5000 mm in both pixels. Neither run has an overflow event above epsilon=1e-7 mm, and neither transfers water between layers through the final correction.

| Pixel | Initial wa (mm) | Before entries | After entries | Events > 1e-7 mm, before → after | To runoff_out before (cell mm) | To runoff_out after (cell mm) | Maximum after transfer (stand mm) |
| ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| 2016 | 5000 | 613 | 0 | 1 → 0 | 945.550922961 | 0 | 0 |
| 57311 | 5000 | 310 | 0 | 1 → 0 | 947.287572264 | 0 | 0 |

Entries include roundoff-scale excesses. Amounts are sums over all 4501 years, weighted by stand fraction for cell mm. The correction contribution to runoff_out is groundwater recharge, not immediate cell discharge. Before results come from the previous preserved overflow experiment at scientific commit 293092675.

The initial large excess is eliminated. This does not disable the correction: subsequent physical aquifer overflow can still be routed when wa exceeds WA_MAX. Balance passes verify the changed cold starts; they do not establish equilibrium or a complete storage/head closure. The initial water table convention remains unchanged.

## Native output comparison

The initial water inventory changes, so byte-identical trajectories are not required. The companion comparison.json contains byte identity and final-500 means for every native annual variable; units are those of globalflux.csv.

Final-500 mean changes relative to the previous cold starts:

| Pixel | GPP | Transpiration | Fast soil C | Slow soil C | Gross CH4 emissions |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 2016 | -0.005258% | +0.026731% | -0.246986% | -0.248226% | -5.220800% |
| 57311 | +0.035011% | +0.046114% | -0.456112% | -0.447102% | -4.866875% |

These are whole-trajectory responses to changed initialization, not evidence of equilibrium.

## Artifacts

- [Summary](summary.json), [per-layer counters](events.csv), [before/after comparison](comparison.json).
- [Manifest](manifest.json), [source verification](source_verification.json), [build status](observer_current_build_status.json).
- [Observer patch](observer.patch), [observer helper](observer.h); complete logs, native annual outputs and configurations are preserved under runs/observer_current/pixel*/.
- Reproduce in a fresh directory with prepare.py, build.py observer_current, run.py observer_current and report.py, using the documented Intel/NetCDF/udunits/json-c modules.

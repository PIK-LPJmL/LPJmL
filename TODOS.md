# TODO Review

Generated from:

```sh
rg -n "TODO|FIXME|XXX|todo|fixme" .
```

This file documents TODO-style markers currently present in the codebase. The
focus is on whether a marker looks actionable, whether it can affect model
results, and whether it is relevant to the current WIEMIP irrigation/withdrawal
review.

## Priority For Current Irrigation Review

| Priority | Location | Assessment |
| --- | --- | --- |
| High | `src/landuse/distribute_water.c:81` | Non-IMAGE potential-irrigation branch writes `WD_UNSUST` as `frac_unsustainable * gir` without dividing by `cell->coord.area`. The IMAGE branch and `balance.awd_unsustainable` both divide by area. This likely affects gridded `WD_UNSUST` units, but not `globalflux wd`. |
| Medium | `src/image/receive_image_luc.c:213` | IMAGE/coupled water consumption path has an explicit unit-conversion TODO before multiplying by 1000. Relevant only for IMAGE/coupled runs using that socket input path. |
| Medium | `src/landuse/landuse.c:680` | Rice irrigation system is forced to `SURF` when reading 64-band irrigated crop fractions. This is a configurability/scientific-assumption issue, not an annual accumulator issue. |
| Low | `src/soil/waterbalance.c:192` | Soil evaporation is removed layer-wise using an evaporation-depth-weighted `evap_ratio`. The logic looks like proportional extraction over the evaporation depth, but the TODO should either be validated with a targeted water-balance test or replaced with an explanatory comment. |
| Low | `src/lpj/gp_sum.c:65` | Leaf-on conductance accumulator adds `gp` without phenology weighting while `gp_stand` uses `gp * pft->phen`. Needs domain review; likely more relevant to coupled atmosphere behavior than the current withdrawal output. |

## Hydrology And Soil TODOs

| Location | Marker | Notes |
| --- | --- | --- |
| `src/soil/waterbalance.c:192` | Evaporation ratio over `soildepth_evap` | See priority section above. |
| `src/soil/infil_perc.c:726` | `layerbound2` water-table branch | Local water-table recharge/deepening logic asks whether the branch is necessary. Needs regression tests before changing. |
| `src/soil/snow.c:66` | Snow/soil composite temperature below snow | Scientific-process improvement. |
| `src/soil/snow.c:67` | Snow density in `dt` and `dT` | Scientific-process improvement. |
| `src/soil/snow.c:71` | Bring snow temperature to zero before melting | Scientific-process improvement. |
| `src/soil/update_wetland.c:286` | PFT lookup while expanding wetland | Unclear marker on wetland/natural stand mixing path. |
| `src/soil/update_wetland.c:343` | Shrinking non-existent wetland debug message | Commented debug warning marker. |
| `src/soil/update_wetland.c:360` | PFT lookup while shrinking wetland | Unclear marker on wetland/natural stand mixing path. |
| `src/soil/littersom.c:308` | Nitrogen limitation of decomposition | Scientific-process TODO in methane decomposition path. |
| `src/soil/littersom_nomethane.c:126` | Nitrogen limitation of decomposition | Same scientific-process TODO in non-methane decomposition path. |
| `src/grass/npp_grass.c:55` | Oxygen limitation penalty for root respiration | Scientific-process TODO for methane/O2 behavior and flood-tolerant grasses. |

## Land-Use And Irrigation TODOs

| Location | Marker | Notes |
| --- | --- | --- |
| `src/landuse/distribute_water.c:81` | `WD_UNSUST` area scaling | Likely output-unit bug for non-IMAGE potential irrigation. |
| `src/landuse/landuse.c:680` | Rice irrigation system flag | Rice is forced to surface irrigation; should become configurable if different rice systems need to be represented. |
| `src/landuse/landusechange.c:136` | `!timberharvest` condition unclear | Needs ownership/domain review before changing because it controls setaside behavior during land-use change. |
| `src/landuse/setaside.c:545` | Establishment fluxes need stand fraction | Only inside `CHECK_BALANCE`; affects diagnostics/balance checking rather than normal outputs. |
| `src/grass/mix_veg_grass.c:36` | Potential removal of root/leaf carbon/nitrogen turnover fields | Cleanup/model-structure note. |

## Carbon, Nitrogen, And Establishment TODOs

| Location | Marker | Notes |
| --- | --- | --- |
| `src/lpj/daily_natural.c:286` | Hardcoded `year == 911` under `DAILY_ESTABLISHMENT` | Replace with a named configuration/state value if `DAILY_ESTABLISHMENT` is used. |
| `src/tree/turnover_tree.c:106` | Removed methane-version competition code | Inactive `#if 0` block; no runtime effect. |
| `src/tree/turnover_tree.c:110` | Nitrogen handling in inactive block | Inactive `#if 0` block; no runtime effect. |
| `src/climate/getco2.c:25` | Clamp years before `-128000` | Boundary-condition TODO for very old paleo years. |

## Coupled/POEM TODOs

Most TODOs are concentrated in `src/lpj_poem.c`. These are mainly coupling,
domain-decomposition, FMS interface, and runoff-mapping work items. They do not
appear relevant to the standalone WIEMIP restart run unless the POEM/FMS coupled
path is active.

| Location | Marker | Notes |
| --- | --- | --- |
| `src/lpj_poem.c:88` | Domain-decomposition mapping | Coupled-model infrastructure. |
| `src/lpj_poem.c:103` | Monthly reset of `XXX_yesterday` values | Coupled daily/monthly state handling. |
| `src/lpj_poem.c:155` | Fortran `char *` parameter types | FMS interface cleanup. |
| `src/lpj_poem.c:208` | LPJ-specific options | Coupled-model configuration placeholder. |
| `src/lpj_poem.c:334` | Fill remaining entries | Coupled-model initialization placeholder. |
| `src/lpj_poem.c:344` | Check entry | Unclear coupled-model review marker. |
| `src/lpj_poem.c:393` | Use F90 parameters instead of `argv` | Coupled-model configuration cleanup. |
| `src/lpj_poem.c:435` | Set date from FMS into LPJ config | Coupled calendar/date handling. |
| `src/lpj_poem.c:464` | Pass FMS domain bounding box to MPI partitioning | Coupled domain decomposition. |
| `src/lpj_poem.c:468` | Exchange between LPJ and FMS decomposed domains | Coupled domain exchange infrastructure. |
| `src/lpj_poem.c:574` | Parallel testing | Coupled run parallelization validation. |
| `src/lpj_poem.c:844` | Production value placeholder | Coupled production setup note. |
| `src/lpj_poem.c:895` | Runoff path extension to ocean cells | Coupled runoff routing. |
| `src/lpj_poem.c:899` | Domain-decomposed runoff limitation | Coupled domain decomposition risk. |
| `src/lpj_poem.c:960` | Connected ocean-cell outlet selection | Coupled runoff mapping. |
| `src/lpj_poem.c:963` | New runoff map code | Coupled runoff mapping. |
| `src/lpj_poem.c:1124` | Liquid/frozen precipitation from FMS | Coupled forcing interface. |
| `src/lpj_poem.c:1140` | Foliar protective cover | Coupled exchange placeholder. |
| `src/lpj_poem.c:1141` | LAI | Coupled exchange placeholder. |
| `src/lpj_poem.c:1158` | Match goodnight criteria with `lpj_driver.F90` | Coupled time-stepping consistency. |
| `src/lpj_poem.c:1169` | Daily updates called once per day | Coupled time-stepping design note. |
| `src/lpj_poem.c:1456` | Use newer albedo parameterization | Coupled radiation/albedo process update. |

## Roughness And Benchmark TODOs

| Location | Marker | Notes |
| --- | --- | --- |
| `src/lpj/roughnesslength.c:17` | Lake fraction | Coupled/surface-parameterization improvement. |
| `src/lpj/roughnesslength.c:40` | Fill real roughness values | Scientific-parameterization TODO. |
| `src/lpj/roughnesslength.c:101` | Roughness as function of tree height | Commented alternative implementation. |
| `benchmark/benchmark_utils.R:32` | Methane benchmark outputs | Benchmark metadata update once methane outputs are finalized. |

## Non-Actionable Match

| Location | Reason |
| --- | --- |
| `STYLESHEET.md:37` | This is an example function name, `morethingstodo()`, not a code TODO. |

## Suggested Next Steps

1. Fix `src/landuse/distribute_water.c:81` if `WD_UNSUST` output is used in this work.
2. Convert `src/soil/waterbalance.c:192` into either a short explanatory comment or a small targeted water-balance test.
3. Leave `src/lpj_poem.c` TODOs out of the WIEMIP branch scope unless coupled POEM/FMS runs are part of the target.

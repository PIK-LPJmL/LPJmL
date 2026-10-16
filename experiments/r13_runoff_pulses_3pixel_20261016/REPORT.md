# R13 pulse-runoff accumulation: three-pixel impact

16 October 2026. Baseline: `c886522e3ad0686e4580d67d51e950ea429c50b8`; candidate removes only the per-pulse `lrunoff[l]=0.0` reset. Once-per-call initialization remains. Neither build includes diagnostic observers or R6 changes. Shared WA_MAX and the corrected RUNOFF_LAT definition are included in both.

## Validation

Two fresh builds, each 850 compilation units with CHECK_BALANCE/SAFE/FPE and identical flags. Six matched natural-vegetation cold starts, pixels 2016/57311/17726, 4500 spinup years plus 1850 (-2650..1850). Seeds, climate, parameters, numerical settings and added native outputs match within each pair. fail_on_balance=true and tolerances are unchanged. All runs pass with 4501 finite annual records and complete monthly output. Scientific source identity and config/binary hashes are checked. Fresh permafrost baseline globalflux reproduces the preceding WA_MAX strict runs byte for byte.

## Final 500-year means

Window: 1351-1850. All values use whole-cell area. Relative changes use the absolute baseline mean as denominator; near-zero means need absolute differences. These are trajectory responses, not an equilibrium assessment.

| Pixel | Variable | Unit | Baseline | Cumulative runoff | Difference | Change (%) |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 2016 | GPP | g C/m2 cell/year | 847.858367 | 847.854184 | -0.00418278997 | -0.000493 |
| 2016 | NPP | g C/m2 cell/year | 452.14752 | 452.145198 | -0.00232173106 | -0.000513 |
| 2016 | transp | mm/year (whole-cell area) | 129.494143 | 129.494718 | +0.000575133621 | +0.000444 |
| 2016 | CH4 emiss. | g CH4/m2 cell/year | 1.15808583 | 1.15800499 | -8.08376447e-05 | -0.006980 |
| 2016 | SoilC_fast | kg C/m2 cell | 49.5941031 | 49.5939142 | -0.000188932101 | -0.000381 |
| 2016 | SoilC_slow | kg C/m2 cell | 50.4170424 | 50.4179449 | +0.000902408674 | +0.001790 |
| 2016 | nuptake | g N/m2 cell/year | 7.05098191 | 7.05084621 | -0.000135700446 | -0.001925 |
| 2016 | nlosses | g N/m2 cell/year | 0.129938984 | 0.129952865 | +1.38809277e-05 | +0.010683 |
| 2016 | SoilN | g N/m2 cell | 5980.9465 | 5981.05531 | +0.108809063 | +0.001819 |
| 2016 | SoilN_slow | g N/m2 cell | 3043.89535 | 3043.9684 | +0.073043383 | +0.002400 |
| 2016 | SoilNH4 | g N/m2 cell | 0.629820148 | 0.629817876 | -2.27227239e-06 | -0.000361 |
| 2016 | SoilNO3 | g N/m2 cell | 19.9535748 | 19.9543971 | +0.000822285637 | +0.004121 |
| 2016 | leaching | g N/m2 cell/year | 3.50771337e-05 | 4.49167356e-05 | +9.83960184e-06 | +28.051328 |
| 2016 | runoff | mm/year (whole-cell area) | 141.95211 | 141.952101 | -9.38936276e-06 | -0.000007 |
| 2016 | runoff_lat | mm/year (whole-cell area) | 117.277637 | 117.277637 | +7.94178419e-07 | +0.000001 |
| 2016 | seepage | mm/year (whole-cell area) | 0 | 0 | +0 | n/a |
| 57311 | GPP | g C/m2 cell/year | 944.689379 | 944.688134 | -0.00124439469 | -0.000132 |
| 57311 | NPP | g C/m2 cell/year | 453.799672 | 453.793098 | -0.00657399139 | -0.001449 |
| 57311 | transp | mm/year (whole-cell area) | 211.785121 | 211.791192 | +0.00607062813 | +0.002866 |
| 57311 | CH4 emiss. | g CH4/m2 cell/year | 0.0195066902 | 0.0195068911 | +2.00899114e-07 | +0.001030 |
| 57311 | SoilC_fast | kg C/m2 cell | 44.7052182 | 44.7052918 | +7.35426049e-05 | +0.000165 |
| 57311 | SoilC_slow | kg C/m2 cell | 45.5757094 | 45.5776474 | +0.00193800459 | +0.004252 |
| 57311 | nuptake | g N/m2 cell/year | 6.96146708 | 6.96142201 | -4.5067267e-05 | -0.000647 |
| 57311 | nlosses | g N/m2 cell/year | 0.0749858551 | 0.0746399322 | -0.000345922889 | -0.461318 |
| 57311 | SoilN | g N/m2 cell | 5403.74205 | 5403.83198 | +0.0899215295 | +0.001664 |
| 57311 | SoilN_slow | g N/m2 cell | 2753.27943 | 2753.33229 | +0.0528587473 | +0.001920 |
| 57311 | SoilNH4 | g N/m2 cell | 1.68207922 | 1.68162788 | -0.000451334105 | -0.026832 |
| 57311 | SoilNO3 | g N/m2 cell | 29.1245267 | 28.5717621 | -0.552764604 | -1.897935 |
| 57311 | leaching | g N/m2 cell/year | 0.0392122618 | 0.0389026514 | -0.000309610485 | -0.789576 |
| 57311 | runoff | mm/year (whole-cell area) | 56.5171364 | 56.5139401 | -0.00319633009 | -0.005656 |
| 57311 | runoff_lat | mm/year (whole-cell area) | 42.6506938 | 42.6475903 | -0.00310347242 | -0.007276 |
| 57311 | seepage | mm/year (whole-cell area) | 0.332941736 | 0.332843505 | -9.82308825e-05 | -0.029504 |
| 17726 | GPP | g C/m2 cell/year | 1071.71697 | 1071.70889 | -0.0080813842 | -0.000754 |
| 17726 | NPP | g C/m2 cell/year | 391.811455 | 391.793782 | -0.0176727624 | -0.004511 |
| 17726 | transp | mm/year (whole-cell area) | 629.213508 | 629.293188 | +0.0796797263 | +0.012663 |
| 17726 | CH4 emiss. | g CH4/m2 cell/year | 1.01912851 | 1.04288398 | +0.0237554693 | +2.330959 |
| 17726 | SoilC_fast | kg C/m2 cell | 4.15913221 | 4.15921924 | +8.70352765e-05 | +0.002093 |
| 17726 | SoilC_slow | kg C/m2 cell | 4.24311691 | 4.24294504 | -0.000171867128 | -0.004050 |
| 17726 | nuptake | g N/m2 cell/year | 3.94471339 | 3.94372905 | -0.00098434111 | -0.024953 |
| 17726 | nlosses | g N/m2 cell/year | 0.554192471 | 0.554143757 | -4.87138322e-05 | -0.008790 |
| 17726 | SoilN | g N/m2 cell | 424.715377 | 424.720562 | +0.00518452876 | +0.001221 |
| 17726 | SoilN_slow | g N/m2 cell | 210.390762 | 210.398273 | +0.00751108604 | +0.003570 |
| 17726 | SoilNH4 | g N/m2 cell | 1.66639446 | 1.66627022 | -0.000124240751 | -0.007456 |
| 17726 | SoilNO3 | g N/m2 cell | 0.00539151996 | 0.0054105259 | +1.90059445e-05 | +0.352516 |
| 17726 | leaching | g N/m2 cell/year | 0.000108833463 | 0.000142064437 | +3.32309739e-05 | +30.533783 |
| 17726 | runoff | mm/year (whole-cell area) | 416.557305 | 416.523824 | -0.0334807365 | -0.008037 |
| 17726 | runoff_lat | mm/year (whole-cell area) | 182.969181 | 182.932949 | -0.0362328185 | -0.019803 |
| 17726 | seepage | mm/year (whole-cell area) | 216.973255 | 216.957487 | -0.0157679495 | -0.007267 |

## Impact interpretation

Final-500 nitrate export changes by +28.05%, -0.79% and +30.53% for 2016, 57311 and 17726. The increases in 2016 and 17726 have small absolute magnitudes: +9.84e-6 and +3.32e-5 g N/m2 cell/year. At 57311 the change is -3.10e-4 g N/m2 cell/year, with mean soil nitrate stock 1.90% lower.

Final-500 GPP changes are below 0.001% in every pixel. Gross methane changes by -0.00698%, +0.00103% and +2.33096%. Full-run trajectories have larger transient differences than those final-window means; inspect the full-run and difference figures.

Over the whole 4501-year run, cumulative native nitrate export increases in every pixel. A lower final-window flux at 57311 is therefore compatible with greater earlier export and a changed nitrate inventory; attributing the complete feedback requires more than these aggregate diagnostics.

| Pixel | Baseline cumulative nitrate export (g N/m2 cell) | Corrected cumulative export | Difference |
| ---: | ---: | ---: | ---: |
| 2016 | 93.9792372 | 94.5566825 | +0.577445236 |
| 57311 | 153.882661 | 154.762183 | +0.879522445 |
| 17726 | 0.270034937 | 0.388808181 | +0.118773244 |


## Definitions and limits

Native leaching records nitrate export accounted by the existing LEACHING accumulator, including its lateral and vertical contributions; native nlosses is the broader nitrogen-loss diagnostic. RUNOFF_LAT now includes rsub_top in both variants. Seepage feeds groundwater recharge and must not be added to groundwater discharge as a separate cell loss. Stand-produced surface/lateral fluxes can be redistributed within the cell. Native PERC bands count layer outflow and are not additive net profile export.

Carbon pools are kg C/m2 cell; nitrogen pools are g N/m2 cell; other stocks and annual flux units are listed in the table. Native globalflux normalization uses each pixel’s previously recorded model cell area. No daily water-table or stand-specific nitrate diagnostic is collected. Balance closure does not establish physical validation or equilibrium, and these three natural-vegetation sites do not cover managed land or every climate.

## Plots and artifacts

- [PNG gallery](plots/index.html), [impact overview](plots/impact_final500.png), [run completion](plots/run_completion.png).
- [Final-500 comparison](comparison_final500.csv), [all normalized annual series](plots/annual_series.csv), [summary and validation](summary.json).
- [Source/config manifest](manifest.json), [candidate patch](candidate.patch), build logs/status/version files and complete runs are preserved beside this report.
- Plot panels cover every native annual variable, native drainage/leaching and each PERC layer band, with full-run, final-500 and explicit full-run differences.
- Reproduction: prepare.py; build.py baseline and build.py cumulative with documented Intel/NetCDF/udunits/json-c modules; run.py; analyze.py; Rscript plot.R; gallery.py. Use a fresh destination for a repeat.

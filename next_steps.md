# Next steps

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

## Latest: R13 pulse-runoff correction - 16 October 2026

This commit removes the per-pulse `lrunoff[l]=0.0` reset, retaining its
once-per-call initialization. R13 part 4 is resolved. Fresh baseline
`c886522e3` and corrected builds pass all six matched strict 4500-year-spinup-plus-1850
runs. [Report](experiments/r13_runoff_pulses_3pixel_20261016/REPORT.md),
[74 PNG plots](experiments/r13_runoff_pulses_3pixel_20261016/plots/index.html),
and [current review status](HYDROLOGY_REVIEW_STATUS.md) give the evidence.
Final-500 nitrate export changes are +28.05%/-0.79%/+30.53% for
2016/57311/17726. GPP changes are below 0.001%; tropical gross methane
increases 2.33%. This is not an equilibrium result. The tested baseline
includes committed WA_MAX initialization and R13 parts 1/5. Earlier dated
sections below retain their historical integration states.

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

Updated: 2026-10-05

Rolling handoff for the next work session. Keep only unfinished actions here;
move completed findings into the experiment notes and remove finished actions.

## Tomorrow: Pixel 57311

1. **Build the updated model.** Load the normal LPJmL build environment and run
   `make` from the repository root. Do not run `./configure.sh` or replace
   `Makefile.inc`. Focused C syntax and format checks passed, but the full local
   build was not completed because `mpiicx` is unavailable here.

2. **Prepare a unique run tag**, for example `pixel57311_am_20261006`. Do not
   run `run_pixel57311_bgthaw_diagnostics.sh` unchanged: it writes the same
   three run logs, while the configs also use fixed names for model outputs,
   preprocessed JSON, and written restarts.

3. **Make tagged copies of the three `bgthaw` configs and the launcher.** Keep
   the shared input restart unchanged. Change every generated output,
   preprocessed-config, checkpoint, and written-restart filename in the copied
   configs, plus the launcher logs, to include the unique tag. Check the
   existing names first:

   ```sh
   rg -n 'pixel57311_bgthaw|write_restart_filename|json_config_filename|checkpoint_filename' \
     lpjml_config_WIEMIP_pixel57311_bgthaw_{normal,fixedsoil,fixedwsat}.cjson
   ```

4. **Submit the tagged three-case run manually** after checking the executable
   and all destination paths. Do not submit jobs from Codex. Keep `normal`,
   `fixedsoil`, and `fixedwsat` on the same restart, climate, and other settings.

5. **Validate the new logs.** Each annual `PEDOTRANSFER_PIXEL` row should have
   `annual_mean_days=365` and `response_agsub_wood=...`; expect six layer rows
   per case/year. Soil properties, water/ice, `gtemp_soil`,
   `littersom_response`, and litter N are annual daily means. `veg_*`, litter
   C, and fast/slow soil C remain year-end stocks.

6. **Plot into a fresh directory** with the matching tagged log prefix:

   ```sh
   LOG_PREFIX=pixel57311_am_20261006 \
   OUTDIR="$PWD/plots/pixel57311_am_20261006" \
   ./plot_pixel57311_pedotransfer.sh
   ```

   The wrapper chooses the newest log per case, rejects logs without the
   annual-mean marker, and refuses to overwrite an existing plot directory.
   `Rscript` was unavailable locally, so confirm the plotting step in the run
   environment. If it fails, preserve the logs and rerun plotting to another
   fresh directory after fixing the script.

7. **Compare annual means around year -1750.** Inspect `gtemp_soil`,
   `littersom_response`, and `response_agsub_wood` alongside the year-end
   `agsub` C stock. Record when cases first diverge and the strongest candidate
   driver in `SOIL_LITTER_EXPERIMENT_PROTOCOL.md`.

## Constraints

- Preserve existing logs, restart files, and plots.
- Do not interpret `plots/pixel57311_latest` as annual means; those plots use
  day-365 snapshots and cannot be converted after the fact.
- The `response_agsub_wood` mean is daily weighted by remaining agsub wood C
  across PFTs. Carbon-stock exceptions remain end-of-year samples.

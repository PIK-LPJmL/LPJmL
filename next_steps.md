# Next Steps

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

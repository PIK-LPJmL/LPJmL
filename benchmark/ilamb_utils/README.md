# ILAMB benchmarking of LPJmL

[ILAMB](https://www.ilamb.org) (International Land Model Benchmarking, Collier
et al., 2018) scores model results against observation-based reference data and
creates an HTML report. The scripts in this directory convert LPJmL outputs to
NetCDF and evaluate them with ILAMB against reference data from ILAMB's
collection and further datasets relevant for LPJmL (`documentation.md`,
section 5, lists the deviations from ILAMB's own configuration). There is no
baseline: each run is scored against the reference data on its own, so several
LPJmL versions can be compared in one report.

## Quick start

Run the scripts on a login node of the PIK HPC. `bin2cdf` must be built
(`make utils` in the LPJmL root directory); the scripts load all modules they
need.

```bash
# reports for the benchmark runs of two LPJmL versions: sim_paths are output
# directories with transient_* simulations, by default only
# transient_methane_lu is evaluated
../run_ilamb_default.sh \
  sim_paths=/p/projects/lpjml/benchmark_run_outputs/6.1.9/output,/p/projects/lpjml/benchmark_run_outputs/6.1.12/output \
  output_dir=/path/to/reports

# one report for any simulation directories, with run names of your choice
./ilamb_report.sh /path/to/report \
  6.1.9=/p/projects/lpjml/benchmark_run_outputs/6.1.9/output/transient_methane_lu \
  6.1.12=/p/projects/lpjml/benchmark_run_outputs/6.1.12/output/transient_methane_lu

# view a report: print how to download it to your computer and open it there
# (see "Viewing a report"); ilamb_report.sh prints this at its end
./download_ilamb.sh /path/to/report
```

The conversion and ILAMB run as jobs on a compute node (`srun`, `priority`
QOS). A report with two runs takes a few minutes. The report itself
(`<report_dir>/_build`) needs about 60 MB, its download file
(`<report_dir>/<name>.tar.gz`) about 20 MB, the converted outputs
(`<report_dir>/MODELS`) about 16 GB per run; `MODELS` can be deleted once the
report is created.

## Viewing a report

A report is viewed on your own computer: download it as one file
`<report_dir>/<name>.tar.gz`, where `<name>` is the name of `<report_dir>`,
unpack it and open `index.html` in the browser. No web server is needed. At
its end, `ilamb_report.sh` prints a command for this for each system with all
paths filled in, which you paste into a terminal on your computer;
`./download_ilamb.sh <report_dir>` prints them again, e.g.

```
Reduced the images of the download to 256 colours: 59 MB -> 19 MB in 1.8 s
To view the report, download it to your computer and open it in your browser:

1. On your computer, not on the HPC, open a terminal: Terminal on macOS or
   Linux, cmd or PowerShell on Windows. In VS Code, use the command
   "Terminal: Create New Integrated Terminal (Local)". The report goes into
   the folder the terminal is in; to put it elsewhere, go there first, e.g.
   with: cd Downloads
2. Paste the command for your system. It downloads the report (18M),
   unpacks it into the folder myreport and opens it in your browser:
   Windows:
     cmd /c "scp jdoe@hpc.pik-potsdam.de:/p/projects/lpjml/reports/myreport/myreport.tar.gz . && tar -xf myreport.tar.gz && start myreport\index.html"
   macOS:
     scp jdoe@hpc.pik-potsdam.de:/p/projects/lpjml/reports/myreport/myreport.tar.gz . && tar -xf myreport.tar.gz && open myreport/index.html
   Linux:
     scp jdoe@hpc.pik-potsdam.de:/p/projects/lpjml/reports/myreport/myreport.tar.gz . && tar -xf myreport.tar.gz && xdg-open myreport/index.html
   To open the report again later, double-click myreport/index.html.
```

The Windows command runs in `cmd /c`, because Windows PowerShell 5.1 cannot
chain commands with `&&`; this way it works in both cmd and PowerShell.
`scp` and `tar` come with Linux, macOS and Windows 10 and 11. Instead of `scp`,
you can use any SFTP program, e.g. WinSCP, FileZilla or Cyberduck, with the
host hpc.pik-potsdam.de. In VS Code, if the report is in your workspace,
right-click the `.tar.gz` file in the Explorer and choose "Download...". File
managers can also unpack the file, e.g. Finder on macOS and Explorer on
Windows 11.

The report pages load jQuery and other libraries from the internet, so the
browser needs an internet connection. The downloaded copy does not change when
the report is created again; paste the command again then, which overwrites
the old files.

For a page opened from a file, browsers do not allow JavaScript to load other
files. ILAMB's `index.html` loads the scores of the overview table from
`scalars.json` that way, so `download_ilamb.sh` writes them to `scalars.js`,
which `index.html` then loads with a script tag. It also deletes ILAMB's `.nc`
analysis files (`ilamb_report.sh` deletes them already; older reports may still
have them) and ILAMB's `.pkl` cache of the runs from `_build` to make the
download smaller. Then it packs `_build` into `<name>.tar.gz`: the about
thousand small files of `_build` take much longer to download one by one,
since each costs `scp` several round trips over the network. In the archive,
the images are reduced to 256 colours, which makes it about three times
smaller and takes a few seconds (with Pillow from the Python of the shared
ILAMB install, `ILAMB_PYTHON`). This changes the colours of some images
slightly: the grey land and ocean of maps with sites, e.g. FLUXNET2015, can get
a faint tint. `_build` keeps the original images. For a report created before
`download_ilamb.sh` existed, run it once yourself; this needs write permission
in `<report_dir>`.

## Directory

| Path | Purpose |
|---|---|
| `ilamb_report.sh` | Creates one report: finds the LPJmL outputs, converts them to NetCDF, runs ILAMB |
| `lpjml.cfg` | ILAMB configuration: which LPJmL outputs are compared with which reference data, and how |
| `download_ilamb.sh` | Prepares a report for viewing on your computer and prints how to download and open it, called by `ilamb_report.sh` |
| `convert/` | Conversion to NetCDF: `convert_outputs.sh` runs the conversions in parallel, with `bin2cdf` or a converter `convert_<variable>.R` (helper functions in `ilamb_ncdf.R`); `convert_terr_area.R` writes ILAMB's land fraction of each run |
| `reference_data/` | One-off preparation of reference data that ILAMB does not provide (Monfreda, CY-Bench, FAOSTAT and Cao crop yields, ESA CCI and Hansen land cover) |
| `site_series.R` | Adds CY-Bench and FAOSTAT yield time series per country against the LPJmL runs and their link to a finished report, called by `ilamb_report.sh` |
| `documentation.md` | All non-standard choices with justifications and references |

`../run_ilamb_default.sh` is the entry point for benchmark output directories:
it selects the simulations, names the runs by their LPJmL version and calls
`ilamb_report.sh` for the reports in parallel.

## Data pipeline

How an LPJmL output becomes a score in the report. The data are changed only
by the LPJmL repository (`bin2cdf` and the scripts in this directory) and by
ILAMB as set in `lpjml.cfg`.

Terms: an LPJmL output is identified by its *variable name* `<variable>`, the
`"name"` field of its `.bin.json` file (not the file name); `ILAMB_VARS` in
`ilamb_report.sh` lists these names. A *run* `<run>` is a simulation directory
with the name it has in the report. The *ILAMB variable* is the `variable` set
in `lpjml.cfg`.

```text
  MODEL SIDE                                          REFERENCE SIDE

  LPJmL run: simulation directory                     original datasets
  <file>.bin + <file>.bin.json,                             |
  found by the "name" field                                 v
          |                                           *reference_data/
          |                                            one-off preparation
     +----+---------------------+                      for data ILAMB lacks
     |                          |                           |
     v                          v                           v
  bin2cdf (LPJmL utility)     *convert/               ILAMB_DATA/<source>
   format change only          convert_<variable>.R    reference data
     |                         computes a              (mostly from ILAMB)
     |                         comparable quantity          |
     +----+---------------------+                           |
          v                                                 |
  <report_dir>/MODELS/<run>/*.nc                            |
  model data as ILAMB reads it                              |
          |                                                 |
          +------------------------+------------------------+
                                   |
  *lpjml.cfg --------------------->|  what is compared with what, and how
                                   v
  +--------------------------------------------------------------------+
  | ILAMB, for each reference dataset and run (section 4)              |
  |                                                                    |
  | 1 Extract          model variable or derived expression,           |
  |                    reference data times scale_factor               |
  | 2 Make comparable  common period, coarser time step,               |
  |                    model data in the unit of the reference         |
  | 3 Analyse          on a refined common grid: period mean,          |
  |                    bias, RMSE, annual cycle, spatial distribution  |
  | 4 Score            exp(-|error| / scale of the reference),         |
  |                    weighted means                                  |
  +--------------------------------------------------------------------+
                                   |
                                   v
  <report_dir>/_build: HTML report, scalar_database.csv, ILAMB*.log
  <report_dir>/<name>.tar.gz: _build packed for downloading, images reduced to
                             256 colours (download_ilamb.sh)

  * in this directory
```

### 1. LPJmL outputs to NetCDF

For each run, `ilamb_report.sh` finds the outputs listed in `ILAMB_VARS` by the
`"name"` field of the `*.bin.json` files; missing and daily outputs are skipped
with a warning. `convert/convert_outputs.sh` then converts each output to
NetCDF in `<report_dir>/MODELS/<run>/`, in one of two ways:

- **There is no converter `convert/convert_<variable>.R`:** `bin2cdf` (LPJmL
  utility) writes `<variable>.nc` with the NetCDF variable `<variable>`. It
  only changes the format: values, unit and time steps stay as in the `.bin`
  file, the cells are put on the regular lon/lat grid of the run (other cells
  are missing values), and the time axis is in days with bounds. This is the
  route for outputs that are directly comparable with the reference data.
- **There is a converter `convert/convert_<variable>.R`:** it is run instead of
  `bin2cdf` and computes the quantity that the reference data describe, e.g.
  by combining bands of the output or several outputs, selecting time steps,
  or converting totals per cell to fractions of the cell area. It reads the
  outputs with lpjmlkit, writes the result under the ILAMB variable name and
  explains its calculation in its header. This is the route for outputs that
  are not directly comparable with the reference data.

In addition, the output `terr_area` of each run, LPJmL's cell area without
ocean, becomes `sftlf.nc` (`convert/convert_terr_area.R`): ILAMB's land
fraction and cell area of the run. With them, ILAMB integrates the model data
over the area LPJmL's outputs refer to instead of the full grid cell
(`documentation.md`, section 2.3). A run without `terr_area` stops the report.

The files in `MODELS/<run>/` are all that ILAMB gets from a run.

### 2. Reference data

The reference data are NetCDF files in `ILAMB_DATA` (default
`/p/projects/lpjml/reference_data/iLAMB`), mostly as distributed with ILAMB.
Datasets that ILAMB does not provide were prepared once with the scripts in
`reference_data/` (`documentation.md`, section 4). The global attributes of
each file (`source`, `references`) give its origin.

### 3. Configuration `lpjml.cfg`

- `[h1: ...]` sections are the main headings of the report (groups of
  variables), `[h2: ...]` sections the subheadings (one per compared
  variable), and each `[<dataset>]` section below an h2 section is a reference
  dataset for that variable.
- `variable` is the ILAMB variable. ILAMB uses the model variable of this name
  (or of `alternate_vars`). It searches all netcdf files in the respective `MODELS/<run>/` directory for this variable. If no model nc file has it, ILAMB computes `derived`,
  an expression of LPJmL variable names that is evaluated cell by cell and time
  step by time step (e.g. a sum of outputs, or just another name).
- `source` is the reference file, relative to `ILAMB_DATA`; `scale_factor`
  multiplies the reference data.
- Further options change the analysis or the display: `skip_rmse` etc. leave
  out metrics, `table_unit` and `plot_unit` set the units shown,
  `space_mean = False` shows totals instead of means, `weight` sets the weight
  in the overall scores, `relationships` adds the comparison with another
  variable, and `ctype` selects a special confrontation class (of ILAMB, or a
  plugin of the shared ILAMB install) that replaces parts of the steps in
  section 4.
- `variable`, `derived`, `alternate_vars`, `ctype`, `skip_rmse`, `skip_iav` and
  `mass_weighting` set in an h2 section apply to all its datasets; the other
  options are set per dataset.

`documentation.md` explains every setting that deviates from ILAMB's own
`ilamb.cfg`.

### 4. ILAMB

For each reference dataset and run, a standard confrontation (ILAMB's
`Confrontation.py` and `ilamblib.py`) does:

1. **Extract** the reference data (times `scale_factor`) and the model data
   within the period of the reference data.
2. **Make comparable** (`MakeComparable`). If the reference data are sites, the
   model data of the grid cells of the sites are taken. If the time steps
   differ (e.g. monthly and annual), the finer data are averaged to the coarser
   time steps, and both are cut to the common period. The model data are
   converted to the unit of the reference data (UDUNITS, from the unit strings
   in the files).
3. **Analyse** (`AnalysisMeanStateSpace`). Both grids are refined to a common
   grid that has the cell boundaries of both, so it is at least as fine as the
   finer grid. Values are copied into the smaller cells, never averaged (unlike
   time in step 2): e.g. with a 0.5° model and a 0.25° reference, each model
   value fills four 0.25° cells. Bias maps can thus be finer than the model.
   ILAMB then computes many different statsitics (RMSE, bias, seasonal cycle, spatial distribution) and compares these between model and reference (i.e. calcuates an error).
4. **Score**. Each error is turned into a score from 0 to 1 by
   exp(-|error| / scale of the reference data), e.g. the bias relative to the
   variability of the reference data in time (Collier et al., 2018), and
   averaged over the region. The overall score of a dataset is the mean of its
   scores, with the RMSE counting twice.

### 5. Report

The report is an interactive webapp, where you can click on variables and reference datasets to explore the results. ILAMB's own analysis NetCDF files are deleted by `ilamb_report.sh` to
save space.


## Adding a comparison

1. Add the variable name of the LPJmL output to `ILAMB_VARS` in
   `ilamb_report.sh` (and the output to `../simulate_default.R` if the
   benchmark runs do not write it yet).
2. If the output is not directly comparable with the reference data, add a
   converter `convert/convert_<variable>.R` (see the existing converters and
   `write_ilamb()` in `convert/ilamb_ncdf.R`).
3. If the reference data are not in `ILAMB_DATA` yet, add them in ILAMB format,
   prepared with a script in `reference_data/` if needed.
4. Add a dataset section with the reference data to `lpjml.cfg`, below the h2
   section of its ILAMB variable. A new h2 section needs `variable`, and
   `derived` if the LPJmL variable name differs. ILAMB's own `ilamb.cfg` (in
   the ILAMB install under `site-packages/ILAMB/data`) has settings for most
   datasets.
5. Document non-standard choices in `documentation.md`.

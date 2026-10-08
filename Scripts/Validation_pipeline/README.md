# LPJmL Pipeline

This repository provides a modular pipeline for **post-processing and evaluation of LPJmL model outputs**.  
The workflow integrates shell scripts and R analysis scripts into a unified execution structure.

---

## 📂 Directory Structure

```
LPJmL_pipeline/          # Root directory
├── run_pipeline.sh      # Main driver script for the pipeline
├── pipeline_config.env  # Configuration file (set ROOT_DIR and steps to run)
│
├── R/                   # R scripts for analysis and plotting
│   ├── fpc_sum.R
│   ├── flux_data_with_taylor.R
│   ├── global_sink.R
│   ├── plot_comparison_pft_dist.R
│   ├── plot_emissions_20century.R
│   └── readzonal_values_3.R
│
└── shell/               # Shell scripts for preprocessing and conversion
    ├── lpjml_postprocessing.sh
    ├── ILAMB_convert.sh
    ├── permafrost_extent.sh
    └── convert_to_ILAMB.sh
```

---

## ⚙️ Configuration

The pipeline is controlled via the file:

**`pipeline_config.env`**

Example:

```bash
# Root directory of the pipeline
ROOT_DIR="/p/projects/open/sibyll/LPJmL_pipeline"

# Paths (derived from ROOT_DIR)
DATA_DIR="$ROOT_DIR/data"
OUT_DIR="$ROOT_DIR/output"
FIGURE_PATH="$ROOT_DIR/figures"
LOG_DIR="$ROOT_DIR/logs"

# Steps to run (subset possible)
PIPELINE_STEPS="lpjml_postprocessing fpc_sum permafrost_extent ILAMB_convert flux_taylor plot_emissions_20century readzonal_values_3 global_sink"
```

---

## ▶️ Running the Pipeline

1. Make the driver script executable:

```bash
chmod +x run_pipeline.sh
```

2. Run with default config:

```bash
./run_pipeline.sh
```

3. Run with a custom config file:

```bash
./run_pipeline.sh /path/to/custom_config.env
```

---

## 🔄 Modular Steps

The pipeline consists of the following steps (can be selected individually via `PIPELINE_STEPS`):

1. **lpjml_postprocessing** → Shell preprocessing of LPJmL output  
2. **fpc_sum** → R script to aggregate vegetation fractions  
3. **ILAMB_convert** → Convert LPJmL outputs into ILAMB-compatible format
4. **permafrost_extent** → Extract permafrost extent from NetCDF
5. **flux_taylor** → R analysis: flux comparison with Taylor diagrams
6. **plot_emissions_20century** → Historical CH₄ emission plotting  
7. **readzonal_values_3** → Zonal wetland/CH₄ analysis and plots  
8. **global_sink** → Global carbon sink evaluation against Le Quéré budget

---

## 📝 Notes

- All paths and output locations are automatically derived from `ROOT_DIR`.  
- Logs for each step are written into `$LOG_DIR`.  
- Figures and text outputs are placed in `$FIGURE_PATH` and `$OUT_DIR`.  
- You can easily add new R or shell scripts by placing them into the respective subfolder and registering them in `run_pipeline.sh`.

#!/usr/bin/env Rscript
# permafrost_extent.R — compute permafrost extent classes from max thaw depth
# ---------------------------------------------------------------------------
# What it does
#   - Reads a NetCDF (expected variable: maxthaw_depth, but auto-detects)
#   - Averages the last N time slices (default N=10)
#   - Classifies mean thaw depth into classes:
#       0                  -> 0
#       0 < x <= T1       -> 1
#       T1 < x <  T2      -> 2
#       otherwise         -> NA
#   - Writes a CF-friendly NetCDF with variable 'permafrost_extent'
#
# How to run
#   Rscript permafrost_extent.R \
#     --in /path/to/maxthaw_depth.nc \
#     --out /path/to/permafrost_extent.nc \
#     --last_n 10 --t1 2000 --t2 10000 --var maxthaw_depth
#
# Uses environment variables as defaults (overridden by CLI):
#   PERMAFROST_IN, PERMAFROST_OUT, PERMAFROST_VAR, PF_LAST_N, PF_CLASS_T1, PF_CLASS_T2
#
suppressPackageStartupMessages({
  library(terra)
  library(ncdf4)
  library(optparse)
})

# ---- CLI & env defaults ----
env_in   <- Sys.getenv("PERMAFROST_IN",  "")
env_out  <- Sys.getenv("PERMAFROST_OUT", "")
env_last <- as.integer(Sys.getenv("PF_LAST_N", "10"))
env_t1   <- as.numeric(Sys.getenv("PF_CLASS_T1", "2000"))
env_t2   <- as.numeric(Sys.getenv("PF_CLASS_T2", "10000"))
env_out  <- paste0(env_out,"/permafrost_extent.nc")

opt_list <- list(
  make_option(c("--in"),      type="character", default=if (nzchar(env_in)) env_in else NULL,
              help="Input NetCDF with a thaw-depth variable [default: $PERMAFROST_IN]"),
  make_option(c("--out"),     type="character", default=if (nzchar(env_out)) env_out else NULL,
              help="Output NetCDF for permafrost extent [default: $PERMAFROST_OUT]"),
  make_option(c("--last_n"),  type="integer",   default=env_last,
              help="Number of last time layers to average [default: %default]"),
  make_option(c("--t1"),      type="double",    default=env_t1,
              help="Class threshold T1 (0 < x <= T1 -> class 1) [default: %default]"),
  make_option(c("--t2"),      type="double",    default=env_t2,
              help="Class threshold T2 (T1 < x < T2 -> class 2) [default: %default]")
)
op <- parse_args(OptionParser(option_list = opt_list))

if (is.null(op$`in`)) {
  stop("Please provide --in or set PERMAFROST_IN")
}
if (is.null(op$out)) {
  stop("Please provide --out or set PERMAFROST_OUT")
}

infile  <- op$`in`
outfile <- op$out
last_n  <- op$last_n
t1      <- op$t1
t2      <- op$t2

message(sprintf("Input   : %s", infile))
message(sprintf("Output  : %s", outfile))
message(sprintf("last_n  : %d", last_n))
message(sprintf("t1 / t2 : %g / %g", t1, t2))

if (!file.exists(infile)) stop("Input file not found: ", infile)

# ---- Read NetCDF as a SpatRaster ----
# terra::rast will read 3D variable stacks (time as layers)
r <- rast(infile)

# Check the variable names and layers
print(r)

nl <- nlyr(r)
if (is.na(nl) || nl < last_n) {
  stop(sprintf("Dataset has only %s layers; need at least last_n=%d", as.character(nl), last_n))
}

# Slice last N time steps
r_lastN <- r[[ (nl - last_n + 1):nl ]]

# Mean over time
r_mean <- mean(r_lastN, na.rm = TRUE)

# Classify
permafrost_extent <- app(r_mean, fun = function(x){
  out <- rep(NA_integer_, length(x))
  out[x == 0] <- 0L
  out[x > 0 & x <= t1] <- 1L
  out[x > t1 & x <  t2] <- 2L
  out
})

names(permafrost_extent) <- "permafrost_extent"

# Ensure output directory exists
odir <- dirname(outfile)
if (!dir.exists(odir)) dir.create(odir, recursive = TRUE, showWarnings = FALSE)

# Optionally set units/metadata if desired
# terra doesn’t enforce CF metadata on write; we can pass a simple description
writeCDF(permafrost_extent, outfile,
           overwrite = TRUE,
           varname = "permafrost_extent",
           longname = "Permafrost extent classes from 10-year mean of maxthaw_depth")

cat("Wrote permafrost extent classes to:", outfile, "\n")

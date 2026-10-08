
# fpc_sum.R — Environment-parameterized
# Mix two LPJmL binaries (A, B) using a 1-band fraction F, preserving band structure.
# (1-F)*A + F*B  for each pixel and band.
rm(list=ls(all=TRUE)); gc()
library(jsonlite)

# --- Inputs from env (with sane defaults) ---
JSON_A    <- Sys.getenv("FPC_JSON_A", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/fpc.bin.json")
JSON_B    <- Sys.getenv("FPC_JSON_B", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/wpc.bin.json")
JSON_FRAC <- Sys.getenv("FPC_JSON_FRAC", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/wetfrac.bin.json")
OUT_BIN   <- Sys.getenv("FPC_OUT_BIN", "/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/fpc_all.bin")
OUT_JSON  <- Sys.getenv("FPC_OUT_JSON","/p/tmp/sibylls/LPJmL6/LPJmL_internal/output/fpc_all.bin.json")
OUT_NAME  <- Sys.getenv("FPC_NAME", "fpc")
OUT_VAR   <- Sys.getenv("FPC_VARIABLE", "FPC")
OUT_STD   <- Sys.getenv("FPC_STANDARD_NAME", "foliage_projected_cover_mixed")
OUT_LONG  <- Sys.getenv("FPC_LONG_NAME", "FPC mixed: (1-frac)*A + frac*B, bands preserved")

# --- Helpers ---
read_meta <- function(json_path) {
  meta <- fromJSON(json_path, simplifyVector = TRUE)
  list(
    npixel = meta$ncell,
    years  = meta$nyear,
    bands  = meta$nbands,
    endian = if (isTRUE(meta$bigendian)) "big" else "little",
    bin    = file.path(dirname(json_path), meta$filename),
    meta   = meta
  )
}

write_output_json <- function(template_meta, out_json_path, out_bin_filename,
                              name="mixed", variable="mixed",
                              standard_name="mixed", long_name="mixed output") {
  m <- template_meta
  m$name          <- name
  m$variable      <- variable
  m$standard_name <- standard_name
  m$long_name     <- long_name
  m$filename      <- out_bin_filename
  writeLines(jsonlite::toJSON(m, pretty = TRUE, auto_unbox = TRUE), out_json_path)
}

mix_keep_bands <- function(json_a, json_b, json_frac,
                           out_bin, out_json=NULL,
                           out_names=list(name="mixed", variable="mixed",
                                          standard_name="mixed", long_name="mixed output")) {
  a <- read_meta(json_a); b <- read_meta(json_b); f <- read_meta(json_frac)

  stopifnot(a$npixel==b$npixel, a$npixel==f$npixel)
  stopifnot(a$years==b$years, a$years==f$years)
  stopifnot(f$bands==1, a$bands==b$bands)
  if (a$endian!=b$endian || a$endian!=f$endian) stop("Endian mismatch.")

  npixel <- a$npixel; years <- a$years; bands <- a$bands; endian <- a$endian
  con_a <- file(a$bin, "rb"); con_b <- file(b$bin, "rb"); con_f <- file(f$bin, "rb"); con_out <- file(out_bin, "wb")
  on.exit({try(close(con_a), TRUE); try(close(con_b), TRUE); try(close(con_f), TRUE); try(close(con_out), TRUE)}, add=TRUE)

  vals_main <- npixel*bands; vals_frac <- npixel
  message(sprintf("Mixing: years=%d, npixel=%d, bands=%d, endian=%s", years, npixel, bands, endian))
  for (y in seq_len(years)) {
    a_block <- readBin(con_a, what="numeric", n=vals_main, size=4L, endian=endian)
    b_block <- readBin(con_b, what="numeric", n=vals_main, size=4L, endian=endian)
    if (length(a_block)!=vals_main || length(b_block)!=vals_main) stop(sprintf("Unexpected EOF in year %d A/B.", y))
    frac_vec <- readBin(con_f, what="numeric", n=vals_frac, size=4L, endian=endian)
    if (length(frac_vec)!=vals_frac) stop(sprintf("Unexpected EOF in year %d frac.", y))

    dim(a_block) <- c(bands, npixel)
    dim(b_block) <- c(bands, npixel)
    mixed <- sweep(a_block, 2L, (1 - frac_vec), `*`) + sweep(b_block, 2L, frac_vec, `*`)
    writeBin(as.numeric(mixed), con_out, size=4L, endian=endian)
    if (y %% 10L == 0L || y == 1L || y == years) message(sprintf("Year %d/%d done.", y, years))
  }

  if (!is.null(out_json)) {
    write_output_json(a$meta, out_json, basename(out_bin),
                      name=out_names$name, variable=out_names$variable,
                      standard_name=out_names$standard_name, long_name=out_names$long_name)
    message("Wrote output JSON: ", out_json)
  }
  invisible(out_bin)
}

# --- Run ---
mix_keep_bands(
  json_a   = JSON_A,
  json_b   = JSON_B,
  json_frac= JSON_FRAC,
  out_bin  = OUT_BIN,
  out_json = OUT_JSON,
  out_names = list(name=OUT_NAME, variable=OUT_VAR, standard_name=OUT_STD, long_name=OUT_LONG)
)

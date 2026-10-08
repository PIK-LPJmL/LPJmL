#!/usr/bin/env Rscript

suppressPackageStartupMessages({
  library(ggplot2)
  library(patchwork)
})

analysis_dir <- "analysis/pedotransfer_orig"
figure_dir <- "figures"
dir.create(analysis_dir, recursive = TRUE, showWarnings = FALSE)
dir.create(figure_dir, recursive = TRUE, showWarnings = FALSE)

mineral_density <- 2700
max_som_density <- 130000
psi_som <- 10.3
b_som <- 2.7
tension_denominator <- log(1500) - log(33)

extract_number <- function(line, key) {
  pattern <- sprintf('.*"%s"\\s*:\\s*([-+0-9.eE]+).*', key)
  as.numeric(sub(pattern, "\\1", line))
}

soil_lines <- grep('"name".*"sand".*"clay".*"psi_sat"', readLines("par/soil.cjson"),
                   value = TRUE)
soils <- data.frame(
  name = sub('.*"name"\\s*:\\s*"([^"]+)".*', "\\1", soil_lines),
  sand = vapply(soil_lines, extract_number, numeric(1), key = "sand"),
  clay = vapply(soil_lines, extract_number, numeric(1), key = "clay"),
  psi_sat_par = vapply(soil_lines, extract_number, numeric(1), key = "psi_sat"),
  b_par = vapply(soil_lines, extract_number, numeric(1), key = "b"),
  stringsAsFactors = FALSE
)
soils <- subset(soils, name != "rock and ice")
stopifnot(nrow(soils) == 13, all(is.finite(soils$sand)),
          all(is.finite(soils$clay)), all(is.finite(soils$psi_sat_par)),
          all(is.finite(soils$b_par)))

clamp <- function(x, lower, upper) pmin(upper, pmax(lower, x))

state_from_om <- function(soil, om, rho_c, density_factor = 1,
                          published_fc = FALSE) {
  om <- unname(om)
  rho_c <- unname(rho_c)
  density_factor <- unname(density_factor)
  sand <- soil$sand
  clay <- soil$clay
  theta1500t <- -0.024 * sand + 0.487 * clay + 0.006 * om +
    0.005 * sand * om - 0.013 * clay * om + 0.068 * sand * clay + 0.031
  wpwp <- theta1500t + 0.14 * theta1500t - 0.02

  theta_s33t <- 0.278 * sand + 0.034 * clay + 0.022 * om -
    0.018 * sand * om - 0.027 * clay * om - 0.584 * sand * clay + 0.078
  theta_s33 <- theta_s33t + 0.636 * theta_s33t - 0.107

  theta33t <- -0.251 * sand + 0.195 * clay + 0.011 * om +
    0.006 * sand * om - 0.027 * clay * om + 0.452 * sand * clay + 0.299
  if (published_fc)
    wfc_raw <- theta33t + 1.283 * theta33t^2 - 0.374 * theta33t - 0.015
  else
    wfc_raw <- theta33t + (1.283 * theta33t)^2 - 0.374 * theta33t - 0.015

  wsat_raw <- wfc_raw + theta_s33 - 0.097 * sand + 0.043
  wsat <- 1 - (1 - wsat_raw) * density_factor
  wfc <- wfc_raw - 0.2 * (wsat_raw - wsat)
  gap_clamped <- wsat - wfc < 0.05
  if (gap_clamped)
    wfc <- wsat - 0.05

  f_sc <- clamp(rho_c / max_som_density, 0, 1)
  psi_sat <- (1 - f_sc) * soil$psi_sat_par + psi_som * f_sc
  b <- (1 - f_sc) * soil$b_par + b_som * f_sc
  whc <- wfc - wpwp
  valid <- is.finite(wpwp) && is.finite(wfc) && is.finite(wsat) &&
    wpwp > 0 && wpwp < wfc && wfc < wsat && wsat < 1
  if (valid) {
    beta_soil <- -2.655 / log10(wfc / wsat)
    lambda <- log(wfc / wpwp) / tension_denominator
    Ks <- 1930 * (wsat - wfc)^(3 - lambda)
  } else {
    beta_soil <- NA_real_
    lambda <- NA_real_
    Ks <- NA_real_
  }

  c(om = om, wpwp = wpwp, wfc = wfc, wsat = wsat, whc = whc,
    Ks = Ks, psi_sat = psi_sat, b = b, beta_soil = beta_soil,
    bulkdens = (1 - wsat) * mineral_density, f_sc = f_sc,
    gap_clamped = as.numeric(gap_clamped), valid = as.numeric(valid),
    wfc_raw = wfc_raw, wsat_raw = wsat_raw)
}

om_from_rho <- function(rho_c, previous_wsat) {
  clamp(rho_c / (5 * mineral_density * (1 - previous_wsat)), 0, 8)
}

one_step_wsat <- function(soil, rho_c, previous_wsat, density_factor = 1,
                          published_fc = FALSE) {
  om <- om_from_rho(rho_c, previous_wsat)
  state_from_om(soil, om, rho_c, density_factor, published_fc)["wsat"]
}

solve_state <- function(soil, rho_c, density_factor = 1,
                        initial_wsat = soil$wsat_par,
                        published_fc = FALSE) {
  previous_wsat <- initial_wsat
  iterations <- 0
  for (i in seq_len(200)) {
    iterations <- i
    om <- om_from_rho(rho_c, previous_wsat)
    state <- state_from_om(soil, om, rho_c, density_factor, published_fc)
    if (abs(state["wsat"] - previous_wsat) < 1e-12)
      break
    previous_wsat <- state["wsat"]
  }
  h <- 1e-6
  derivative <- (one_step_wsat(soil, rho_c, state["wsat"] + h,
                               density_factor, published_fc) -
                 one_step_wsat(soil, rho_c, state["wsat"] - h,
                               density_factor, published_fc)) / (2 * h)
  c(state, iterations = iterations, map_derivative = derivative)
}

# Add the prescribed saturation only as an initial value for the fixed-point audit.
soils$wsat_par <- vapply(soil_lines[seq_len(nrow(soils))], extract_number,
                         numeric(1), key = "w_sat")

# A 1 kg C m-3 interval resolves the broad response while keeping this audit
# practical on login nodes. Exact equation boundaries are evaluated separately.
rho_grid <- seq(0, max_som_density, by = 1000)
sweep_rows <- vector("list", nrow(soils) * length(rho_grid))
k <- 1
for (i in seq_len(nrow(soils))) {
  soil <- soils[i, ]
  for (rho_c in rho_grid) {
    low <- solve_state(soil, rho_c, initial_wsat = 0.1)
    high <- solve_state(soil, rho_c, initial_wsat = 0.9)
    row <- as.data.frame(as.list(low))
    row$soil <- soil$name
    row$rho_c <- rho_c
    row$fixed_point_difference <- abs(low["wsat"] - high["wsat"])
    sweep_rows[[k]] <- row
    k <- k + 1
  }
}
sweep <- do.call(rbind, sweep_rows)
row.names(sweep) <- NULL
cat("Completed fixed-point sweep\n")
flush.console()

first_or_na <- function(x, condition) {
  selected <- x[condition]
  if (length(selected)) min(selected) else NA_real_
}

boundary_rows <- lapply(split(sweep, sweep$soil), function(x) {
  data.frame(
    soil = x$soil[1],
    om_cap_rho_kg_m3 = first_or_na(x$rho_c / 1000, x$om >= 8 - 1e-9),
    gap_clamp_starts_kg_m3 = first_or_na(x$rho_c / 1000, x$gap_clamped > 0),
    invalid_states = sum(x$valid == 0),
    max_iterations = max(x$iterations),
    max_abs_map_derivative = max(abs(x$map_derivative), na.rm = TRUE),
    max_fixed_point_difference = max(x$fixed_point_difference, na.rm = TRUE),
    min_wpwp = min(x$wpwp),
    max_wpwp = max(x$wpwp),
    min_wfc = min(x$wfc),
    max_wfc = max(x$wfc),
    min_wsat = min(x$wsat),
    max_wsat = max(x$wsat),
    min_Ks = min(x$Ks, na.rm = TRUE),
    max_Ks = max(x$Ks, na.rm = TRUE)
  )
})
boundary_summary <- do.call(rbind, boundary_rows)
row.names(boundary_summary) <- NULL

# Compare line 93 literally with the published Saxton-Rawls field-capacity equation.
formula_rows <- list()
k <- 1
for (i in seq_len(nrow(soils))) {
  soil <- soils[i, ]
  for (om in seq(0, 8, by = 0.05)) {
    original <- state_from_om(soil, om, 0, published_fc = FALSE)
    published <- state_from_om(soil, om, 0, published_fc = TRUE)
    formula_rows[[k]] <- data.frame(
      soil = soil$name,
      om = om,
      delta_wfc = original["wfc"] - published["wfc"],
      delta_wsat = original["wsat"] - published["wsat"],
      original_wfc = original["wfc"],
      published_wfc = published["wfc"],
      original_wsat = original["wsat"],
      published_wsat = published["wsat"]
    )
    k <- k + 1
  }
}
formula_comparison <- do.call(rbind, formula_rows)

# Emulate the observed equilsoil carbon-pool reduction (approximately 23%).
drop_ratio <- 0.77
drop_rho_grid <- seq(5000, max_som_density, by = 2500)
drop_rows <- list()
k <- 1
for (i in seq_len(nrow(soils))) {
  soil <- soils[i, ]
  for (rho_before in drop_rho_grid) {
    before <- solve_state(soil, rho_before)
    rho_after <- rho_before * drop_ratio
    om_after_one <- om_from_rho(rho_after, before["wsat"])
    after_one <- state_from_om(soil, om_after_one, rho_after)
    after_fixed <- solve_state(soil, rho_after, initial_wsat = before["wsat"])
    drop_rows[[k]] <- data.frame(
      soil = soil$name,
      rho_before_kg_m3 = rho_before / 1000,
      om_before = before["om"],
      om_after_one = after_one["om"],
      om_after_fixed = after_fixed["om"],
      delta_wpwp_pp = 100 * (after_one["wpwp"] - before["wpwp"]),
      delta_wfc_pp = 100 * (after_one["wfc"] - before["wfc"]),
      delta_wsat_pp = 100 * (after_one["wsat"] - before["wsat"]),
      delta_whc_pp = 100 * (after_one["whc"] - before["whc"]),
      delta_Ks_percent = 100 * (after_one["Ks"] / before["Ks"] - 1),
      delta_b = after_one["b"] - before["b"],
      delta_psi_sat_mm = after_one["psi_sat"] - before["psi_sat"],
      potential_excess_mm_per_m =
        max(0, (before["wsat"] - after_one["wsat"]) * 1000),
      final_minus_one_step_wsat_pp =
        100 * (after_fixed["wsat"] - after_one["wsat"])
    )
    k <- k + 1
  }
}
drop_sensitivity <- do.call(rbind, drop_rows)

# Tillage boundary sweep for the upper 0.2 m layer.
tillage_rows <- list()
k <- 1
for (i in seq_len(nrow(soils))) {
  soil <- soils[i, ]
  for (rho_c in seq(0, max_som_density, by = 2500)) {
    base <- solve_state(soil, rho_c)
    for (density_factor in c(0.667, 0.75, 0.9, 1)) {
      state <- state_from_om(soil, base["om"], rho_c, density_factor)
      tillage_rows[[k]] <- data.frame(
        soil = soil$name,
        rho_c_kg_m3 = rho_c / 1000,
        density_factor = density_factor,
        wpwp = unname(state["wpwp"]),
        wfc = unname(state["wfc"]),
        wsat = unname(state["wsat"]),
        Ks = unname(state["Ks"]),
        gap_clamped = unname(state["gap_clamped"]),
        valid = unname(state["valid"])
      )
      k <- k + 1
    }
  }
}
tillage_sweep <- do.call(rbind, tillage_rows)
cat("Completed boundary calculations\n")
flush.console()

write.csv(sweep, file.path(analysis_dir, "carbon_density_sweep.csv"),
          row.names = FALSE)
write.csv(boundary_summary, file.path(analysis_dir, "boundary_summary.csv"),
          row.names = FALSE)
write.csv(formula_comparison,
          file.path(analysis_dir, "field_capacity_formula_comparison.csv"),
          row.names = FALSE)
write.csv(drop_sensitivity,
          file.path(analysis_dir, "equilsoil_23pct_drop_sensitivity.csv"),
          row.names = FALSE)
write.csv(tillage_sweep, file.path(analysis_dir, "tillage_boundary_sweep.csv"),
          row.names = FALSE)
cat("Wrote tabular outputs\n")
flush.console()

selected_soils <- c("sand", "loam", "clay")
selected <- subset(sweep, soil %in% selected_soils)
selected$rho_c_kg_m3 <- selected$rho_c / 1000
selected$soil <- factor(selected$soil, levels = selected_soils)

p_om <- ggplot(selected, aes(rho_c_kg_m3, om, color = soil)) +
  geom_line(linewidth = 1.05) +
  geom_hline(yintercept = 8, linetype = "dashed", color = "#66717E") +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "A  Organic-matter driver", x = NULL,
       y = "om_layer (%)", color = "Texture") +
  theme_minimal(base_size = 11)

capacity_data <- reshape(
  selected[c("soil", "rho_c_kg_m3", "wpwp", "wfc", "wsat")],
  varying = c("wpwp", "wfc", "wsat"), v.names = "water_content",
  timevar = "property", times = c("wpwp", "wfc", "wsat"),
  direction = "long"
)
p_capacity <- ggplot(capacity_data,
                     aes(rho_c_kg_m3, water_content, color = property)) +
  geom_line(linewidth = 0.9) +
  facet_wrap(~soil, nrow = 1) +
  scale_color_manual(values = c("wpwp" = "#B24C63", "wfc" = "#D29332",
                                "wsat" = "#357C78")) +
  labs(title = "B  Original LPJmL water capacities", x = NULL,
       y = "Volumetric fraction", color = NULL) +
  theme_minimal(base_size = 11)

formula_selected <- subset(formula_comparison, soil %in% selected_soils)
formula_selected$soil <- factor(formula_selected$soil, levels = selected_soils)
p_formula <- ggplot(formula_selected, aes(om, 100 * delta_wfc, color = soil)) +
  geom_line(linewidth = 1.05) +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "C  Line 93 minus published field capacity",
       x = "Organic matter (%)", y = "Difference (percentage points)",
       color = "Texture") +
  theme_minimal(base_size = 11)

drop_selected <- subset(drop_sensitivity, soil %in% selected_soils)
drop_selected$soil <- factor(drop_selected$soil, levels = selected_soils)
p_drop <- ggplot(drop_selected,
                 aes(rho_before_kg_m3, potential_excess_mm_per_m,
                     color = soil)) +
  geom_line(linewidth = 1.05) +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "D  Capacity contraction after a 23% SOC drop",
       x = "Initial soil C density (kg C m-3)",
       y = "Potential excess at saturation (mm per m)", color = "Texture") +
  theme_minimal(base_size = 11)

figure <- (p_om / p_capacity / (p_formula | p_drop)) +
  plot_annotation(
    title = "Original LPJmL pedotransfer sensitivity and boundaries",
    subtitle = paste(
      "Exact implementation in pedotransfer_orig.c;",
      "carbon-density sweep over all non-rock soil classes"
    ),
    caption = paste(
      "The 23% drop approximates the global SOM-pool reduction at the first",
      "equilsoil call. Tillage is excluded from panels A-D and audited separately."
    ),
    theme = theme(
      plot.title = element_text(face = "bold", size = 18),
      plot.subtitle = element_text(size = 11, color = "#52606D"),
      plot.caption = element_text(size = 9, color = "#66717E", hjust = 0)
    )
  )
ggsave(file.path(figure_dir, "pedotransfer_orig_sensitivity.png"), figure,
       width = 13.5, height = 12, dpi = 180, bg = "white")
ggsave(file.path(figure_dir, "pedotransfer_orig_sensitivity.pdf"), figure,
       width = 13.5, height = 12, device = cairo_pdf, bg = "white")

p_b <- ggplot(selected, aes(rho_c_kg_m3, b, color = soil)) +
  geom_line(linewidth = 1.05) +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "A  Mixed Clapp-Hornberger exponent", x = NULL,
       y = "b", color = "Texture") +
  theme_minimal(base_size = 11)

p_psi <- ggplot(selected, aes(rho_c_kg_m3, psi_sat, color = soil)) +
  geom_line(linewidth = 1.05) +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "B  Mixed saturated suction", x = NULL,
       y = "psi_sat (mm)", color = "Texture") +
  theme_minimal(base_size = 11)

p_ks <- ggplot(selected, aes(rho_c_kg_m3, Ks, color = soil)) +
  geom_line(linewidth = 1.05) +
  scale_color_manual(values = c("sand" = "#C96A45", "loam" = "#2A8C82",
                                "clay" = "#526DA4")) +
  labs(title = "C  Saturated hydraulic conductivity", x = NULL,
       y = "Ks (mm h-1)", color = "Texture") +
  theme_minimal(base_size = 11)

tillage_selected <- subset(tillage_sweep, soil %in% selected_soils)
tillage_selected$soil <- factor(tillage_selected$soil, levels = selected_soils)
tillage_selected$density_factor <- factor(tillage_selected$density_factor)
p_tillage <- ggplot(tillage_selected,
                    aes(rho_c_kg_m3, 100 * wsat, color = density_factor)) +
  geom_line(linewidth = 0.9) +
  facet_wrap(~soil, nrow = 1) +
  scale_color_manual(values = c("0.667" = "#B24C63", "0.75" = "#D29332",
                                "0.9" = "#357C78", "1" = "#526DA4")) +
  labs(title = "D  Top-layer density adjustment", x = "Soil C density (kg C m-3)",
       y = "Saturation (volume %)", color = "Density factor") +
  theme_minimal(base_size = 11)

supplement <- (p_b | p_psi) / (p_ks | p_tillage) +
  plot_annotation(
    title = "Original LPJmL pedotransfer: downstream hydraulic branches",
    subtitle = paste(
      "Linear axes throughout. b and psi_sat continue changing after",
      "the 8% organic-matter cap until f_sc reaches one at 130 kg C m-3."
    ),
    caption = paste(
      "The density adjustment applies only to layer indices below NTILLLAYER",
      "(currently the uppermost soil layer)."
    ),
    theme = theme(
      plot.title = element_text(face = "bold", size = 18),
      plot.subtitle = element_text(size = 11, color = "#52606D"),
      plot.caption = element_text(size = 9, color = "#66717E", hjust = 0)
    )
  )
ggsave(file.path(figure_dir, "pedotransfer_orig_hydraulic_branches.png"),
       supplement, width = 13.5, height = 9.5, dpi = 180, bg = "white")
ggsave(file.path(figure_dir, "pedotransfer_orig_hydraulic_branches.pdf"),
       supplement, width = 13.5, height = 9.5, device = cairo_pdf, bg = "white")

cat("Soil classes:", nrow(soils), "\n")
cat("Invalid fixed-point states:", sum(sweep$valid == 0), "\n")
cat("Maximum fixed-point start dependence:",
    max(sweep$fixed_point_difference), "\n")
cat("Maximum absolute map derivative:",
    max(abs(sweep$map_derivative), na.rm = TRUE), "\n")
cat("OM-cap carbon-density range (kg C m-3):",
    range(boundary_summary$om_cap_rho_kg_m3, na.rm = TRUE), "\n")
cat("Maximum line-93 field-capacity difference (percentage points):",
    100 * max(formula_comparison$delta_wfc), "\n")
cat("Maximum potential excess after 23% SOC drop (mm per m):",
    max(drop_sensitivity$potential_excess_mm_per_m), "\n")
cat("Invalid tillage states:", sum(tillage_sweep$valid == 0), "\n")

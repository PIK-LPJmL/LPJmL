#!/usr/bin/env Rscript

# Diagnostic reproduction of the non-tillage branch of src/soil/pedotransfer.c.
# It isolates how a step in layer SOC changes hydraulic and thermal properties.

mineral_dens <- 2700
max_som_dens <- 130000
psi_som <- 10.3
b_som <- 2.7
denominator <- 3.81671282562382
epsilon <- 1e-12

textures <- data.frame(
  name = c("clay", "loam", "sandy loam"),
  sand = c(0.22, 0.43, 0.58),
  clay = c(0.54, 0.18, 0.10),
  psi_sat = c(467.7, 354.8, 141.3),
  b = c(11.4, 5.39, 4.9),
  stringsAsFactors = FALSE
)

pedotransfer_c_current <- function(soc, depth, sand, clay, psi_sat_soil,
                                   b_soil, wsat_old) {
  # Lines 79-83: wsat_old is deliberately the value from the previous call.
  om_layer <- 2 * (soc / ((1 - wsat_old) * mineral_dens * depth)) * 100
  om_layer <- min(8, max(0, om_layer))

  wpwpt <- -0.024 * sand + 0.487 * clay + 0.006 * om_layer +
    0.005 * sand * om_layer - 0.013 * clay * om_layer +
    0.068 * sand * clay + 0.031
  wpwp <- wpwpt + (0.14 * wpwpt - 0.02)

  ws33t <- 0.278 * sand + 0.034 * clay + 0.022 * om_layer -
    0.018 * sand * om_layer - 0.027 * clay * om_layer -
    0.584 * sand * clay + 0.078
  ws33 <- ws33t + (0.636 * ws33t - 0.107)

  wfct <- -0.251 * sand + 0.195 * clay + 0.011 * om_layer +
    0.006 * sand * om_layer - 0.027 * clay * om_layer +
    0.452 * sand * clay + 0.299
  wfc <- wfct + (1.283 * wfct)^2 - 0.374 * wfct - 0.015
  wsat <- wfc + ws33 - 0.097 * sand + 0.043

  f_sc <- min(1, max(0, (soc / (depth / 1000)) / max_som_dens))
  psi_sat <- (1 - f_sc) * psi_sat_soil + psi_som * f_sc
  b <- (1 - f_sc) * b_soil + b_som * f_sc

  if (wsat - wfc < 0.05)
    wfc <- wsat - 0.05

  beta_soil <- -2.655 / log10(wfc / wsat)
  whc <- wfc - wpwp
  lambda <- log(wfc / wpwp) / denominator
  Ks <- 1930 * (wsat - wfc)^(3 - lambda)
  bulkdens <- (1 - wsat) * mineral_dens
  k_dry <- (0.135 * bulkdens + 64.7) /
    (mineral_dens - 0.947 * bulkdens)

  c(om = om_layer, wpwp = wpwp, wfc = wfc, wsat = wsat,
    whc = whc, Ks = Ks, beta_soil = beta_soil,
    psi_sat = psi_sat, b = b, bulkdens = bulkdens, k_dry = k_dry)
}

pedotransfer_repeated_ai <- function(soc, depth, texture, wsat_start = 0.468,
                                     tolerance = 1e-10, max_calls = 50,
                                     damping = 0.5) {
  wsat_old <- wsat_start
  for (call in seq_len(max_calls)) {
    ans <- pedotransfer_c_current(
      soc, depth, texture$sand, texture$clay,
      texture$psi_sat, texture$b, wsat_old
    )
    if (abs(ans[["wsat"]] - wsat_old) < tolerance)
      break
    wsat_old <- damping * wsat_old + (1 - damping) * ans[["wsat"]]
  }
  c(ans, calls = call)
}

thermal_properties_ai <- function(wsat, k_dry, depth, water_ice_mm) {
  retained_water_ice <- min(water_ice_mm, wsat * depth)
  excess_water_ice <- max(0, water_ice_mm - retained_water_ice)
  sat <- retained_water_ice / (wsat * depth)
  por <- wsat
  tmp <- 0.90308998699 * (1 - por)
  lambda_sat_frozen <- 10^(tmp + 0.34242268082 * por)
  lambda_sat_unfrozen <- 10^(tmp - 0.24412514432 * por)
  ke_frozen <- sat
  ke_unfrozen <- if (sat < 0.1) 0 else log10(sat) + 1

  c(saturation = sat, excess_water_ice = excess_water_ice,
    lambda_frozen = (lambda_sat_frozen - k_dry) * ke_frozen + k_dry,
    lambda_unfrozen =
      (lambda_sat_unfrozen - k_dry) * ke_unfrozen + k_dry)
}

evaluate_texture <- function(texture, density, depth, water_ice_mm,
                             wsat_start = 0.468) {
  # kg C m-3 * mm is numerically g C m-2.
  soc <- density * depth
  one <- pedotransfer_c_current(
    soc, depth, texture$sand, texture$clay,
    texture$psi_sat, texture$b, wsat_start
  )
  repeated <- pedotransfer_repeated_ai(soc, depth, texture, wsat_start)
  thermal <- thermal_properties_ai(
    repeated[["wsat"]], repeated[["k_dry"]], depth, water_ice_mm
  )
  repeated_values <- repeated[setdiff(names(repeated), "calls")]
  c(density = density, soc = soc, repeated_values,
    immediate_wsat = one[["wsat"]], calls = repeated[["calls"]], thermal)
}

args <- commandArgs(trailingOnly = TRUE)
pdf_file <- if (length(args) >= 1) args[[1]] else "scripts/pedotransfer_ai.pdf"
soc_before <- if (length(args) >= 2) as.numeric(args[[2]]) else 60
soc_after <- if (length(args) >= 3) as.numeric(args[[3]]) else 30
depth <- if (length(args) >= 4) as.numeric(args[[4]]) else 200
water_ice_mm <- if (length(args) >= 5) as.numeric(args[[5]]) else 80
if (!all(is.finite(c(soc_before, soc_after, depth, water_ice_mm))) ||
    depth <= 0 || water_ice_mm < 0)
  stop("Usage: pedotransfer_ai.R [pdf] [SOC-before kg/m3] [SOC-after kg/m3] [depth mm] [water+ice mm]")
density_grid <- seq(0, 130, length.out = 261)

for (i in seq_len(nrow(textures))) {
  texture <- textures[i, ]
  for (density in c(0, 30, 60, 130)) {
    solutions <- vapply(c(0.30, 0.468, 0.70), function(wsat_start) {
      pedotransfer_repeated_ai(
        density * depth, depth, texture, wsat_start
      )[["wsat"]]
    }, numeric(1))
    if (diff(range(solutions)) > 1e-8)
      stop("Pedotransfer iteration depends on initial wsat")
  }
}

results <- do.call(rbind, lapply(seq_len(nrow(textures)), function(i) {
  texture <- textures[i, ]
  values <- t(vapply(
    density_grid,
    function(density) evaluate_texture(texture, density, depth, water_ice_mm),
    numeric(19)
  ))
  data.frame(texture = texture$name, values, check.names = FALSE)
}))

step_table <- do.call(rbind, lapply(seq_len(nrow(textures)), function(i) {
  texture <- textures[i, ]
  before <- evaluate_texture(texture, soc_before, depth, water_ice_mm)
  after <- evaluate_texture(texture, soc_after, depth, water_ice_mm,
                            wsat_start = before[["wsat"]])
  vars <- c("om", "wpwp", "wfc", "wsat", "whc", "Ks", "psi_sat", "b",
            "k_dry", "saturation", "excess_water_ice",
            "lambda_frozen", "lambda_unfrozen")
  data.frame(
    texture = texture$name,
    variable = vars,
    before = before[vars],
    after = after[vars],
    change_percent = 100 * (after[vars] / before[vars] - 1),
    row.names = NULL
  )
}))

cat("pedotransfer_ai: current C equations, non-tillage branch\n")
cat(sprintf("Layer depth: %g mm; fixed water+ice: %g mm\n", depth, water_ice_mm))
cat(sprintf("SOC density step: %g -> %g kg C m-3\n\n", soc_before, soc_after))
print(step_table, digits = 5, row.names = FALSE)

pdf(pdf_file, width = 11, height = 8.5, onefile = TRUE)
old_par <- par(no.readonly = TRUE)
on.exit({par(old_par); dev.off()}, add = TRUE)

plot_variables <- c("om", "wpwp", "wfc", "wsat", "whc", "Ks")
plot_labels <- c("Organic matter (%)", "Wilting point", "Field capacity",
                 "Saturation water content", "Available water capacity",
                 "Hydraulic conductivity Ks")
par(mfrow = c(2, 3), mar = c(4.2, 4.4, 2.5, 1),
    oma = c(0, 0, 2.5, 0), las = 1)
cols <- c("#0072B2", "#D55E00", "#009E73")
for (j in seq_along(plot_variables)) {
  variable <- plot_variables[[j]]
  ylim <- range(results[[variable]], finite = TRUE)
  plot(NA, xlim = range(density_grid), ylim = ylim,
       xlab = expression("SOC density (kg C " * m^{-3} * ")"),
       ylab = plot_labels[[j]], main = variable)
  for (i in seq_len(nrow(textures))) {
    use <- results$texture == textures$name[[i]]
    lines(results$density[use], results[[variable]][use],
          col = cols[[i]], lwd = 2)
  }
  abline(v = c(soc_before, soc_after), lty = c(2, 3), col = "grey35")
  if (j == 1)
    legend("bottomright", textures$name, col = cols, lwd = 2, bty = "n")
}
mtext("Current LPJmL pedotransfer response to layer SOC", outer = TRUE,
      line = 0.5, cex = 1.2)

plot_variables <- c("psi_sat", "b", "k_dry", "saturation",
                    "lambda_frozen", "lambda_unfrozen")
plot_labels <- c("Saturated suction (mm)", "Clapp-Hornberger b",
                 "Dry conductivity", "Water+ice / pore volume",
                 "Frozen thermal conductivity", "Unfrozen thermal conductivity")
par(mfrow = c(2, 3), mar = c(4.2, 4.4, 2.5, 1),
    oma = c(0, 0, 2.5, 0), las = 1)
for (j in seq_along(plot_variables)) {
  variable <- plot_variables[[j]]
  ylim <- range(results[[variable]], finite = TRUE)
  plot(NA, xlim = range(density_grid), ylim = ylim,
       xlab = expression("SOC density (kg C " * m^{-3} * ")"),
       ylab = plot_labels[[j]], main = variable)
  for (i in seq_len(nrow(textures))) {
    use <- results$texture == textures$name[[i]]
    lines(results$density[use], results[[variable]][use],
          col = cols[[i]], lwd = 2)
  }
  abline(v = c(soc_before, soc_after), lty = c(2, 3), col = "grey35")
  if (j == 1)
    legend("topright", textures$name, col = cols, lwd = 2, bty = "n")
}
mtext("Downstream hydraulic and thermal properties", outer = TRUE,
      line = 0.5, cex = 1.2)

loam <- textures[textures$name == "loam", ]
before_state <- pedotransfer_repeated_ai(soc_before * depth, depth, loam)
n_calls <- 20
after_wsat <- after_om <- numeric(n_calls + 1)
after_wsat[[1]] <- before_state[["wsat"]]
after_om[[1]] <- pedotransfer_c_current(
  soc_after * depth, depth, loam$sand, loam$clay,
  loam$psi_sat, loam$b, after_wsat[[1]]
)[["om"]]
for (i in seq_len(n_calls)) {
  state <- pedotransfer_c_current(
    soc_after * depth, depth, loam$sand, loam$clay,
    loam$psi_sat, loam$b, after_wsat[[i]]
  )
  after_wsat[[i + 1]] <- state[["wsat"]]
  after_om[[i + 1]] <- state[["om"]]
}
after_state <- pedotransfer_repeated_ai(
  soc_after * depth, depth, loam, before_state[["wsat"]]
)
par(mfrow = c(1, 2), mar = c(4.5, 4.5, 3, 1),
    oma = c(0, 0, 2.5, 0), las = 1)
plot(0:n_calls, after_wsat, type = "o", pch = 16, lwd = 2,
     col = cols[[2]], xlab = "pedotransfer call after SOC change",
     ylab = "wsat", main = "Porosity response")
abline(h = before_state[["wsat"]], lty = 2, col = cols[[1]])
abline(h = after_state[["wsat"]], lty = 3, col = "grey25")
legend("right", c("after SOC change", "before level", "new stable level"),
       col = c(cols[[2]], cols[[1]], "grey25"), lty = c(1, 2, 3),
       pch = c(16, NA, NA), bty = "n")
plot(0:n_calls, after_om, type = "o", pch = 16, lwd = 2,
     col = cols[[3]], xlab = "pedotransfer call after SOC change",
     ylab = "organic matter (%)", main = "Line 79 response")
abline(h = 8, lty = 2, col = "grey35")
mtext(sprintf("Loam response to SOC change from %g to %g kg C m-3",
              soc_before, soc_after),
      outer = TRUE, line = 0.5, cex = 1.2)

dev.off()
on.exit(NULL, add = FALSE)
cat(sprintf("\nWrote %s\n", pdf_file))

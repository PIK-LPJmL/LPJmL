#!/usr/bin/env Rscript

# Standalone diagnostic for src/soil/getrootdist.c and a thaw-limited
# belowground-litter distribution. Uses only base R.

soil_depth <- c(200, 300, 500, 1000, 1000) # LPJmL root layers (mm)
full_soil_depth <- 13000                    # includes the bottom bedrock layer
beta_root <- 0.95                           # boreal tree example
soc_k <- 0.28670                            # boreal tree example
epsilon <- 1e-10

layer_bottom <- cumsum(soil_depth)
layer_top <- c(0, head(layer_bottom, -1))
layer_name <- paste0(layer_top, "-", layer_bottom, " mm")

make_rootdist <- function(beta, depth) {
  bottom <- cumsum(depth)
  total_roots <- 1 - beta^(tail(bottom, 1) / 10)
  cumulative <- 1 - beta^(bottom / 10)
  diff(c(0, cumulative)) / total_roots
}

make_socfraction <- function(soc_k, depth) {
  bottom <- cumsum(depth)
  top <- c(0, head(bottom, -1))
  mid <- top + depth / 2
  cumulative <- 10^(soc_k * log10(mid / tail(mid, 1)))
  diff(c(0, cumulative))
}

# Literal translation of the current C behavior, including line 55:
# rootdist_n[l-1] += rootdist_n[l-1] + redistribution.
getrootdist_c_current <- function(rootdist, mean_maxthaw, depth = soil_depth,
                                  profile_depth = full_soil_depth) {
  root_u <- 0
  layer <- 0
  rootdist_n <- rootdist

  if (profile_depth > mean_maxthaw && mean_maxthaw > epsilon) {
    crossing_layer <- NA_integer_

    for (l in seq_along(rootdist)) {
      layer <- layer + depth[l]
      root_u <- root_u + rootdist[l]
      freeze_depth <- layer - mean_maxthaw

      if (freeze_depth > 0) {
        thaw_depth <- depth[l] - freeze_depth
        rootdist_n[l] <- thaw_depth / depth[l] * rootdist[l]
        root_nu <- rootdist[l] - rootdist_n[l]
        root_u <- root_u - root_nu
        crossing_layer <- l
        break
      } else {
        thaw_depth <- depth[l]
      }
    }

    # This also reproduces the C behavior when thaw is below the 13 m profile
    # bottom but deeper than all five root layers.
    if (is.na(crossing_layer)) {
      l <- length(rootdist)
    } else {
      l <- crossing_layer
      if (l < length(rootdist)) {
        rootdist_n[(l + 1):length(rootdist)] <- 0
      }
    }

    layer <- thaw_depth
    if (l > 1) {
      for (i in seq.int(l - 1, 1)) {
        layer <- layer + depth[i]
      }
    }

    # Current getrootdist.c:55, including the duplicated rootdist_n[l].
    rootdist_n[l] <- rootdist_n[l] + rootdist_n[l] +
      (1 - root_u) * thaw_depth / layer

    if (l > 1) {
      for (i in seq.int(l - 1, 1)) {
        rootdist_n[i] <- rootdist_n[i] +
          (1 - root_u) * depth[i] / layer
      }
    }
  }

  rootdist_n
}

# Same translation with only the proposed correction to getrootdist.c:55.
getrootdist_ai <- function(rootdist, mean_maxthaw, depth = soil_depth,
                           profile_depth = full_soil_depth) {
  root_u <- 0
  layer <- 0
  rootdist_n <- rootdist

  if (profile_depth > mean_maxthaw && mean_maxthaw > epsilon) {
    crossing_layer <- NA_integer_

    for (l in seq_along(rootdist)) {
      layer <- layer + depth[l]
      root_u <- root_u + rootdist[l]
      freeze_depth <- layer - mean_maxthaw

      if (freeze_depth > 0) {
        thaw_depth <- depth[l] - freeze_depth
        rootdist_n[l] <- thaw_depth / depth[l] * rootdist[l]
        root_nu <- rootdist[l] - rootdist_n[l]
        root_u <- root_u - root_nu
        crossing_layer <- l
        break
      } else {
        thaw_depth <- depth[l]
      }
    }

    if (is.na(crossing_layer)) {
      l <- length(rootdist)
    } else {
      l <- crossing_layer
      if (l < length(rootdist)) {
        rootdist_n[(l + 1):length(rootdist)] <- 0
      }
    }

    layer <- thaw_depth
    if (l > 1) {
      for (i in seq.int(l - 1, 1)) {
        layer <- layer + depth[i]
      }
    }

    # Proposed getrootdist.c:55: remove the duplicated rootdist_n[l].
    rootdist_n[l] <- rootdist_n[l] +
      (1 - root_u) * thaw_depth / layer

    if (l > 1) {
      for (i in seq.int(l - 1, 1)) {
        rootdist_n[i] <- rootdist_n[i] +
          (1 - root_u) * depth[i] / layer
      }
    }
  }

  rootdist_n
}

# Proposed background-litter placement. Static socfraction below the long-term
# active layer is moved into the deepest accessible layer. This represents the
# requested "layer above" behavior without introducing layer-specific litter
# pools into LPJmL.
bg_litter_fraction_ai <- function(socfraction, mean_maxthaw,
                                  depth = soil_depth) {
  if (mean_maxthaw <= epsilon || mean_maxthaw >= sum(depth)) {
    return(socfraction)
  }

  bottom <- cumsum(depth)
  top <- c(0, head(bottom, -1))
  active_fraction <- pmax(0, pmin(1, (mean_maxthaw - top) / depth))
  placed <- socfraction * active_fraction
  deepest_active <- max(which(active_fraction > 0))
  placed[deepest_active] <- placed[deepest_active] + (1 - sum(placed))
  placed
}

# Daily decomposition accessibility relative to the long-term placement depth.
# These weights are deliberately not renormalized: a temporarily frozen part
# of the placed litter must not be made available in another layer.
bg_decomp_weight_ai <- function(placed_fraction, daily_thaw_depth,
                                placement_depth, depth = soil_depth) {
  bottom <- cumsum(depth)
  top <- c(0, head(bottom, -1))
  placed_thickness <- pmax(0, pmin(bottom, placement_depth) - top)
  daily_thickness <- pmax(0, pmin(bottom, daily_thaw_depth) - top)
  accessibility <- ifelse(
    placed_thickness > epsilon,
    pmin(1, daily_thickness / placed_thickness),
    0
  )
  placed_fraction * accessibility
}

rootdist <- make_rootdist(beta_root, soil_depth)
socfraction <- make_socfraction(soc_k, soil_depth)
thaw_grid <- seq(25, 4000, by = 25)
root_current <- t(vapply(
  thaw_grid, function(x) getrootdist_c_current(rootdist, x), rootdist
))
root_ai <- t(vapply(
  thaw_grid, function(x) getrootdist_ai(rootdist, x), rootdist
))

check_grid <- seq(25, sum(soil_depth), by = 25)
stopifnot(
  abs(sum(rootdist) - 1) < 1e-12,
  abs(sum(socfraction) - 1) < 1e-12,
  all(abs(vapply(check_grid, function(x) {
    sum(getrootdist_ai(rootdist, x))
  }, numeric(1)) - 1) < 1e-12),
  all(abs(vapply(check_grid, function(x) {
    sum(bg_litter_fraction_ai(socfraction, x))
  }, numeric(1)) - 1) < 1e-12),
  all(abs(vapply(check_grid, function(x) {
    placed <- bg_litter_fraction_ai(socfraction, x)
    sum(bg_decomp_weight_ai(placed, x, x))
  }, numeric(1)) - 1) < 1e-12)
)

selected_thaw <- c(200, 500, 800, 1500, 3000, 4000)
summary_table <- do.call(rbind, lapply(selected_thaw, function(x) {
  current <- getrootdist_c_current(rootdist, x)
  proposed <- getrootdist_ai(rootdist, x)
  data.frame(
    mean_maxthaw_mm = x,
    current_sum = sum(current),
    proposed_sum = sum(proposed),
    current_deepest = tail(current, 1),
    proposed_deepest = tail(proposed, 1)
  )
}))

cat("Base root distribution (beta_root =", beta_root, "):\n")
print(setNames(rootdist, layer_name), digits = 5)
cat("\nBase socfraction (soc_k =", soc_k, "):\n")
print(setNames(socfraction, layer_name), digits = 5)
cat("\nConservation check:\n")
print(summary_table, row.names = FALSE, digits = 6)

args <- commandArgs(trailingOnly = TRUE)
output_file <- if (length(args)) args[1] else "getrootdist_ai.pdf"
pdf(output_file, width = 11, height = 8.5)

old_par <- par(no.readonly = TRUE)
par(mfrow = c(2, 2), mar = c(4.2, 4.4, 2.5, 1), las = 1)

plot(thaw_grid, rowSums(root_current), type = "l", lwd = 2,
     col = "#C43C39", ylim = range(c(1, rowSums(root_current))),
     xlab = "Mean maximum thaw depth (mm)",
     ylab = "Sum of root fractions", main = "Conservation")
lines(thaw_grid, rowSums(root_ai), lwd = 2, col = "#007C78")
abline(h = 1, lty = 3)
abline(v = sum(soil_depth), lty = 3, col = "grey45")
legend("topright", c("Current C", "getrootdist_ai"), lwd = 2,
       col = c("#C43C39", "#007C78"), bty = "n")

matplot(thaw_grid, root_current, type = "l", lty = 1, lwd = 2,
        col = hcl.colors(length(rootdist), "Dark 3"),
        xlab = "Mean maximum thaw depth (mm)", ylab = "Root fraction",
        main = "Current C translation")
legend("right", layer_name, col = hcl.colors(length(rootdist), "Dark 3"),
       lty = 1, lwd = 2, cex = 0.72, bty = "n")

matplot(thaw_grid, root_ai, type = "l", lty = 1, lwd = 2,
        col = hcl.colors(length(rootdist), "Dark 3"),
        xlab = "Mean maximum thaw depth (mm)", ylab = "Root fraction",
        main = "Corrected redistribution (_ai)")

example_thaw <- 800
barplot(rbind(
  original = rootdist,
  current_C = getrootdist_c_current(rootdist, example_thaw),
  proposed_ai = getrootdist_ai(rootdist, example_thaw)
), beside = TRUE, names.arg = seq_along(rootdist),
col = c("grey70", "#C43C39", "#007C78"),
xlab = "Root layer", ylab = "Root fraction",
main = paste("Comparison at", example_thaw, "mm"))
legend("topright", c("Original", "Current C", "Proposed _ai"),
       fill = c("grey70", "#C43C39", "#007C78"), cex = 0.8, bty = "n")

par(mfrow = c(2, 2), mar = c(4.2, 4.4, 2.5, 1), las = 1)
placement_depths <- c(400, 800, 1500)
placements <- cbind(
  original = socfraction,
  vapply(placement_depths, function(x) {
    bg_litter_fraction_ai(socfraction, x)
  }, socfraction)
)
colnames(placements)[-1] <- paste0(placement_depths, " mm")
barplot(t(placements), beside = TRUE, names.arg = seq_along(socfraction),
        col = c("grey70", "#E69F00", "#56B4E9", "#0072B2"),
        xlab = "Soil layer", ylab = "Background-litter fraction",
        main = "Long-term litter placement (_ai)")
legend("topright", colnames(placements),
       fill = c("grey70", "#E69F00", "#56B4E9", "#0072B2"),
       cex = 0.75, bty = "n")

daily_grid <- seq(0, sum(soil_depth), by = 25)
placement_depth <- 800
placement_800 <- bg_litter_fraction_ai(socfraction, placement_depth)
daily_weights <- t(vapply(daily_grid, function(x) {
  bg_decomp_weight_ai(placement_800, x, placement_depth)
}, placement_800))
plot(daily_grid, rowSums(daily_weights), type = "l", lwd = 2,
     col = "#007C78", ylim = c(0, 1),
     xlab = "Current daily thaw depth (mm)",
     ylab = "Accessible litter fraction",
     main = "No daily renormalization")
abline(h = 1, lty = 3)
abline(v = placement_depth, lty = 3, col = "grey45")

matplot(daily_grid, daily_weights, type = "l", lty = 1, lwd = 2,
        col = hcl.colors(length(rootdist), "Dark 3"),
        xlab = "Current daily thaw depth (mm)",
        ylab = "Effective decomposition weight",
        main = "Layer weights; placement depth = 800 mm")
legend("right", layer_name, col = hcl.colors(length(rootdist), "Dark 3"),
       lty = 1, lwd = 2, cex = 0.72, bty = "n")

barplot(rbind(
  static_socfraction = socfraction,
  placed_ai = placement_800,
  thaw_300 = bg_decomp_weight_ai(placement_800, 300, placement_depth),
  thaw_600 = bg_decomp_weight_ai(placement_800, 600, placement_depth),
  thaw_800 = bg_decomp_weight_ai(placement_800, 800, placement_depth)
), beside = TRUE, names.arg = seq_along(socfraction),
col = c("grey70", "#007C78", "#E69F00", "#56B4E9", "#0072B2"),
xlab = "Soil layer", ylab = "Fraction / effective weight",
main = "Placement and seasonal accessibility")
legend("topright", c("Static", "Placed _ai", "Thaw 300", "Thaw 600", "Thaw 800"),
       fill = c("grey70", "#007C78", "#E69F00", "#56B4E9", "#0072B2"),
       cex = 0.72, bty = "n")

par(old_par)
dev.off()
cat("\nWrote plots to", normalizePath(output_file, mustWork = FALSE), "\n")

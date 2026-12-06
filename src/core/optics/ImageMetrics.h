// How closely a calculated irradiance reproduces a target (REQ-CHAT-20261206-003, RES-COPT-019).
//
// The result R is first scaled to the target's total (R' = R * sum T / sum R): the comparison is of
// the distribution, the efficiency is measured separately. Then
//   ncc          Pearson's correlation of R' and T (1: the same pattern)
//   rmse         sqrt(mean (R' - T)^2) as a fraction of T's peak
//   psnr         20 log10(peak T / rms error), dB
//   ssim         the structural similarity of Wang et al. (IEEE TIP 13(4), 2004): Gaussian window
//                sigma 1.5 cells, C1 = (0.01 peak)^2, C2 = (0.03 peak)^2
//   maskPower    the fraction of R on the target's lit cells (the mask); targetMaskPower is the
//                target's own, the most a perfect result reaches
//   contrast     mean R on the lit cells / mean R on the others (targetContrast: the target's)
#pragma once
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>
#include <vector>

namespace resonant::optics {

struct ImageComparison {
    double ncc = 0, rmse = 0, psnr = 0, ssim = 0;
    double maskPower = 0, targetMaskPower = 0;
    double contrast = 0, targetContrast = 0;
    nlohmann::json toJson() const;
};

// `mask` may be empty (no mask metrics). Both rasters have the same grid.
ImageComparison compareImages(const Raster& result, const Raster& target, const std::vector<unsigned char>& mask = {});
// R' - T (R scaled to T's total), for the difference map.
Raster differenceMap(const Raster& result, const Raster& target);

}  // namespace resonant::optics

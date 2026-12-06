// Colour from spectral irradiance (REQ-CHAT-20261206-004, RES-COPT-023): what a person would see
// of a multispectral result.
//
// The CIE 1931 2-degree colour-matching functions are the multi-lobe Gaussian fit of Wyman, Sloan
// and Shirley ("Simple analytic approximations to the CIE XYZ colour matching functions", JCGT 2(2),
// 2013), within about 1% of the tabulated functions over 380-780 nm. Tristimulus values go to
// linear sRGB (IEC 61966-2-1, D65 primaries). Monochromatic light lies outside the sRGB gamut:
// a colour with a negative component is desaturated (equal parts of every primary added) until
// none is negative, which keeps its hue as near as sRGB allows. The picture is white-balanced to
// the source's own spectrum, so that unaltered source light is shown white (a source of one line
// is outside the gamut and is not balanced).
//
// This is a display of a geometric-optics result (a sum of rays' powers by wavelength); it claims
// nothing about interference or coherent colour mixing.
#pragma once
#include "optics/ImageFile.h"
#include "optics/Irradiance.h"
#include "optics/OpticalSpectrum.h"
#include "optics/VectorRaster.h"

#include <array>
#include <string>
#include <vector>

namespace resonant::optics {

using Xyz = std::array<double, 3>;
using Rgb = std::array<double, 3>;

// The colour-matching functions at a wavelength (m).
Xyz colourMatching(double wavelength);
// Their mean over a wavelength band (m), as if its power were spread evenly across it.
Xyz colourMatchingBand(double from, double to);
// The tristimulus values of a spectrum of unit power.
Xyz spectrumXyz(const Spectrum& spectrum);
// Linear sRGB of tristimulus values, and the gamut mapping described above.
Rgb linearSrgb(const Xyz& xyz);
Rgb intoGamut(const Rgb& rgb);

// A colour picture of a map recorded in wavelength bands: each band's power per cell weighted by
// the band's mean colour-matching functions, white-balanced to `white` (the source's XYZ), scaled
// so that the brightest cell's largest component is 1. Linear light, row 0 at the bottom.
ColorImage colourPicture(const IrradianceMap& map, const Xyz& white);
// The same from separate monochromatic rasters (power per cell) at their wavelengths.
ColorImage colourPicture(const std::vector<Raster>& rasters, const std::vector<double>& wavelengths, const Xyz& white);

}  // namespace resonant::optics

// Colour from structure (REQ-CHAT-20261206-026, RES-LUMA-027, RES-WOPT-013, prompt §15 and Demo I):
// the diffractive designer's structural-colour goal. A patch of grating (period, orientation,
// profile, depth; a reflective coating or a transmissive material) or a free-standing thin film,
// lit by a broadband source (sunlight, a white LED, a halogen lamp; a laser line for contrast) and
// seen from given angles. The colour is computed from the patch's wavelength-dependent response:
//   grating    the engine's colour model (optics/StructuralColour): each order of the grating
//              equation carries the source's disc to the viewer with its scalar efficiency and the
//              coating's Fresnel reflectance, integrated over 380-780 nm with the CIE 1931
//              functions;
//   thin-film  the reflectance of a film between air half-spaces (a soap film) from the
//              electromagnetics domain's layered-media solution at the viewing angle (both
//              polarizations averaged), the source extended (a sky or a diffuser filling the mirror
//              direction).
// Nothing is painted: every swatch is the integral of a computed spectrum. A pigment that matches the
// colour at the design angles is shown beside it: a diffuse reflector looks the same from every
// angle; the structure does not.
//
// The grating's wave-engine cross-check samples one period of the relief on the designer's grid and
// propagates it (DiffractiveDesign's periodic simulation) at 550 nm: its orders against the
// efficiencies the colour model uses. Its relief and feasibility are those of that grating.
#pragma once

#include "DiffractiveDesign.h"

#include "optics/OpticalSpectrum.h"
#include "optics/StructuralColour.h"

#include <string>
#include <vector>

namespace lumaforge {

bool isColourGoal(const std::string& goal);
// The illuminants: id, label and the source model (idealized, with its spectrum's provenance).
struct ColourIlluminant {
    std::string id, label, model;
};
const std::vector<ColourIlluminant>& colourIlluminants();
resonant::Result<resonant::optics::Spectrum> illuminantSpectrum(const std::string& id);
// A new structural-colour design: an aluminium-coated sinusoidal grating of 1.2 µm, 120 nm deep,
// lit by the sun's spectrum from 30° through a 5° diffuser, seen from the normal.
DiffractiveDesign defaultColourDesign();
resonant::Status validateColour(const DiffractiveDesign& design);

// The response and colour seen with the light at `lightAngle` (on the −x side) and the viewer at
// `viewAngle` (on +x when positive), the surface turned by `tilt` about the y axis (towards +x).
resonant::Result<resonant::optics::ColourResponse> colourAt(const DiffractiveDesign& design, double lightAngle, double viewAngle,
                                                            double tilt = 0.0);
// The same patch with a pigment instead of the structure: a diffuse reflector whose reflectance is
// the structure's response at the design's angles scaled to a peak of 0.9 (the "printed" colour).
resonant::Result<resonant::optics::ColourResponse> matchedPigmentAt(const DiffractiveDesign& design, double lightAngle,
                                                                    double viewAngle, double tilt = 0.0);

// A surface of patches (a grating each, of its own period and orientation; the design's profile,
// depth and coating) as a colour picture, each patch's colour computed at the given angles. The
// patches fill a cols × rows grid, row 0 at the bottom; each patch is `cell` pixels a side. The
// rgb values are shown with one exposure for the whole picture: the brightest patch at 1.
struct ColourPatch {
    double period = 1.2e-6;
    double orientation = 0.0;
};
resonant::Result<DemoView> colourSurfaceView(const DiffractiveDesign& design, const std::vector<ColourPatch>& patches,
                                             std::size_t cols, double lightAngle, double viewAngle, double tilt, const std::string& id,
                                             const std::string& title, std::vector<resonant::optics::ColourResponse>* responses = nullptr);

// The grating as the designer's own structure (a custom linear grating at 550 nm, its phase depth
// from the relief depth), for the wave-engine cross-check, the relief and the feasibility.
resonant::Result<DiffractiveDesign> colourGratingDesign(const DiffractiveDesign& design);

// The goal's simulation (simulateDiffractive calls it).
resonant::Result<DiffractiveSimulation> simulateStructuralColour(const DiffractiveDesign& design, bool preview = false,
                                                                 resonant::compute::ThreadPool* pool = nullptr);

}  // namespace lumaforge

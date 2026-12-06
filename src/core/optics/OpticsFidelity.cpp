#include "optics/OpticsFidelity.h"

namespace resonant::optics {

const FidelityPreset& fidelityPreset(Fidelity fidelity)
{
    static const FidelityPreset preview{Fidelity::Preview, "preview", 100000, 64, 65, 20, 120};
    static const FidelityPreset standard{Fidelity::Standard, "standard", 1000000, 128, 129, 40, 240};
    static const FidelityPreset high{Fidelity::High, "high", 8000000, 256, 257, 80, 400};
    switch (fidelity) {
    case Fidelity::Preview: return preview;
    case Fidelity::Standard: return standard;
    case Fidelity::High: return high;
    }
    return standard;
}

std::optional<Fidelity> fidelityFromString(std::string_view text)
{
    if (text == "preview")
        return Fidelity::Preview;
    if (text == "standard")
        return Fidelity::Standard;
    if (text == "high")
        return Fidelity::High;
    return std::nullopt;
}

std::string toString(Fidelity fidelity)
{
    return fidelityPreset(fidelity).name;
}

}  // namespace resonant::optics

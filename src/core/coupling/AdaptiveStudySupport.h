#pragma once

// Helpers shared by the adaptive study kinds (REQ-CHAT-20261128-124): reading study fields
// with reasons, and the registration of each group of kinds.

#include "coupling/AdaptiveStudies.h"

#include <cmath>
#include <string>
#include <vector>
#include <stdexcept>

namespace resonant::coupling::adaptive {

// A JSON number that may be NaN or infinite (JSON has neither).
inline nlohmann::json number(double v)
{
    if (std::isnan(v))
        return nullptr;
    if (std::isinf(v))
        return v > 0 ? "inf" : "-inf";
    return v;
}

inline double numberAt(const nlohmann::json& o, const char* key, double fallback)
{
    const auto it = o.find(key);
    if (it == o.end() || it->is_null())
        return fallback;
    if (!it->is_number())
        throw std::runtime_error(std::string("'") + key + "' must be a number");
    return it->get<double>();
}

inline double required(const nlohmann::json& o, const char* key, const char* where)
{
    const auto it = o.find(key);
    if (it == o.end() || !it->is_number())
        throw std::runtime_error(std::string(where) + " needs the number '" + key + "'");
    return it->get<double>();
}

inline int integerAt(const nlohmann::json& o, const char* key, int fallback)
{
    const auto it = o.find(key);
    if (it == o.end() || it->is_null())
        return fallback;
    if (!it->is_number_integer())
        throw std::runtime_error(std::string("'") + key + "' must be a whole number");
    return it->get<int>();
}

inline void onlyKeys(const nlohmann::json& o, std::initializer_list<const char*> keys, const char* where)
{
    if (!o.is_object())
        throw std::runtime_error(std::string(where) + " must be an object");
    for (const auto& [key, value] : o.items()) {
        bool known = false;
        for (const char* k : keys)
            known = known || key == k;
        if (!known)
            throw std::runtime_error(std::string(where) + " has no field '" + key + "'");
    }
}

// A coordinate by name or index; null: the ground (-1).
int coordinateIndex(const oscillators::NonlinearNetwork& network, const nlohmann::json& reference, const char* what);
nlohmann::json coordinateName(const oscillators::NonlinearNetwork& network, int index);

// The setup every time-domain kind shares: the model, the initial state, the excitation on
// one coordinate, the duration, the samples and the solver, with `normalized` holding all of
// it with every default written out. `extraKeys` are the fields the kind adds itself.
struct TransientSetup {
    oscillators::NonlinearNetwork network;
    oscillators::NonlinearOptions options;
    dynamics::Excitation excitation;
    int coordinate = 0;
    bool convergence = false;
    int levels = 3;
    double tolerance = 1e-3;
    bool poincare = false;
    nlohmann::json normalized;
};
Result<TransientSetup> parseTransientSetup(const nlohmann::json& study, const char* kind, const char* defaultName, const std::vector<std::string>& extraKeys);

// The groups of kinds, each registered by the file that implements it.
void registerResponseStudyKinds(std::vector<AdaptiveStudyKind>& kinds);  // AdaptiveResponseStudies.cpp
void registerCouplingStudyKinds(std::vector<AdaptiveStudyKind>& kinds);  // AdaptiveCouplingStudies.cpp
void registerTrackingStudyKinds(std::vector<AdaptiveStudyKind>& kinds);  // AdaptiveTrackingStudies.cpp
void registerControlStudyKinds(std::vector<AdaptiveStudyKind>& kinds);   // AdaptiveControlStudies.cpp
void registerSystemStudyKinds(std::vector<AdaptiveStudyKind>& kinds);    // AdaptiveSystemStudies.cpp
void registerHarvesterStudyKinds(std::vector<AdaptiveStudyKind>& kinds); // AdaptiveHarvesterStudies.cpp
void registerReferenceStudyKinds(std::vector<AdaptiveStudyKind>& kinds); // AdaptiveReferenceStudy.cpp

}  // namespace resonant::coupling::adaptive

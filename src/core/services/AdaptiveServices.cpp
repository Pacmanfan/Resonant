// Adaptive-system studies as a service (REQ-CHAT-20261128-123, RES-ADS-006, ADR-000244).
#include "services/Services.h"

#include "coupling/AdaptiveStudies.h"

namespace resonant::services {

using nlohmann::json;

Outcome<json> AdaptiveSystemsService::describe(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::adaptiveCatalog();
}

Outcome<json> AdaptiveSystemsService::run(const CallContext& c, const json& study)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    if (Status s = coupling::validateAdaptiveStudy(study); !s)
        return invalid(s.message(), "study");
    auto r = coupling::runAdaptiveStudy(study, nullptr);
    if (!r)
        return invalid(r.message(), "study");
    return r.take();
}

}  // namespace resonant::services

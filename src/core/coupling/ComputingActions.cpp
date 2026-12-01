// Workflow and Demo Studio actions of physical computing (REQ-CHAT-20261128-152, RES-PHC-051).
#include "coupling/ComputingActions.h"

#include "computing/ComputingDesign.h"
#include "coupling/WorkflowActions.h"
#include "project/Project.h"

namespace resonant::coupling {

using nlohmann::json;

void registerComputingActions(automation::ActionRegistry& registry)
{
    registry.add({"computing.network-visibility", "computing",
                  "Show or hide the scene objects a physical computing design's network refers to (its nodes' and couplings' physicalRef)",
                  {{"design", "the id of a design kept in the project"}, {"device", "optional: one device of it"}, {"visible", "true or false"}},
                  {"objects"}},
                 [](automation::ActionContext& c, const json& p) -> Result<json> {
                     using R = Result<json>;
                     const std::string id = p.value("design", std::string()), device = p.value("device", std::string());
                     if (!p.contains("visible") || !p["visible"].is_boolean())
                         return R::failure("say whether the network is visible (true or false)");
                     const json w = c.project.extensions.value("physical-computing", json::object());
                     json found;
                     for (const json& d : w.value("designs", json::array()))
                         if (d.value("id", std::string()) == id)
                             found = d;
                     if (found.is_null())
                         return R::failure("the project has no physical computing design '" + id + "'");
                     auto design = computing::designFromJson(found);
                     if (!design)
                         return R::failure(design.message());
                     json changed = json::array();
                     for (const auto& dev : design.value().devices) {
                         if (!device.empty() && dev.identity.id != device)
                             continue;
                         std::vector<std::string> refs;
                         for (const auto& n : dev.network.nodes)
                             refs.push_back(n.physicalRef);
                         for (const auto& k : dev.network.couplings)
                             refs.push_back(k.physicalRef);
                         for (const auto& ref : refs) {
                             if (ref.empty())
                                 continue;
                             if (!findSceneObject(c.project, ref))
                                 return R::failure("the network refers to '" + ref + "', which is not in the scene");
                             if (Status s = changeSceneObject(c.project, ref, {{"visible", p["visible"].get<bool>()}}); !s)
                                 return R::failure(s.message());
                             changed.push_back(ref);
                         }
                     }
                     if (changed.empty())
                         return R::failure("the design's network refers to no scene object");
                     return json{{"objects", changed}};
                 });
}

}  // namespace resonant::coupling

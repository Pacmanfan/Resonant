#pragma once

// The catalog of physical computing (REQ-CHAT-20261128-143, RES-PHC-003, RES-PHC-006,
// ADR-000259): every kind a design may name - representations, operations, nodes, couplings,
// channel quantities, encodings, excitations, sensors, decodings, noise sources, uncertainty
// methods, reference methods, metrics, system-boundary components and backends - with its
// parameters (unit, range, whether required) and its status. A kind is "implemented" when the
// application executes it, "specified" when the data model accepts it and a later stage of the
// milestone executes it (the stage is named), and nothing else; a design that asks a backend to
// execute a specified kind is told so, never given a substitute.
//
// Later prompts extend the catalog (Prompt 37, REQ-CHAT-20261128-163..172: programmable
// geometries, material-state encodings, field-programmable networks); the design format does
// not change for a new kind.

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::computing {

// One parameter of a kind.
struct ParameterSpec {
    std::string name;
    std::string type = "quantity";   // quantity (a number with the unit below), integer, string, boolean, list (of numbers), object
    std::string unit = "1";          // SI unit of a quantity; values written in another unit of the same dimension are converted
    bool required = false;
    std::optional<double> minimum, maximum;  // in `unit`
    std::vector<std::string> choices;        // a string's allowed values
    std::string meaning;
};

struct KindSpec {
    std::string id, title, description;
    std::vector<ParameterSpec> parameters;
    std::string status = "specified";  // implemented, specified
    std::string stage;                 // the request that executes it (specified) or executed it (implemented)
    std::string reference;             // the reference it is verified against, when implemented
    nlohmann::json extra = nlohmann::json::object();  // kind-specific facts (arity, domain, dimension)
};

// The sections of the catalog.
enum class CatalogSection {
    Representation,
    Operation,
    Node,
    Coupling,
    ChannelQuantity,
    Encoding,
    Excitation,
    Sensor,
    Decoding,
    Noise,
    Uncertainty,
    ReferenceMethod,
    Metric,
    BoundaryComponent,
    Backend,
    ProgrammableGeometry  // how a programmable region's cells become a network parameter (Prompt 37)
};
std::string_view toString(CatalogSection section);
const std::vector<CatalogSection>& allCatalogSections();

const std::vector<KindSpec>& kinds(CatalogSection section);
const KindSpec* findKind(CatalogSection section, std::string_view id);

// The parameters of an object against its kind: unknown names, missing required parameters,
// wrong types, units of another dimension and values outside the range are refused. Returns
// the normalized parameters (quantities as {"value", "unit"} in the kind's unit). A unit
// written "@channel", "@target" or "@input" is the unit of that context, resolved from `units`
// (e.g. {"@channel": "Pa"}); without it, only a plain number is accepted.
Result<nlohmann::json> normalizeParameters(const KindSpec& kind, const nlohmann::json& parameters, std::string_view where,
                                           const std::map<std::string, std::string>& units = {});

// The complete catalog as JSON (the service's describe).
nlohmann::json catalogJson();

}  // namespace resonant::computing

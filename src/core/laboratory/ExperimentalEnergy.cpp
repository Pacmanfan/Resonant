#include "laboratory/ExperimentalEnergy.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>

namespace resonant::laboratory {

using nlohmann::json;
namespace acc = accounting;

json ExperimentalBalance::toJson() const
{
    json j{{"title", title}, {"basis", basis}, {"members", members}, {"coverage", coverage}};
    j["terms"] = json::array();
    for (const MeasuredTerm& t : terms)
        j["terms"].push_back({{"id", t.id}, {"role", t.role}, {"from", t.from}, {"to", t.to}, {"mechanism", t.mechanism}, {"value", t.value},
                              {"standard", t.standard}, {"direct", t.direct}, {"derivation", t.derivation}, {"datasets", t.datasets}, {"domain", t.domain}});
    j["unmeasured"] = json::array();
    for (const auto& [what, why] : unmeasured)
        j["unmeasured"].push_back({{"what", what}, {"why", why}});
    return j;
}

Result<ExperimentalBalance> ExperimentalBalance::fromJson(const json& j)
{
    using R = Result<ExperimentalBalance>;
    if (!j.is_object())
        return R::failure("a balance is an object");
    ExperimentalBalance b;
    b.title = j.value("title", std::string("Experimental energy balance"));
    b.basis = j.value("basis", std::string("interval"));
    if (b.basis != "interval" && b.basis != "rate")
        return R::failure("the basis is interval (J) or rate (W)");
    b.members = j.value("members", std::vector<std::string>{});
    b.coverage = j.value("coverage", 2.0);
    for (const json& t : j.value("terms", json::array())) {
        MeasuredTerm m;
        m.id = t.value("id", std::string());
        m.role = t.value("role", std::string());
        m.from = t.value("from", std::string());
        m.to = t.value("to", std::string());
        m.mechanism = t.value("mechanism", std::string());
        m.value = t.value("value", 0.0);
        m.standard = t.value("standard", 0.0);
        m.domain = t.value("domain", std::string());
        m.direct = t.value("direct", false);
        m.derivation = t.value("derivation", std::string());
        m.datasets = t.value("datasets", std::vector<std::string>{});
        b.terms.push_back(m);
    }
    for (const json& u : j.value("unmeasured", json::array()))
        b.unmeasured.push_back({u.value("what", std::string()), u.value("why", std::string())});
    return b;
}

namespace {

acc::Entity entity(const std::string& id, acc::EntityKind kind)
{
    acc::Entity e;
    e.id = id;
    e.name = id;
    e.kind = kind;
    e.domain = "general";
    return e;
}

}  // namespace

Result<acc::Ledger> experimentalLedger(const ExperimentalBalance& b)
{
    using R = Result<acc::Ledger>;
    if (b.members.empty())
        return R::failure("the balance needs the members of its system");
    acc::Ledger l;
    l.id = "experimental";
    l.title = b.title;
    l.sourceKind = "measurements";
    l.solver = "laboratory";
    l.solverVersion = "1";
    l.basis = b.basis == "rate" ? acc::Basis::Rate : acc::Basis::Interval;
    l.measured = true;
    std::set<std::string> members(b.members.begin(), b.members.end()), outside;
    for (const std::string& m : b.members)
        l.entities.push_back(entity(m, acc::EntityKind::Body));
    const auto ensureOutside = [&](const std::string& id, acc::EntityKind kind) {
        if (members.count(id) || outside.count(id))
            return;
        outside.insert(id);
        l.entities.push_back(entity(id, kind));
    };
    for (const MeasuredTerm& t : b.terms) {
        if (t.id.empty())
            return R::failure("every term needs an id");
        if (!(t.standard >= 0.0))
            return R::failure("the term '" + t.id + "' has a negative uncertainty");
        if (!t.direct && t.derivation.empty())
            return R::failure("the term '" + t.id + "' is not measured directly: name its derivation");
        if (!t.domain.empty() && std::find(energyDomains().begin(), energyDomains().end(), t.domain) == energyDomains().end())
            return R::failure("the term '" + t.id + "' names the domain '" + t.domain + "' (acoustic, mechanical, electrical, thermal, magnetic, optical, chemical)");
        const std::string how = t.direct ? std::string("measured directly") : "derived: " + t.derivation;
        if (t.role == "stored") {
            if (!members.count(t.to))
                return R::failure("the stored term '" + t.id + "' is held by '" + t.to + "', not a member");
            acc::Holding h;
            h.id = t.id;
            h.entity = t.to;
            h.form = t.mechanism.empty() ? std::string("stored") : t.mechanism;
            h.initial = 0.0;
            h.final = t.value;
            h.uncertainty = t.standard;
            h.method = how;
            h.provenance = "measured";
            l.holdings.push_back(h);
            continue;
        }
        acc::Exchange x;
        x.id = t.id;
        x.family = acc::Family::Energy;
        x.mechanism = t.mechanism;
        x.amount = t.value;
        x.uncertainty = t.standard;
        x.method = how;
        x.provenance = "measured";
        if (t.role == "input") {
            if (!members.count(t.to))
                return R::failure("the input '" + t.id + "' goes to '" + t.to + "', not a member");
            x.from = t.from.empty() ? std::string("supply") : t.from;
            x.to = t.to;
            x.category = "input";
            ensureOutside(x.from, acc::EntityKind::Source);
        } else if (t.role == "output" || t.role == "dissipated") {
            if (!members.count(t.from))
                return R::failure("the term '" + t.id + "' comes from '" + t.from + "', not a member");
            x.from = t.from;
            x.to = t.to.empty() ? std::string(t.role == "dissipated" ? "heat" : "surroundings") : t.to;
            x.category = t.role == "dissipated" ? "dissipation" : "output";
            ensureOutside(x.to, t.role == "dissipated" ? acc::EntityKind::Sink : acc::EntityKind::Environment);
        } else {
            return R::failure("the term '" + t.id + "' has the role '" + t.role + "' (input, output, dissipated, stored)");
        }
        if (!t.datasets.empty())
            x.note = "from the datasets " + nlohmann::json(t.datasets).dump();
        l.exchanges.push_back(x);
    }
    for (const auto& [what, why] : b.unmeasured)
        l.missing.push_back({acc::Family::Energy, "", what, why.empty() ? std::string("not measured") : why});
    l.notes.push_back("a measured balance: judged against the expanded measurement uncertainty (k = " + std::to_string(b.coverage).substr(0, 4) +
                      "), the terms' uncertainties combined as uncorrelated");
    if (Status v = l.validate(); !v)
        return R::failure(v.message());
    return l;
}

const std::vector<std::string>& energyDomains()
{
    static const std::vector<std::string> d = {"acoustic", "mechanical", "electrical", "thermal", "magnetic", "optical", "chemical"};
    return d;
}

namespace {

std::string fmt(double v)
{
    std::ostringstream o;
    o << std::setprecision(4) << v;
    return o.str();
}

}  // namespace

CrossDomainReport crossDomainReport(const ExperimentalBalance& b, const acc::Check& energy, const std::set<std::string>& synthetic)
{
    CrossDomainReport r;
    r.title = b.title;
    r.basis = b.basis;
    r.unit = b.basis == "rate" ? "W" : "J";
    r.coverage = b.coverage;
    std::map<std::string, DomainFlow> flows;
    std::map<std::string, std::vector<std::string>> datasetTerms;  // dataset -> the terms using it
    double uIn = 0.0;
    std::vector<std::string> unstated;
    for (const MeasuredTerm& t : b.terms) {
        const std::string d = t.domain.empty() ? std::string("unstated") : t.domain;
        if (t.domain.empty())
            unstated.push_back(t.id);
        DomainFlow& f = flows[d];
        f.domain = d;
        f.terms.push_back(t.id);
        (t.direct ? f.direct : f.derived) += 1;
        const double u2 = t.standard * t.standard;
        if (t.role == "input") {
            f.input += t.value, f.inputStandard = std::hypot(f.inputStandard, t.standard);
            r.input += t.value, uIn += u2;
        } else if (t.role == "output") {
            f.output += t.value, f.outputStandard = std::hypot(f.outputStandard, t.standard);
            r.output += t.value;
        } else if (t.role == "dissipated") {
            f.dissipated += t.value, f.dissipatedStandard = std::hypot(f.dissipatedStandard, t.standard);
            r.dissipated += t.value;
        } else if (t.role == "stored") {
            f.stored += t.value, f.storedStandard = std::hypot(f.storedStandard, t.standard);
            r.stored += t.value;
        }
        bool fromSynthetic = false;
        for (const std::string& ds : t.datasets) {
            datasetTerms[ds].push_back(t.id);
            fromSynthetic = fromSynthetic || synthetic.count(ds) > 0;
        }
        if (fromSynthetic)
            r.synthetic.push_back(t.id);
    }
    for (const std::string& d : energyDomains())
        if (flows.count(d))
            r.domains.push_back(flows[d]);
    if (flows.count("unstated"))
        r.domains.push_back(flows["unstated"]);
    // The fraction of the input leaving as each domain's output.
    std::vector<std::string> inputDomains;
    for (const DomainFlow& f : r.domains)
        if (f.input != 0.0)
            inputDomains.push_back(f.domain);
    const double uInput = std::sqrt(uIn);
    for (const DomainFlow& f : r.domains) {
        if (f.output == 0.0 || r.input <= 0.0)
            continue;
        DomainConversion c;
        c.from = inputDomains;
        c.to = f.domain;
        c.fraction = f.output / r.input;
        c.standard = std::hypot(f.outputStandard / r.input, f.output * uInput / (r.input * r.input));
        c.conversion = !(inputDomains.size() == 1 && inputDomains.front() == f.domain);
        if (!c.conversion)
            c.notes.push_back("the output's domain is the input's: a transmission, not a conversion");
        if (inputDomains.size() > 1)
            c.notes.push_back("a fraction of the whole input (several input domains): not attributable to one of them");
        if (f.domain == "unstated" || std::find(inputDomains.begin(), inputDomains.end(), "unstated") != inputDomains.end())
            c.notes.push_back("a domain is unstated: state it to read this as a conversion");
        r.conversions.push_back(c);
    }
    // Terms sharing a dataset: their uncertainties are correlated.
    for (const auto& [ds, ts] : datasetTerms)
        if (ts.size() > 1) {
            std::string list;
            for (const std::string& t : ts)
                list += (list.empty() ? "" : ", ") + t;
            r.notes.push_back("the terms " + list + " share the dataset '" + ds +
                              "': their uncertainties are correlated, so the uncorrelated combination is approximate");
        }
    if (!unstated.empty()) {
        std::string list;
        for (const std::string& t : unstated)
            list += (list.empty() ? "" : ", ") + t;
        r.notes.push_back("no domain stated for " + list + ": grouped as unstated");
    }
    for (const MeasuredTerm& t : b.terms)
        if (t.datasets.empty())
            r.notes.push_back("the term '" + t.id + "' names no dataset: a stated value, not traceable to imported data");
    for (const auto& [what, why] : b.unmeasured)
        r.unmeasured.push_back(what + ": " + (why.empty() ? std::string("not measured") : why));
    r.closure = std::string(acc::toString(energy.status));
    r.attribution = energy.attribution;
    r.residual = energy.residual[0];
    r.residualStandard = energy.measurementUncertainty;
    for (const std::string& n : energy.notes)
        r.notes.push_back(n);
    return r;
}

json CrossDomainReport::toJson() const
{
    json j{{"title", title}, {"basis", basis}, {"unit", unit}, {"coverage", coverage}, {"input", input}, {"output", output}, {"dissipated", dissipated},
           {"stored", stored}, {"residual", residual}, {"residualStandard", residualStandard}, {"closure", closure}, {"attribution", attribution},
           {"unmeasured", unmeasured}, {"synthetic", synthetic}, {"notes", notes}};
    j["domains"] = json::array();
    for (const DomainFlow& f : domains)
        j["domains"].push_back({{"domain", f.domain}, {"input", f.input}, {"output", f.output}, {"dissipated", f.dissipated}, {"stored", f.stored},
                                {"inputStandard", f.inputStandard}, {"outputStandard", f.outputStandard}, {"dissipatedStandard", f.dissipatedStandard},
                                {"storedStandard", f.storedStandard}, {"direct", f.direct}, {"derived", f.derived}, {"terms", f.terms}});
    j["conversions"] = json::array();
    for (const DomainConversion& c : conversions)
        j["conversions"].push_back({{"from", c.from}, {"to", c.to}, {"fraction", c.fraction}, {"standard", c.standard}, {"conversion", c.conversion},
                                    {"notes", c.notes}});
    return j;
}

std::string CrossDomainReport::markdown() const
{
    std::ostringstream o;
    const auto pm = [](double v, double u) { return fmt(v) + (u > 0.0 ? " ± " + fmt(u) : std::string()); };
    o << "# " << title << ": energy by domain\n\n";
    if (!synthetic.empty()) {
        o << "> **Synthetic data.** The terms";
        for (const std::string& t : synthetic)
            o << " " << t;
        o << " come from synthetic datasets: this report verifies the method; it is not physical evidence.\n\n";
    }
    o << "Basis: " << (basis == "rate" ? "rate (W)" : "interval (J)") << "; uncertainties are standard (k = 1); the closure uses k = " << fmt(coverage) << ".\n\n";
    o << "## Closure\n\n" << closure << (attribution.empty() ? std::string() : ": " + attribution) << ".\n\n";
    o << "| Input | Output | Dissipated | Stored | Residual |\n|---|---|---|---|---|\n";
    o << "| " << fmt(input) << " | " << fmt(output) << " | " << fmt(dissipated) << " | " << fmt(stored) << " | " << pm(residual, residualStandard) << " |\n\n";
    o << "## By domain (" << unit << ")\n\n| Domain | Input | Output | Dissipated | Stored | Terms (direct / derived) |\n|---|---|---|---|---|---|\n";
    for (const DomainFlow& f : domains)
        o << "| " << f.domain << " | " << pm(f.input, f.inputStandard) << " | " << pm(f.output, f.outputStandard) << " | "
          << pm(f.dissipated, f.dissipatedStandard) << " | " << pm(f.stored, f.storedStandard) << " | " << f.direct << " / " << f.derived << " |\n";
    if (!conversions.empty()) {
        o << "\n## Fractions of the input\n\n| From | To | Fraction | Kind | Notes |\n|---|---|---|---|---|\n";
        for (const DomainConversion& c : conversions) {
            std::string from, remarks;
            for (const std::string& d : c.from)
                from += (from.empty() ? "" : " + ") + d;
            for (const std::string& n : c.notes)
                remarks += (remarks.empty() ? "" : "; ") + n;
            o << "| " << from << " | " << c.to << " | " << pm(c.fraction, c.standard) << " | " << (c.conversion ? "conversion" : "transmission") << " | "
              << remarks << " |\n";
        }
    }
    if (!unmeasured.empty()) {
        o << "\n## Not measured\n\n";
        for (const std::string& u : unmeasured)
            o << "- " << u << "\n";
    }
    if (!notes.empty()) {
        o << "\n## Notes\n\n";
        for (const std::string& n : notes)
            o << "- " << n << "\n";
    }
    return o.str();
}

}  // namespace resonant::laboratory

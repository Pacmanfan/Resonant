// The application services (REQ-CHAT-20261126-012, ADR-000216): the one
// implementation of each meaningful operation, used by the GUI, in-process
// Python, the protobuf/gRPC adapter and future MCP and web adapters. They take
// a CallContext (who, with which permissions, dry run, expected revisions,
// idempotency key), return structured errors, change the project only through
// undoable commands (Session::mutate) and never depend on Qt, a transport or
// generated protobuf types.
#pragma once

#include "acoustics/FieldGrid.h"
#include "computing/PhysicalComputing.h"
#include "foundation/Transform.h"
#include "materials/Material.h"
#include "multiphysics/PhysicalSystem.h"
#include "multiscale/Representation.h"
#include "services/Session.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class SceneObject;
}
namespace resonant::coupling {
class NetworkOperation;  // distributed physical systems: a network operation session (DistributedSession.h)
struct MatterFabricatorWorkspace;  // the Matter Fabricator Studio's experiments and target designs (MatterFabricator.h)
struct OpticsInputs;      // the optical engine's funnel (OpticsOperations.h)
struct OpticsRun;
struct OpticsRunObjects;
struct OpticsView;        // the workspace's views of a run (OpticsVisualization.h)
}

namespace resonant::services {

// "group", "geometry", or the component type id ("acoustic.array", ...).
std::string objectTypeOf(const SceneObject& object);

// --- read views -------------------------------------------------------------------

struct ProjectView {
    std::string id, name, fileName;
    std::uint64_t revision = 0;
    bool modified = false;
    int objectCount = 0, materialCount = 0;
    bool canUndo = false, canRedo = false;
    std::string undoText, redoText, createdUtc, modifiedUtc;
};

struct ObjectView {
    Id id;
    std::string name, type;
    Id parent;
    std::vector<Id> children;
    std::uint64_t revision = 0;
    Transform local;
    Vec3 worldPosition = Vec3::Zero();
    bool visible = true;
    Id material;
    std::string geometryKind;  // empty: no geometry
    std::map<std::string, double> parameters;
    nlohmann::json component;  // null: no component
};

struct SceneSnapshotView {
    std::string projectId;
    std::uint64_t revision = 0, eventSequence = 0;
    std::vector<ObjectView> objects;
};

struct ValidationIssueView {
    int severity = 3;  // 1 info, 2 warning, 3 error
    std::string field, message, resourceId;
};
struct ValidationView {
    bool valid = true;
    std::vector<ValidationIssueView> issues;
};

struct JobView {
    std::string id, type, name, phase, sessionId;
    std::string state;  // created, queued, running, cancelling, cancelled, completed, failed
    double progress = 0.0, elapsedSeconds = 0.0;
    std::optional<ServiceError> error;
    std::vector<std::string> resultIds;
    bool cancellable = false;
};

struct CapabilityView {
    std::string id, displayName, description, category, maturity;  // maturity: stable, experimental, planned, unavailable
    bool available = false;
    std::vector<std::string> dependencies, dimensions, limitations;
    std::string domain;
};

struct DiagnosticsView {
    std::string health = "ok";
    int activeSessions = 0, activeJobs = 0;
    std::uint64_t lastEventSequence = 0, oldestEventSequence = 0;
    int auditRecords = 0;
    std::vector<ServiceError> recentErrors;
    std::uint64_t residentMemoryBytes = 0;
    double uptimeSeconds = 0.0;
};

struct FieldSlice {
    int rows = 0, columns = 0;
    std::vector<std::complex<float>> samples;  // row-major
};

struct FieldPointSample {
    Vec3 point = Vec3::Zero();
    bool inside = false;
    std::complex<float> value;
};

// --- services --------------------------------------------------------------------------

class ProjectService {
public:
    explicit ProjectService(Session& s) : s_(s) {}
    Outcome<ProjectView> get(const CallContext& c);
    Outcome<ProjectView> create(const CallContext& c, const std::string& name, bool discardUnsaved);
    // In-process callers (GUI, Python) may give any path; remote clients a name
    // relative to the project directory (no "..", no absolute path).
    Outcome<ProjectView> open(const CallContext& c, const std::string& file, bool discardUnsaved, std::vector<std::string>* warnings = nullptr);
    Outcome<ProjectView> save(const CallContext& c, const std::string& file = {});
    Outcome<ValidationView> validate(const CallContext& c);
    Outcome<std::string> undo(const CallContext& c) { return s_.undo(c); }
    Outcome<std::string> redo(const CallContext& c) { return s_.redo(c); }
    Outcome<std::string> exportJson(const CallContext& c);
    // The directory remote file names resolve against (empty: remote file access is refused).
    void setProjectDirectory(std::string directory) { directory_ = std::move(directory); }
    const std::string& projectDirectory() const { return directory_; }
    ProjectView view() const;

private:
    Outcome<std::string> resolve(const CallContext& c, const std::string& file) const;
    Session& s_;
    std::string directory_;
};

class SceneService {
public:
    explicit SceneService(Session& s) : s_(s) {}
    Outcome<SceneSnapshotView> snapshot(const CallContext& c);
    Outcome<std::vector<ObjectView>> list(const CallContext& c, const std::string& type, const std::string& parent);
    Outcome<ObjectView> object(const CallContext& c, const Id& id);
    struct Update {
        std::optional<std::string> name;
        std::optional<Transform> transform;
        std::optional<bool> visible;
        std::optional<std::string> parent;  // "" or "root": top level
        std::optional<std::string> description;  // the undo step's name (default "Rename X" / "Edit X")
    };
    Outcome<Mutation> update(const CallContext& c, const Id& id, std::optional<std::uint64_t> expectedRevision, const Update& update);
    Outcome<Mutation> remove(const CallContext& c, const std::vector<Id>& ids, const std::map<Id, std::uint64_t>& expectedRevisions = {});
    Outcome<Mutation> duplicate(const CallContext& c, const std::vector<Id>& ids);
    Outcome<Mutation> createGroup(const CallContext& c, const std::string& name, const Id& parent, const std::vector<Id>& members);
    Outcome<ValidationView> validate(const CallContext& c, const Id& id);
    ObjectView view(const SceneObject& object) const;

private:
    Session& s_;
};

class GeometryService {
public:
    explicit GeometryService(Session& s) : s_(s) {}
    struct Kind {
        std::string id, name, category;
        struct Parameter {
            std::string key, label, unit;
            double defaultValue = 0, minValue = 0, maxValue = 0;
            bool integer = false;
        };
        std::vector<Parameter> parameters;
    };
    Outcome<std::vector<Kind>> kinds(const CallContext& c);
    struct Create {
        std::string kind, name;
        std::map<std::string, double> parameters;
        std::optional<Transform> transform;
        Id parent, material;
    };
    Outcome<Mutation> createPrimitive(const CallContext& c, const Create& create);
    Outcome<Mutation> updateParameters(const CallContext& c, const Id& id, std::optional<std::uint64_t> expectedRevision,
                                       const std::map<std::string, double>& parameters);
    Outcome<ValidationView> validate(const CallContext& c, const std::string& kind, const std::map<std::string, double>& parameters);

private:
    Session& s_;
};

class MaterialService {
public:
    explicit MaterialService(Session& s) : s_(s) {}
    Outcome<std::vector<nlohmann::json>> list(const CallContext& c, const std::string& domain);  // project-file material JSON
    Outcome<nlohmann::json> get(const CallContext& c, const Id& id);
    Outcome<Mutation> create(const CallContext& c, const nlohmann::json& material);
    Outcome<Mutation> remove(const CallContext& c, const Id& id);
    Outcome<Mutation> assign(const CallContext& c, const Id& material, const std::vector<Id>& objects);
    Outcome<Mutation> unassign(const CallContext& c, const std::vector<Id>& objects);
    // The whole library at once (the GUI's material dialog).
    Outcome<Mutation> replaceLibrary(const CallContext& c, const MaterialLibrary& library, const std::string& description);

private:
    Session& s_;
};

// Emitters and arrays: component data is exchanged in the project file's JSON
// form (EmitterSettings / ArraySettings keys) and validated by the component.
class EmitterService {
public:
    explicit EmitterService(Session& s) : s_(s) {}
    Outcome<Mutation> create(const CallContext& c, const std::string& name, std::optional<Transform> transform, const Id& parent,
                             const nlohmann::json& settings);
    Outcome<ObjectView> get(const CallContext& c, const Id& id);
    Outcome<std::vector<ObjectView>> list(const CallContext& c);
    Outcome<Mutation> update(const CallContext& c, const Id& id, std::optional<std::uint64_t> expectedRevision, const nlohmann::json& settingsPatch,
                             std::optional<Transform> transform);

private:
    Session& s_;
};

class ArrayService {
public:
    explicit ArrayService(Session& s) : s_(s) {}
    Outcome<Mutation> create(const CallContext& c, const std::string& name, std::optional<Transform> transform, const Id& parent,
                             const nlohmann::json& settings);
    Outcome<ObjectView> get(const CallContext& c, const Id& id);
    struct Element {
        int index = 0;
        std::optional<double> phaseRad, amplitudePa, delaySec;
        std::optional<bool> active;
    };
    Outcome<Mutation> setExcitation(const CallContext& c, const Id& id, std::optional<std::uint64_t> expectedRevision, const std::vector<Element>& elements,
                                    bool clearOthers);
    Outcome<Mutation> focus(const CallContext& c, const Id& id, std::optional<std::uint64_t> expectedRevision, const Id& target,
                            std::optional<Vec3> point, bool timeDelay);
    // Element positions (array frame) and effective settings.
    std::vector<std::pair<Vec3, nlohmann::json>> elements(const SceneObject& array) const;

private:
    Session& s_;
};

class SimulationService {
public:
    explicit SimulationService(Session& s) : s_(s) {}
    struct Solver {
        std::string id, name, domain, method;
        bool available = false, startable = false;
        std::vector<std::string> assumptions;
    };
    Outcome<std::vector<Solver>> solvers(const CallContext& c);
    struct Plan {
        acoustics::FieldEstimate estimate;
        int activeSources = 0;
        std::string modelId;
        double frequencyHz = 0.0;
    };
    Outcome<Plan> estimateAcousticField(const CallContext& c, const Id& region);
    struct Started {
        JobView job;
        Plan plan;
        std::shared_ptr<acoustics::FieldJob> fieldJob;  // the GUI keeps it to display the result
    };
    // `runNumber` names the run (the GUI counts its runs).
    Outcome<Started> startAcousticField(const CallContext& c, const Id& region, int runNumber = 0);
    // A field region (RegionSettings keys: kind, size, countU, countV, countW), merged over the defaults.
    Outcome<Mutation> createFieldRegion(const CallContext& c, const std::string& name, std::optional<Transform> transform, const Id& parent,
                                        const nlohmann::json& settings);

private:
    Session& s_;
};

class JobService {
public:
    explicit JobService(Session& s) : s_(s) {}
    Outcome<JobView> get(const CallContext& c, const std::string& id);
    Outcome<std::vector<JobView>> list(const CallContext& c, bool activeOnly);
    Outcome<JobView> cancel(const CallContext& c, const std::string& id);
    JobView view(const JobInfo& info) const;

private:
    Session& s_;
};

class ResultService {
public:
    explicit ResultService(Session& s) : s_(s) {}
    Outcome<std::vector<const ResultEntry*>> list(const CallContext& c);
    Outcome<const ResultEntry*> get(const CallContext& c, const std::string& id);
    // axis 0 = u, 1 = v, 2 = w (fixed); stride >= 1; at most `maxSamples` samples.
    Outcome<FieldSlice> slice(const CallContext& c, const std::string& id, int fixedAxis, int fixedIndex, int stride, std::size_t maxSamples = 4194304);
    Outcome<std::vector<FieldPointSample>> samples(const CallContext& c, const std::string& id, const std::vector<Vec3>& points);

private:
    Session& s_;
};

class OptimizationService {
public:
    explicit OptimizationService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> problems(const CallContext& c);  // [{id, name, algorithm, variables, objectives, constraints}]
    Outcome<nlohmann::json> runs(const CallContext& c);      // [{id, problem, algorithm, candidates, termination, best, bestValues}]
    Outcome<JobView> start(const CallContext& c, const std::string& problemId, int maxEvaluations);

private:
    Session& s_;
};

class WorkflowService {
public:
    explicit WorkflowService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> templates(const CallContext& c);
    Outcome<JobView> execute(const CallContext& c, const std::string& workflowId, const nlohmann::json& definition, const nlohmann::json& parameters,
                             bool applyChanges);
    Outcome<std::pair<nlohmann::json, bool>> run(const CallContext& c, const std::string& jobId);

private:
    Session& s_;
};

// The Coupled Energy-Matter Engine (REQ-CHAT-20261126-016, RES-CEME-015):
// physical systems stored in the project (extension "multiphysics"), their
// validation, coupled simulations as jobs, and their result documents.
class MultiphysicsService {
public:
    explicit MultiphysicsService(Session& s) : s_(s) {}
    Outcome<std::vector<multiphysics::CouplingModelDescriptor>> couplingModels(const CallContext& c);
    Outcome<std::vector<nlohmann::json>> systems(const CallContext& c);
    Outcome<nlohmann::json> system(const CallContext& c, const std::string& id);
    // Adds the system, or replaces the one with its id; one undoable step.
    Outcome<Mutation> setSystem(const CallContext& c, const nlohmann::json& document);
    Outcome<Mutation> deleteSystem(const CallContext& c, const std::string& id);
    // A stored system (id) or a document (inline), against the project's materials.
    Outcome<ValidationView> validate(const CallContext& c, const std::string& id, const nlohmann::json& document);
    Outcome<JobView> start(const CallContext& c, const std::string& id, const nlohmann::json& document);
    Outcome<std::shared_ptr<const nlohmann::json>> result(const CallContext& c, const std::string& resultId);

    static constexpr const char* kExtension = "multiphysics";

private:
    Outcome<multiphysics::PhysicalSystem> resolve(const std::string& id, const nlohmann::json& document);
    Session& s_;
};

// Functional structures (REQ-CHAT-20261126-017, RES-FUNC-014): engineered objects
// whose behavior an analysis computes; parameters change the scene undoably;
// analyses, sweeps and sensitivities are jobs; candidates come from the
// optimization framework (the "functional" adapter).
class FunctionalStructureService {
public:
    explicit FunctionalStructureService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> analysisKinds(const CallContext& c);
    Outcome<std::vector<nlohmann::json>> structures(const CallContext& c);
    Outcome<nlohmann::json> structure(const CallContext& c, const std::string& id);
    // Adds the structure, or replaces the one with its id (after validation); one undoable step.
    Outcome<Mutation> setStructure(const CallContext& c, const nlohmann::json& document);
    Outcome<Mutation> deleteStructure(const CallContext& c, const std::string& id);
    // [{id, name, kind, value, unit, min, max, editable, binding, object}]
    Outcome<nlohmann::json> parameters(const CallContext& c, const std::string& id);
    // Bound parameters change their objects, free ones the structure: one undoable step.
    // A stale expected project revision is a conflict.
    Outcome<Mutation> setParameters(const CallContext& c, const std::string& id, const std::map<std::string, double, std::less<>>& values,
                                    std::optional<std::uint64_t> expectedRevision);
    // A stored structure (id) or a document (inline).
    Outcome<ValidationView> validate(const CallContext& c, const std::string& id, const nlohmann::json& document);
    Outcome<JobView> analyze(const CallContext& c, const std::string& id, const std::string& model);
    // spec: {"axes": [{"parameter", "values": [...]} or {"parameter", "from", "to", "points"}], "model"}
    Outcome<JobView> sweep(const CallContext& c, const std::string& id, const nlohmann::json& spec);
    // spec: {"parameters": [...], "relativeStep": 1e-3, "model"}
    Outcome<JobView> sensitivity(const CallContext& c, const std::string& id, const nlohmann::json& spec);
    // The result document with its staleness against the current project.
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);
    // spec: {"algorithm", "maxEvaluations", "model", "seed"}: an optimization run over the structure's
    // parameters, objectives and constraints through the functional adapter.
    Outcome<JobView> optimize(const CallContext& c, const std::string& id, const nlohmann::json& spec);
    // The best candidates of an optimization run of a structure, each explained against the current design.
    Outcome<nlohmann::json> explain(const CallContext& c, const std::string& runId, int count);
    // Saves the effective material of an analysis result into the project's library (RES-META-011):
    // provenance "homogenized", the derivation in its sources; one undoable step. A stale result, or
    // one without an effective material (outside its validity, or not an effective-medium analysis),
    // is refused. options: {"id", "name", "components": {"domain.key": "parallel" | "perpendicular" | ...}}
    Outcome<Mutation> createEffectiveMaterial(const CallContext& c, const std::string& resultId, const nlohmann::json& options);

    static constexpr const char* kExtension = "functional";
    static constexpr const char* kResultKind = "functional.result";

private:
    Outcome<JobView> startStudy(const CallContext& c, const std::string& operation, const std::string& id, const std::string& kind,
                                std::function<Result<nlohmann::json>(const Project&, const nlohmann::json& structure, JobContext&)> work);
    Session& s_;
};

// Resonance spectroscopy of user data (REQ-CHAT-20261126-018, RES-RSN-003, RES-RSN-013): the
// resonances of a time signal (complex poles) or of a power spectrum (Lorentzian fits). Nothing of
// the project is read or changed.
class ResonanceService {
public:
    explicit ResonanceService(Session& s) : s_(s) {}
    // request: {"samples": [...], "sampleInterval": s, "minHz", "maxHz", "maxModes", "skipSamples"}
    //       or {"frequenciesHz": [...], "values": [...], "count"}
    Outcome<nlohmann::json> identify(const CallContext& c, const nlohmann::json& request);

private:
    Session& s_;
};

// Nonlinear dynamics and adaptive resonant systems (REQ-CHAT-20261128-123, RES-ADS-006,
// ADR-000244): the catalog (study kinds, nonlinear components, integration methods) and
// studies of lumped models run on request. Nothing of the project is read or changed; no
// study drives a hardware output.
class AdaptiveSystemsService {
public:
    explicit AdaptiveSystemsService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> describe(const CallContext& c);
    // study: see coupling/AdaptiveStudies.h; the result has the format resonant.adaptive-result.
    Outcome<nlohmann::json> run(const CallContext& c, const nlohmann::json& study);
    // Studies kept in the project extension "adaptive" (REQ-CHAT-20261128-131, RES-ADS-029);
    // setting and deleting one are single undoable steps. A stored study has an id.
    Outcome<nlohmann::json> studies(const CallContext& c);
    Outcome<Mutation> setStudy(const CallContext& c, const nlohmann::json& study);
    Outcome<Mutation> deleteStudy(const CallContext& c, const std::string& id);
    Outcome<nlohmann::json> runStored(const CallContext& c, const std::string& id);
    // The plot data of a result (coupling/AdaptiveViews.h), as JSON.
    Outcome<nlohmann::json> views(const CallContext& c, const nlohmann::json& result);

    static constexpr const char* kExtension = "adaptive";

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Multiscale material modeling (REQ-CHAT-20261126-020, RES-MSC-001..014): representations of
// materials at their scales, their relationships, derivations of higher-scale properties
// (jobs) assigned to library materials with lineage, local states of coupled results and
// iterative region-RVE coupling. Every change is one undoable step.
class MultiscaleService {
public:
    explicit MultiscaleService(Session& s) : s_(s) {}
    // The whole model with its validation issues and stale properties.
    Outcome<nlohmann::json> model(const CallContext& c);
    Outcome<std::vector<nlohmann::json>> representations(const CallContext& c);
    // The representation with its model card, relationships and the methods that apply.
    Outcome<nlohmann::json> representation(const CallContext& c, const std::string& id);
    Outcome<Mutation> setRepresentation(const CallContext& c, const nlohmann::json& document);
    Outcome<Mutation> deleteRepresentation(const CallContext& c, const std::string& id);
    // request: {"id", "name", "rve": {generator spec}, "phaseMaterials": [...], "temperatureLaws": [...], "description"}
    Outcome<Mutation> generateMicrostructure(const CallContext& c, const nlohmann::json& request);
    // request: {"id", "name", "format": "xyz" | "poscar", "text", "forceField"} or
    //          {"id", "name", "structure": "fcc" | "bcc" | "sc" | "diamond", "latticeParameter", "species", "forceField"}
    Outcome<Mutation> createAtomisticStructure(const CallContext& c, const nlohmann::json& request);
    Outcome<nlohmann::json> methods(const CallContext& c, const std::string& representationId);
    Outcome<nlohmann::json> modelCards(const CallContext& c);
    Outcome<nlohmann::json> couplings(const CallContext& c);
    Outcome<nlohmann::json> externalSolvers(const CallContext& c);
    Outcome<JobView> derive(const CallContext& c, const std::string& representationId, const std::string& method,
                            const nlohmann::json& settings = nlohmann::json::object());
    // A derivation or coupling result with its staleness against the current project.
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);
    // options: see coupling::planAssignment. The material id is in the mutation's changes.
    Outcome<Mutation> assign(const CallContext& c, const std::string& resultId, const nlohmann::json& options);
    Outcome<nlohmann::json> lineage(const CallContext& c, const std::string& materialId);
    // The local state of a region of a layered-slab system: from a stored coupled result, or by running the system.
    Outcome<nlohmann::json> localState(const CallContext& c, const std::string& systemId, const std::string& region, const std::string& resultId);
    // spec: {"system", "region", "representation", "tolerance", "maxIterations", "derive": {...}}
    Outcome<JobView> iterate(const CallContext& c, const nlohmann::json& spec);

    static constexpr const char* kDerivationKind = "multiscale.derivation";
    static constexpr const char* kCouplingKind = "multiscale.coupling";

private:
    Outcome<JobView> startJob(const CallContext& c, const std::string& operation, const std::string& name, const std::string& kind,
                              std::function<Result<nlohmann::json>(const Project&, JobContext&)> work, const std::vector<std::string>& resources);
    Outcome<Mutation> changeModel(const CallContext& c, const std::string& operation, const std::string& description,
                                  const std::function<Outcome<bool>(Project&, multiscale::MultiscaleModel&)>& change);
    Session& s_;
};

// Dynamic material state (REQ-CHAT-20261126-021, RES-DMS-001..014): the constitutive models'
// cards, studies (material points and structures) and time-stepped evolutions of physical
// systems as jobs, records of runs stored in the project, and commits of an evolved state to a
// library material with its lineage. Every change is one undoable step.
class MaterialStateService {
public:
    explicit MaterialStateService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> models(const CallContext& c);
    Outcome<nlohmann::json> studies(const CallContext& c);
    Outcome<Mutation> setStudy(const CallContext& c, const nlohmann::json& study);
    Outcome<Mutation> deleteStudy(const CallContext& c, const std::string& id);
    // A stored study by id, or an inline study {"model", "parameters", "loading"}.
    Outcome<JobView> run(const CallContext& c, const std::string& studyId, const nlohmann::json& study);
    // settings: {"duration", "steps", "substeps"}
    Outcome<JobView> evolve(const CallContext& c, const std::string& systemId, const nlohmann::json& settings);
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);
    Outcome<Mutation> saveRecord(const CallContext& c, const std::string& resultId, const std::string& recordId, const std::string& name);
    Outcome<std::vector<nlohmann::json>> records(const CallContext& c);
    Outcome<nlohmann::json> record(const CallContext& c, const std::string& id);
    Outcome<Mutation> deleteRecord(const CallContext& c, const std::string& id);
    // options: {"materialId" (default: the committable entry's own), "properties": ["domain.key", ...] (default all)}
    Outcome<Mutation> commit(const CallContext& c, const std::string& recordId, const nlohmann::json& options);

    static constexpr const char* kRunKind = "material-state.run";
    static constexpr const char* kEvolutionKind = "material-state.evolution";

private:
    Outcome<JobView> startJob(const CallContext& c, const std::string& operation, const std::string& name, const std::string& kind,
                              std::function<Result<nlohmann::json>(const Project&, JobContext&)> work, const std::vector<std::string>& resources);
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// The experimental laboratory (REQ-CHAT-20261126-023, RES-LAB-017, ADR-000227): studies that
// link experiments to models, imports into the experiment framework's measurement store,
// processing, resonance extraction, uncertainty-aware comparisons, error budgets and
// propagation, experimental energy balances, model calibration (a job, then an explicit
// acceptance), validation on independent data, the explicit application of a calibration as a
// new material revision, evidence summaries, reports and exports. Records are in the project
// extension "laboratory"; the data are in the measurement store next to the project file.
struct LabChange {
    Mutation mutation;
    nlohmann::json result = nlohmann::json::object();
};

class LaboratoryService {
public:
    explicit LaboratoryService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> models(const CallContext& c);
    Outcome<nlohmann::json> modelParameters(const CallContext& c, const std::string& model, const nlohmann::json& configuration);
    Outcome<nlohmann::json> studies(const CallContext& c);
    Outcome<nlohmann::json> study(const CallContext& c, const std::string& id);
    Outcome<Mutation> setStudy(const CallContext& c, const nlohmann::json& study);
    Outcome<Mutation> deleteStudy(const CallContext& c, const std::string& id);
    // {"content" | "path", "fileName", "format", "provenance", "domain", "expectedColumns", "acceptPartial", "study", "role"}
    Outcome<LabChange> importDataset(const CallContext& c, const nlohmann::json& spec);
    Outcome<nlohmann::json> datasets(const CallContext& c);
    Outcome<nlohmann::json> dataset(const CallContext& c, const std::string& id, int maxPoints);
    Outcome<LabChange> process(const CallContext& c, const std::string& datasetId, const nlohmann::json& step);
    Outcome<nlohmann::json> resonances(const CallContext& c, const nlohmann::json& spec);
    Outcome<LabChange> compare(const CallContext& c, const nlohmann::json& spec);
    Outcome<nlohmann::json> budget(const CallContext& c, const nlohmann::json& budget);
    // {"expression", "inputs": [{"id", "mean", "standard", "distribution"}], "correlation": [[...]], "method": linear | monte-carlo, "samples", "seed"}
    Outcome<nlohmann::json> propagate(const CallContext& c, const nlohmann::json& spec);
    Outcome<nlohmann::json> energyBalance(const CallContext& c, const nlohmann::json& balance);
    // The experimental workflow of a study that links a physical computing design
    // (REQ-CHAT-20261128-151): each step, its records and their labels.
    Outcome<nlohmann::json> computingExperiment(const CallContext& c, const std::string& studyId);
    Outcome<JobView> calibrate(const CallContext& c, const nlohmann::json& spec);
    Outcome<nlohmann::json> calibrationResult(const CallContext& c, const std::string& resultId);
    Outcome<LabChange> acceptCalibration(const CallContext& c, const std::string& resultId);
    Outcome<LabChange> validate(const CallContext& c, const std::string& calibrationId, const std::vector<std::string>& datasets, const std::string& id,
                                const std::vector<std::string>& axisDatasets = {});
    // Explicit: a new material (thermal models) or material-state study (J2) with the estimates; never the original.
    Outcome<LabChange> applyCalibration(const CallContext& c, const std::string& calibrationId, const nlohmann::json& options);
    // section: studies, imports, comparisons, calibrations, validations
    Outcome<nlohmann::json> records(const CallContext& c, const std::string& section);
    Outcome<nlohmann::json> explain(const CallContext& c, const std::string& recordId);
    Outcome<std::string> report(const CallContext& c, const std::string& studyId, const std::string& format);
    Outcome<std::string> exportDataset(const CallContext& c, const std::string& id, const std::string& format);

    static constexpr const char* kCalibrationKind = "laboratory.calibration";

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Functionally architected matter (REQ-CHAT-20261127-001, RES-FAM-019, ADR-000228):
// architectures of regions, stacks, interfaces and fields in the project extension "matter";
// their validation; the analyses' declared capabilities and compatibility checks; the analyses
// themselves, effective properties, manufacturability, exploration, mechanisms and pathways;
// stacks as physical systems of the coupled engine; comparisons of alternatives; manufacturing
// records; reports and layer tables. Every change is one undo step; analyses change nothing.
struct MatterChange {
    Mutation mutation;
    nlohmann::json result = nlohmann::json::object();
};

class MatterService {
public:
    explicit MatterService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> architectures(const CallContext& c);
    Outcome<nlohmann::json> architecture(const CallContext& c, const std::string& id);
    // Refused with the errors of the validation; the warnings are returned. `description` is the
    // revision's text in the undo history and the audit trail (default: "Set architecture <name>").
    Outcome<MatterChange> setArchitecture(const CallContext& c, const nlohmann::json& architecture, const std::string& description = {});
    Outcome<Mutation> deleteArchitecture(const CallContext& c, const std::string& id);
    // A copy as an alternative (its parent recorded), for comparison.
    Outcome<MatterChange> duplicateArchitecture(const CallContext& c, const std::string& id, const std::string& newId, const std::string& name);
    // {"architecture": "<id>"} or an architecture document.
    Outcome<nlohmann::json> validate(const CallContext& c, const nlohmann::json& spec);
    // The analyses' declarations, interface models, process kinds, mechanisms, mixing methods ...
    Outcome<nlohmann::json> capabilities(const CallContext& c);
    Outcome<nlohmann::json> mechanisms(const CallContext& c, const std::string& from, const std::string& to, const std::string& architectureId);
    Outcome<nlohmann::json> check(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& analysis);
    Outcome<nlohmann::json> analyze(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& analysis,
                                    const nlohmann::json& options);
    Outcome<nlohmann::json> effectiveProperties(const CallContext& c, const std::string& architectureId, const std::string& regionId);
    Outcome<nlohmann::json> manufacturability(const CallContext& c, const std::string& architectureId);
    Outcome<nlohmann::json> explore(const CallContext& c, const std::string& architectureId);
    Outcome<nlohmann::json> pathway(const CallContext& c, const std::string& architectureId, const std::string& functionId, const nlohmann::json& options);
    // A stack as a physical system of the coupled engine, added to the project.
    Outcome<MatterChange> createPhysicalSystem(const CallContext& c, const std::string& architectureId, const std::string& stackId,
                                               const nlohmann::json& options);
    // {"architectures": [..], "stack", "analyses": [{"analysis", "options"}], "keep": bool}: side by side, no single score.
    Outcome<MatterChange> compare(const CallContext& c, const nlohmann::json& spec);
    Outcome<MatterChange> addRecord(const CallContext& c, const std::string& architectureId, const nlohmann::json& record);
    Outcome<std::string> report(const CallContext& c, const std::string& architectureId, const std::string& format);
    Outcome<std::string> exportLayers(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& format);
    // The 3D material view of a stack (coupling::buildMatterView) as JSON: regions, layer
    // boundaries, interfaces, directions and one field with its unit, range and sampling.
    Outcome<nlohmann::json> materialView(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& field,
                                         const nlohmann::json& options);
    // The stack's regions as CAD solids: "step" (AP214 faceted B-reps) or "stl" (one solid per
    // region). `notes` says what the format does not carry.
    struct CadExport {
        std::string content, fileExtension;
        std::vector<std::string> notes;
    };
    Outcome<CadExport> exportCad(const CallContext& c, const std::string& architectureId, const std::string& stackId, const std::string& format,
                                 const nlohmann::json& options);
    // Reports about an architecture as a whole, by operation (REQ-CHAT-20261128-095, RES-FAM-030..032);
    // they change nothing. evaluations() lists the operations:
    //   elements  the features of each region with their fractions and smallest sizes
    //   origins   every value with its provenance, uncertainty and conditions
    //   history   the lineage of the record and the revisions derived from it
    Outcome<nlohmann::json> evaluate(const CallContext& c, const std::string& architectureId, const std::string& operation, const nlohmann::json& options);
    static const std::vector<std::string>& evaluations();
    // A new architecture record derived from `sourceId`: `changed` is the changed document (empty:
    // the source's content, for an alternative) and `request` is {"newId", "name", "reason", "basis",
    // "evidence": [..], "note"}. The source is never replaced. One undo step.
    Outcome<MatterChange> deriveRevision(const CallContext& c, const std::string& sourceId, const nlohmann::json& changed, const nlohmann::json& request);

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Unified accounting (REQ-CHAT-20261126-022, RES-ACC-016, ADR-000226): quantity families and
// unit conversion, the conservation and consistency models, accounting studies (stored in
// the project extension "accounting") run as jobs, reports reclassified for any system,
// comparisons, exports, and records kept in the project.
class AccountingService {
public:
    explicit AccountingService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> families(const CallContext& c);
    // {value, unit, from, dimension}
    Outcome<nlohmann::json> convert(const CallContext& c, double value, const std::string& from, const std::string& to);
    Outcome<nlohmann::json> checkModels(const CallContext& c);
    Outcome<nlohmann::json> sourceKinds(const CallContext& c);
    Outcome<nlohmann::json> studies(const CallContext& c);
    Outcome<Mutation> setStudy(const CallContext& c, const nlohmann::json& study);
    Outcome<Mutation> deleteStudy(const CallContext& c, const std::string& id);
    // A stored study by id, or an inline study.
    Outcome<JobView> run(const CallContext& c, const std::string& studyId, const nlohmann::json& study);
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);
    // The report for another system: {"id", "name", "kind", "members"} (empty: the whole system).
    Outcome<nlohmann::json> report(const CallContext& c, const std::string& resultId, const nlohmann::json& system);
    Outcome<nlohmann::json> compare(const CallContext& c, const std::string& resultId, const nlohmann::json& systems);
    Outcome<std::string> exportResult(const CallContext& c, const std::string& resultId, const std::string& format);
    // One facet's quantities with their context: energy, momentum, angular-momentum, entropy, forces, torques, transfers, missing, residuals.
    Outcome<nlohmann::json> query(const CallContext& c, const std::string& resultId, const nlohmann::json& system, const std::string& facet);
    Outcome<Mutation> saveRecord(const CallContext& c, const std::string& resultId, const std::string& recordId, const std::string& name);
    Outcome<std::vector<nlohmann::json>> records(const CallContext& c);
    // The record with its reports evaluated from its ledger.
    Outcome<nlohmann::json> record(const CallContext& c, const std::string& id);
    Outcome<Mutation> deleteRecord(const CallContext& c, const std::string& id);

    static constexpr const char* kRunKind = "accounting.run";
    static constexpr const char* kExtension = "accounting";

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Outcome<const ResultEntry*> entry(const CallContext& c, const std::string& resultId);
    Session& s_;
};

// Batches and transactions: operations run on a staging copy of the project
// (with the same revisions), and are committed as one undoable step.
class TransactionService {
public:
    explicit TransactionService(Session& s) : s_(s) {}
    // One staged operation: applies itself through the staging session's services.
    struct Operation {
        std::string id;
        std::string name;  // e.g. "GeometryService.CreatePrimitive"
        std::function<Outcome<Mutation>(Services& staging, const CallContext& context)> apply;
    };
    struct OperationResult {
        std::string id;
        bool succeeded = false;
        std::optional<ServiceError> error;
        ChangeSummary changes;
    };
    struct BatchResult {
        bool committed = false;
        std::vector<OperationResult> results;
        Mutation mutation;
    };
    // Atomic: all operations or none. A dry run (context.dryRun) validates and plans only.
    Outcome<BatchResult> executeBatch(const CallContext& c, const std::vector<Operation>& operations, const std::string& description);

    struct TransactionView {
        std::string id, state, description;  // state: open, committed, aborted, failed
        int staged = 0;
        std::uint64_t baseRevision = 0;
        ValidationView validation;
    };
    Outcome<TransactionView> begin(const CallContext& c, const std::string& description);
    Outcome<TransactionView> stage(const CallContext& c, const std::string& id, std::vector<Operation> operations);
    Outcome<std::pair<TransactionView, std::vector<OperationResult>>> validate(const CallContext& c, const std::string& id);
    Outcome<std::pair<TransactionView, BatchResult>> commit(const CallContext& c, const std::string& id);
    Outcome<TransactionView> abort(const CallContext& c, const std::string& id);
    Outcome<TransactionView> get(const CallContext& c, const std::string& id);

private:
    struct Staged {
        TransactionView view;
        std::string sessionId;
        std::vector<Operation> operations;
    };
    Outcome<BatchResult> run(const CallContext& c, const std::vector<Operation>& operations, const std::string& description, bool commitAtEnd,
                             std::optional<std::uint64_t> baseRevision);
    Session& s_;
    std::map<std::string, Staged> transactions_;
};

class ApplicationService {
public:
    explicit ApplicationService(Session& s) : s_(s) {}
    Outcome<CapabilityView> capability(const CallContext& c, const std::string& id);
    Outcome<std::vector<CapabilityView>> capabilities(const CallContext& c, const std::string& category);
    Outcome<DiagnosticsView> diagnostics(const CallContext& c);
    Outcome<std::vector<AuditRecord>> audit(const CallContext& c, const AuditQuery& query);

private:
    Session& s_;
};

// The Electric Bell (REQ-CHAT-20261128-069, RES-BELL-031): the catalog of operations, parameters,
// materials and fidelities; the bell systems and design revisions the project keeps; and every
// evaluation by name (coupling/ElectricBellOperations). Evaluations change nothing.
class ElectricBellService {
public:
    explicit ElectricBellService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"systems": [...], "revisions": [...]}
    Outcome<nlohmann::json> systems(const CallContext& c);
    // {"operation", "system" | "inline", "changes", ...}: see coupling/ElectricBellOperations.h
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    Outcome<Mutation> setSystem(const CallContext& c, const nlohmann::json& definition);
    Outcome<Mutation> deleteSystem(const CallContext& c, const std::string& id);
    // {"id", "label", "system" | "inline", "changes", "parent", "provenance", "fidelity", "modes"}
    Outcome<Mutation> keepRevision(const CallContext& c, const nlohmann::json& request);

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// The Matter Fabricator Studio (REQ-CHAT-20261130-018, RES-VMF-052): the catalog of the four experiments, their
// defaults, the materials and the target kinds; the experiments and target designs a project keeps; the plate's
// modes; and a run of an experiment by name (coupling/MatterFabricator). A run and the modes change nothing;
// storing and deleting are undoable changes.
class MatterFabricatorService {
public:
    explicit MatterFabricatorService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"experiments": [...], "targets": [...]}
    Outcome<nlohmann::json> workspace(const CallContext& c);
    // {"experiment": "<id>" | "inline": {...}, "count"}: {"frequencies": [Hz, ...]} of a Chladni experiment's plate
    Outcome<nlohmann::json> plateModes(const CallContext& c, const nlohmann::json& request);
    // {"experiment": "<id>" | "inline": {...}}: the run's summary, its datasets and layers by id, and its playback span
    Outcome<nlohmann::json> run(const CallContext& c, const nlohmann::json& request);
    Outcome<Mutation> setExperiment(const CallContext& c, const nlohmann::json& definition);
    Outcome<Mutation> deleteExperiment(const CallContext& c, const std::string& id);
    Outcome<Mutation> setTarget(const CallContext& c, const nlohmann::json& definition);
    Outcome<Mutation> deleteTarget(const CallContext& c, const std::string& id);

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(coupling::MatterFabricatorWorkspace&)>& apply);
    Session& s_;
};

// The energy harvester (REQ-CHAT-20261128-119, RES-REH-034): the catalog, the devices and revisions a project keeps,
// every evaluation by name; storing a device and keeping a revision are undoable changes.
class EnergyHarvesterService {
public:
    explicit EnergyHarvesterService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"devices": [...], "revisions": [...]}
    Outcome<nlohmann::json> devices(const CallContext& c);
    // {"operation", "device" | "revision" | "inline", "changes", "stages", ...}: see coupling/HarvesterOperations.h
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    Outcome<Mutation> setDevice(const CallContext& c, const nlohmann::json& definition);
    Outcome<Mutation> deleteDevice(const CallContext& c, const std::string& id);
    // {"id", "label", "device" | "revision" | "inline", "changes", "stages", "parent", "provenance"}
    Outcome<Mutation> keepRevision(const CallContext& c, const nlohmann::json& request);

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Physical information processing (REQ-CHAT-20261128-143, RES-PHC-006, ADR-000259): the catalog of
// physical computing (computation classes, data labels, layers, every kind with its parameters
// and status) and the validation of a design (computing/ComputingDesign.h). Later stages of
// Prompt 36 add the runs. Nothing here changes the project.
// A change made by the Physical Computing Studio's automation (REQ-CHAT-20261128-170): the project
// mutation and what it made (the edited design and its revisions, or the planned study).
struct ComputingChange {
    Mutation mutation;
    nlohmann::json result = nlohmann::json::object();
};

class PhysicalComputingService {
public:
    explicit PhysicalComputingService(Session& s) : s_(s) {}
    // The catalog with an example design.
    Outcome<nlohmann::json> describe(const CallContext& c);
    // {"valid", "issues": [{"path", "message"}], "design" (normalized when valid), "keys": {"design",
    //  "devices": {id: key}, "configurations": {id: key}}, "layers", "realizability": {operation: [...]}}.
    // A document that is not a design (format, version, shape) is refused; an invalid design is a
    // result that lists its issues.
    Outcome<nlohmann::json> validate(const CallContext& c, const nlohmann::json& design);

    // REQ-CHAT-20261128-149, RES-PHC-038, RES-PHC-039: designs kept in the project extension
    // "physical-computing" (setting and deleting are single undoable steps; a stored design is
    // valid), requests (coupling/ComputingRequests.h) run in the calling thread or as a job with
    // cancellation, their results, and their views (plot data and the pipeline of stages).
    Outcome<nlohmann::json> designs(const CallContext& c);
    Outcome<Mutation> setDesign(const CallContext& c, const nlohmann::json& design);
    Outcome<Mutation> deleteDesign(const CallContext& c, const std::string& id);
    // request: {"kind", "design" (inline) or "designId" (stored), ...}.
    Outcome<nlohmann::json> run(const CallContext& c, const nlohmann::json& request);
    Outcome<JobView> start(const CallContext& c, const nlohmann::json& request);
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);
    // {"views": [...], "pipeline": [...]} of a result of run or start.
    Outcome<nlohmann::json> views(const CallContext& c, const nlohmann::json& result);
    // A synthetic acquisition (REQ-CHAT-20261128-151) imported into the laboratory, where no
    // hardware is attached: {"design" | "designId", "configuration", "excitation", "readout",
    // "sampleRate", "duration", "method" (periodic | transient), "settle", "truth":
    // {"<element>.<parameter>": value}, "seed",
    // "fileName", "study", "role"}. The file says it is synthetic; the import keeps its bytes.
    Outcome<LabChange> acquire(const CallContext& c, const nlohmann::json& spec);
    // The Physical Computing Studio's automation (REQ-CHAT-20261128-170, RES-PHC-076): a design edit
    // (coupling::editComputingDesign: a section's object set or removed, a material-state setting) as
    // one undoable step, with the revisions it chained; a result exported ({"result" | "resultId",
    // "format": json | csv}); a laboratory study with its measurement plan for a stored design's
    // configuration (coupling::computingExperimentStudy).
    Outcome<ComputingChange> edit(const CallContext& c, const std::string& designId, const nlohmann::json& edit);
    Outcome<std::string> exportResult(const CallContext& c, const nlohmann::json& spec);
    Outcome<ComputingChange> createExperiment(const CallContext& c, const nlohmann::json& spec);

    static constexpr const char* kExtension = "physical-computing";
    static constexpr const char* kResultKind = "physical-computing";

private:
    Result<computing::PhysicalComputingDesign> designOf(const nlohmann::json& request) const;
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Programmable structures (REQ-CHAT-20261128-140, RES-PGM-040): the structures a project keeps, every
// evaluation by name, design edits and state changes with the core's checks, and transitions that
// move a structure only when they are feasible. See coupling/ProgrammableOperations.h.
class ProgrammableStructureService {
public:
    explicit ProgrammableStructureService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"structures": [documents]}
    Outcome<nlohmann::json> structures(const CallContext& c);
    // {"operation", "structure" | "inline", ...}
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    Outcome<Mutation> setStructure(const CallContext& c, const nlohmann::json& document);
    Outcome<Mutation> deleteStructure(const CallContext& c, const std::string& id);
    // {"structure", "operation", "item" | "id"}
    Outcome<Mutation> edit(const CallContext& c, const nlohmann::json& request);
    // {"structure", "operation": save | define | remove | restore | setState, ...}
    Outcome<Mutation> configure(const CallContext& c, const nlohmann::json& request);
    // {"structure", "from", "to"}: the simulated transition, applied only when feasible
    Outcome<nlohmann::json> transition(const CallContext& c, const nlohmann::json& request);

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// Distributed physical systems (REQ-CHAT-20261128-178, RES-DPS-037, ADR-000303): the systems a project
// keeps, every edit and evaluation by name with the core's checks (coupling/DistributedOperations.h), and
// one network operation per system (initialize, start, pause, step, resume, stop, reset; faults, the
// medium, moves and modes while it runs; coupling/DistributedSession.h). The operations live in the
// session, not in the project: they are runs, not data.
class DistributedSystemService {
public:
    explicit DistributedSystemService(Session& s);
    ~DistributedSystemService();
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"systems": [documents]}
    Outcome<nlohmann::json> systems(const CallContext& c);
    // {"operation", "system" | "inline", ...}
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    Outcome<Mutation> setSystem(const CallContext& c, const nlohmann::json& document);
    Outcome<Mutation> deleteSystem(const CallContext& c, const std::string& id);
    // {"system", "operation", ...}: one edit, validated, as an undoable change
    Outcome<Mutation> edit(const CallContext& c, const nlohmann::json& request);
    // {"system", "action", ...}: {"action", "status", "result"}
    Outcome<nlohmann::json> operate(const CallContext& c, const nlohmann::json& request);
    // The operation of a system (null when none was initialized).
    const coupling::NetworkOperation* operation(const std::string& system) const;

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
    std::map<std::string, std::unique_ptr<coupling::NetworkOperation>> operations_;
};

// Field-programmable constitutive materials (REQ-CHAT-20261128-160, RES-FPCM-032, ADR-000312): the
// workspace a project keeps, every edit and evaluation by name with the core's envelope and fidelity
// checks (coupling/FpcmOperations.h), and the long evaluations (simulate, sweep, compare, wave,
// sensitivity, inverseDesign) as jobs with cancellation, their results kept by the session.
class FieldProgrammableMaterialService {
public:
    explicit FieldProgrammableMaterialService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // The project's workspace document (format resonant.field-programmable-materials).
    Outcome<nlohmann::json> workspace(const CallContext& c);
    // {"operation", "workspace" (inline) | the project's, ...}: nothing changes.
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    // {"operation", ...}: one edit, validated, as an undoable change.
    Outcome<Mutation> edit(const CallContext& c, const nlohmann::json& request);
    // A long evaluation as a job (cancellable); its result is kept by the session.
    Outcome<JobView> start(const CallContext& c, const nlohmann::json& request);
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId);

    static constexpr const char* kResultKind = "field-programmable-materials";

private:
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
};

// The optical engine (REQ-CHAT-20261206-006, RES-COPT-031, ADR-000336): the catalog; the scenes and designs a
// project keeps by name (extension "optics": any optics document, kept with the folder its relative files are
// read from), stored, edited member by member and deleted as undoable changes; every operation of the engine
// (validate, forward, design, analysis, sensitivity, compare) through the one funnel coupling/OpticsOperations,
// now or as a job with progress and cancellation; the results the session keeps (the latest kKeptRuns also in
// full, for analysis, sensitivity and the engine's own outputs, and so is the latest design of each kept scene);
// and their export.
class OpticsService {
public:
    explicit OpticsService(Session& s) : s_(s) {}
    Outcome<nlohmann::json> catalog(const CallContext& c);
    // {"scenes": [{"name", "kind", "title", "origin"}]}
    Outcome<nlohmann::json> scenes(const CallContext& c);
    // {"name", "kind", "document", "baseDirectory", "origin"}
    Outcome<nlohmann::json> scene(const CallContext& c, const std::string& name);
    // Keeps the document `source` names ({"document", "baseDirectory"}, {"example", "selected"}, {"scene"}
    // or {"file"}, which needs the files permission) under `name`, validated by the engine.
    Outcome<Mutation> setScene(const CallContext& c, const std::string& name, const nlohmann::json& source);
    // Sets (null: removes) one member of a kept document - its source, element, target, distribution,
    // media, settings, ... - and validates the whole again.
    Outcome<Mutation> setScenePart(const CallContext& c, const std::string& name, const std::string& part,
                                   const nlohmann::json& value);
    Outcome<Mutation> deleteScene(const CallContext& c, const std::string& name);
    // One operation now (coupling/OpticsOperations.h). The result is kept like a job's; the answer is
    // reduced to the request's "include" and carries its "resultId". Nothing in the project changes.
    Outcome<nlohmann::json> evaluate(const CallContext& c, const nlohmann::json& request);
    // The same as a job: progress and cancellation through JobService; its result is kept by the session.
    Outcome<JobView> start(const CallContext& c, const nlohmann::json& request);
    // A kept result, reduced to `include` ("maps", "geometry", "scene", "all").
    Outcome<nlohmann::json> result(const CallContext& c, const std::string& resultId, const nlohmann::json& include);
    // Writes a kept result into `folder` (the files permission): {"folder", "files", "engineOutputs"}.
    Outcome<nlohmann::json> exportResult(const CallContext& c, const std::string& resultId, const std::string& folder,
                                         const std::vector<std::string>& formats);
    // One of the workspace's six views of a result whose run is still kept (RES-COPT-033): engineering, rays,
    // surface, irradiance, volume or presentation (coupling/OpticsVisualization.h; `options` there).
    Outcome<std::shared_ptr<const coupling::OpticsView>> view(const CallContext& c, const std::string& resultId, const std::string& which,
                                                              const nlohmann::json& options);
    // The same as JSON (coupling::opticsViewJson): the summary, the picture and, with `datasets`, the datasets.
    Outcome<nlohmann::json> viewJson(const CallContext& c, const std::string& resultId, const std::string& which, const nlohmann::json& options,
                                     bool datasets);

    // Keeps a run's result (and its objects); the result's id. On the owner thread.
    std::string addRun(const coupling::OpticsRun& run, const std::string& name, const std::string& jobId, std::uint64_t revision);

    static constexpr const char* kResultKind = "optics";
    static constexpr const char* kExtension = "optics";
    static constexpr std::size_t kKeptRuns = 6;

private:
    coupling::OpticsInputs inputs(const nlohmann::json& request);
    std::shared_ptr<const coupling::OpticsRunObjects> kept(const std::string& resultId) const;
    // `scene`: the kept scene a design was made of ("" otherwise), whose latest design is kept in full beyond the
    // latest kKeptRuns, so that it can still be viewed and analysed (REQ-CHAT-20261206-009).
    void keep(const std::string& resultId, std::shared_ptr<const coupling::OpticsRunObjects> objects, const std::string& scene);
    Outcome<Mutation> change(const CallContext& c, const std::string& operation, const std::string& description,
                             const std::function<Outcome<bool>(Project&)>& apply);
    Session& s_;
    mutable std::mutex mutex_;
    std::deque<std::pair<std::string, std::shared_ptr<const coupling::OpticsRunObjects>>> kept_;
    std::map<std::string, std::pair<std::string, std::shared_ptr<const coupling::OpticsRunObjects>>> sceneDesigns_;  // scene -> its latest design
};

// Every service of one session.
class Services {
public:
    explicit Services(Session& session);
    Session& session() { return session_; }
    ProjectService project;
    SceneService scene;
    GeometryService geometry;
    MaterialService materials;
    EmitterService emitters;
    ArrayService arrays;
    SimulationService simulation;
    JobService jobs;
    ResultService results;
    OptimizationService optimization;
    WorkflowService workflows;
    TransactionService transactions;
    MultiphysicsService multiphysics;
    FunctionalStructureService functional;
    ResonanceService resonance;
    MultiscaleService multiscale;
    MaterialStateService materialState;
    AccountingService accounting;
    LaboratoryService laboratory;
    MatterService matter;
    AdaptiveSystemsService adaptive;
    ApplicationService application;
    ElectricBellService electricBell;
    EnergyHarvesterService energyHarvester;
    PhysicalComputingService computing;
    ProgrammableStructureService programmable;
    DistributedSystemService distributed;
    FieldProgrammableMaterialService fpcm;
    MatterFabricatorService matterFabricator;
    OpticsService optics;

private:
    Session& session_;
};

}  // namespace resonant::services

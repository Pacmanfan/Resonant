# Physical Information Processing: Wave-Field Computing

**Owner of:** `RES-PHC-001..006`
**Source:** REQ-CHAT-20261128-143 (Prompt 36, "Wave-Field Computing and Physical Information Processing"); its stages REQ-CHAT-20261128-144..152 extend this document
**Extended by (later):** Prompt 37, programmable wave-field computing (REQ-CHAT-20261128-163..172), which extends this architecture, its catalog, its design format and its studio instead of building another
**Refines:** `resonance.md` RES-RSN-004 (lumped networks), RES-RSN-006 (Helmholtz resonators); `adaptive_systems.md` (nonlinear dynamics, sensors, actuators); `laboratory.md` (datasets, calibration, validation)
**Decisions:** ADR-000259
**Documents:** `docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md` (audit, capability and dependency map, architecture)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-PHC-001 — Audit and reuse

The milestone starts from an audit of what the application computes, made by reading the
sources and their tests: wave propagation and field solvers, lumped and acoustic resonators,
interference, transfer functions, nonlinear dynamics, sensors and actuators, signal
processing, uncertainty, units and provenance, the laboratory, the visualization engine,
optimization, automation and Demo Studio. The capability and dependency map (reusable,
extended, missing, not supportable without a new solver) is kept in
`docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`. Physical responses are computed by the
existing solvers through backends in `src/core/coupling`; no second physics engine, material
model, geometry model, experimental data model or visualization framework is introduced.
*Verification:* `tools/check_layering.py` (the computing module includes no physics domain, no lumped network, no coupling and nothing of the experiment framework), `PhysicalComputingModel.TheCatalogStatesWhatRunsAndEveryUnitParses` (every backend names the existing solver it uses).

### RES-PHC-002 — Ten layers; the task apart from the device

A physical computing design separates ten layers: information representation, computational
operation, physical network, physical model and simulation, excitation and input encoding,
wave propagation and interaction, readout and decoding, calibration and error
characterization, digital reference, comparative evaluation. A computational task
(representations, operations, operation sequences) names no device. A device names a backend
and a physical network. Whether a device can realize an operation is computed from its
backend's operations, its declared encodings and its channels, with the reasons when it cannot
(or the conditions under which it can); one operation may be realizable by several devices and
one device may realize several operations. The layer map of a design lists the objects of each
layer; wave propagation is always the backend's solver, never the data model.
*Verification:* `PhysicalComputingModel.TheTaskDoesNotDependOnTheDeviceAndADeviceServesSeveralOperations`, `PhysicalComputingModel.TheExampleFillsEveryLayer`.

### RES-PHC-003 — The abstractions, with units and provenance

The design holds: physical computing devices (with their backend, model fidelity, declared
encodings with limits, and stated limitations), physical networks of computational nodes and
couplings, input and output channels (with the physical quantity and its unit), information
encodings, excitation protocols, readouts (sensors, sampling, decoding, calibration), calibration
profiles, noise models, uncertainty models, digital references, benchmark definitions (with
the operating conditions and an explicit system boundary whose figures carry a unit and a
source) and experimental validation records (datasets with their role, label and, for imported
data, the SHA-256 of the original file). Every parameter is checked against its kind in the
catalog: unknown names, missing required parameters, a unit of the wrong dimension and values
outside the range are refused; a value written in another unit of the same dimension is
converted. A coupling is either a physical element of a domain (spring, damper, acoustic neck,
free-field path), which must join nodes of that domain, or abstract connectivity, from which no
backend builds an element: a graph edge is not a wave path unless the physical model makes one.
An encoding must be one its device declares on that channel and lie inside the declared limits.
One measurement cannot both calibrate and validate.
*Verification:* `PhysicalComputingModel.ParametersCarryUnitsAndAreConvertedOrRefused`, `PhysicalComputingModel.EveryReferenceResolvesAndEveryEncodingIsOneTheDeviceDeclares`, `PhysicalComputingModel.AGraphEdgeIsNotAWavePathUnlessThePhysicalModelMakesOne`.

### RES-PHC-004 — Five kinds of computation and the labels of data

Every computed or measured output carries a computation record with one of five classes:
**physical** (an actual physical system performed the operation and was measured; the record
names the measured data and is labelled imported- or live-experimental), **simulated** (a
solver of the application; the solver is named; labelled simulated, or calibrated-model /
independently-validated with the measurements it rests on), **reduced-order** (a reduced-order
or analytical model; it states the physical effects it omits), **digital** (conventional
digital computation of the operation: a reference, labelled reference or synthetic) and
**hybrid** (physical dynamics perform part and digital computation the rest; the split is
stated). The data labels are synthetic, simulated, imported-experimental, live-experimental,
calibrated-model, independently-validated and reference. A record that claims more than its
class allows is refused, so a simulated or digital result can never be presented as a physical
computation.
*Verification:* `PhysicalComputingModel.TheFiveComputationClassesAndTheDataLabelsAreDistinctAndNamed`, `PhysicalComputingModel.AComputationRecordClaimsOnlyWhatItsClassAllows`.

### RES-PHC-005 — Versioned, reproducible configurations

A design is a JSON document with a format (`resonant.physical-computing`) and a version; a
document of a later version is refused with both versions named, and an unversioned one is
refused. Reading is strict: an unknown field is refused with its place in the document, so a
misspelt parameter never passes silently. A design, a device and a configuration carry an id, a
revision and a parent key; their content key is the SHA-256 of the canonical document without
names, descriptions, identity and provenance, so the same physical content gives the same key
whoever wrote it, and any physical change gives another. A configuration's key includes its
device's. A new revision is one higher than the previous and records the previous key; a
revision that changes nothing physical, or another object's id, is refused. A configuration
holds parameter values over its device's, couplings switched off and the channels in use.
*Verification:* `PhysicalComputingModel.ContentKeysIdentifyThePhysicalContentAndRevisionsAreChained`, `PhysicalComputingModel.DocumentsAreVersionedAndReadStrictly`, `PhysicalComputingModel.ADesignRoundTripsThroughJsonAndItsNormalizedFormIsValid`.

### RES-PHC-006 — The catalog and the service

The catalog lists every kind a design may name (representations, operations, nodes,
couplings, channel quantities, encodings, excitations, sensors, decodings, noise sources,
uncertainty methods, reference methods, metrics, system-boundary components, backends) with its
parameters (type, SI unit, range, whether required) and its status: **implemented** (executed,
with its independent reference named) or **specified** (accepted by the data model, executed by
the named later request and refused until then; never given a substitute). The
PhysicalComputingService describes the catalog with an example design and validates a design
(its issues with their places, the normalized design, the content keys, the layer map and the
realizability of each operation); a document that is not a design is refused. Both are read-only
and available through the automation API, the Python client and MCP.
*Verification:* `PhysicalComputingService.DescribesTheCatalogAndValidatesADesign`, `python/tests/test_physical_computing_api.py`, `AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods`.

# ADR-000303: The Distributed Physical Systems Studio is a resumable engine, one service and the visualization engine

**Status:** ACCEPTED
**Date:** 2026-12-03
**Request:** REQ-CHAT-20261128-178 (Prompt 38, stage 6 of 8)
**Requirements:** RES-DPS-032..037 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000281 (the description), ADR-000283 (the network operator), ADR-000286
(sensing, messages, clocks and coordination), ADR-000288 (material ports), ADR-000289 (faults,
resilience and the network ledger), the visualization data model (RES-VIS), the automation API
(ADR-000235), and the pattern of the programmable structures' workspace (ADR-000258)
**Documents:** `docs/distributed/STUDIO_AND_AUTOMATION.md`

## Context

Stage 6 asks for four things around the network that stages 1 to 5 built:

- **A studio:** a network editor, node inspection, network operation (initialize, start,
  pause, step, resume, stop, reset; faults, the environment, objectives and nodes changed;
  strategies compared; simulated time apart from wall-clock time) and network analysis.
- **Visualization:** the physical network, the wave field, the material state, the distributed
  control and the energy accounting, driven by results, never showing information flow as
  energy flow or the reverse.
- **Automation:** reusable APIs and MCP tools for all of it, consistent with the existing
  services, with nothing reachable only through the user interface.
- **One implementation:** the request asks for one data model and one implementation per
  abstraction, with no parallel systems.

Stage 3's `runCoordination` executes a whole run in one call. A run can be neither paused nor
changed while it goes, so the operation the request describes cannot be built on it as it was.
Replaying a run from its start to every new epoch would give the right answers at a cost growing
with the square of the run's length. Its wall-clock time would then not be the time the epochs
took.

## Decision

1. **The engine is resumable** (`coupling::CoordinationEngine`):
   - The state of `runCoordination` between epochs is kept in the engine. One `step()` is one
     pass of the old loop, the same code. `runCoordination` is the engine stepped to its end.
   - The existing stage-3 to 5 tests run unchanged. A new test checks that a run paused and
     resumed is the batch run bit for bit.
   - Changes are scheduled events (`schedule`): a fault, a move, a change of the medium
     (`EnvironmentChange`, new) or an operating state (`ModeChange`, new). Each takes effect at
     the first epoch at or after its time, which must not lie before the next epoch. A live
     change is therefore the same as the same change planned before the run, and the test
     checks it.
   - A change of the medium acts on the true physics only. The nodes are not told, and the
     description that model-phase uses is unchanged.
2. **A session operates the engine** (`coupling::NetworkOperation`):
   - The states are idle, initialized, running, paused and stopped; transitions that do not
     apply are refused.
   - Reset restores the initialized run and drops the changes, which stay in the log.
   - Simulated time and wall-clock time are kept and reported apart, with their ratio.
   - Edits of the system act from the next initialization, because a run keeps the system it
     was initialized with.
3. **Every edit and evaluation is a named operation of the core**
   (`coupling::editDistributed`, `evaluateDistributed`), as for programmable structures:
   - An edit rewrites the system document and is accepted only when `System::validate`
     accepts the result.
   - The views are core functions: `filterNetwork`, `inspectNode`, `analyzeNetwork`.
   - The studio, the service and the automation clients call the same functions.
4. **The datasets are the visualization data model** (`coupling::distributedScene`):
   - No new renderer. Datasets are grouped by domain, the energy pathway comes from the network
     ledger through `visualization::energyPathway`, and every control series shares the run's
     time axis.
   - Physical datasets carry power or travel time; information datasets carry latency, counts
     or categories.
   - The particle velocity is the momentum equation of each compact monopole; a test checks it
     against central differences of the field and against the closed-form intensity of a
     monopole.
   - The studio registers the datasets in the visualization workspace and adds a layer.
5. **One service** (`DistributedSystemService`, `proto/resonant/v1/distributed`) with seven RPCs
   (the seven MCP tool rows follow: `python/resonant_api/mcp.py` was held by another request when
   this stage was published):
   - Edits are undoable changes of the project. Operations are held by the service for the
     session, since they are runs, not project data.
   - Reading an operation needs Read; changing it needs Modify.
   - A reproducible study is exported with its system, inputs, seeds, model versions, content
     key and results, and replayed.
6. **The studio is one panel** (`DistributedPanel`, a `.ui` form) with a map (`NetworkView`):
   - The map draws physical couplings solid and information channels dashed, filters them and
     moves nodes by dragging.
   - The panel's tabs are Network (the editor), Inspector, Operation (with the strategy
     comparison), Analysis and Visualization.

## Consequences

- **The run is no longer one function:** stage 7 (laboratory integration) and Demo U can drive a
  run epoch by epoch and change it as it goes, with the same physics as a batch run.
- **Sessions are memory only:** an operation does not survive the session. A reproducible study
  is the persistent form.
- **What is not offered, and stated:**
  - changes of the system's structure during a run (they act at the next initialization);
  - anisotropy and orientation of the lumped material ports;
  - reflection from walls;
  - the field between epochs.
- **One more service** joins the protobuf reference; its MCP tool rows are an open item.

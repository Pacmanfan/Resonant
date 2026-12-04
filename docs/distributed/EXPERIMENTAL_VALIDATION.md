# Distributed physical systems in the laboratory

**Status:** current (REQ-CHAT-20261128-179, RES-DPS-038, -039, ADR-000319). Prompt 38, section 15.
Code: `src/core/coupling/DistributedLaboratory.h`; the laboratory's own code
(`docs/experiments/LABORATORY_ARCHITECTURE.md`); the evaluation `laboratory` of
`DistributedSystemService.EvaluateDistributed`.

Measurements of several physical nodes are compared with the network models through the laboratory's
records; nothing is merged and nothing is assumed synchronous.

| Request item | How |
|---|---|
| Import measurements from several nodes | the laboratory's import (each file kept under its digest); a file names its node in its metadata (`# node:`); in the studio, records `{id, node, interface, sensor, source, label, time, values}` |
| Associate them with nodes and interfaces | `associate`: each record's node, interface and sensor checked against the system |
| Align timestamps; estimate synchronization offsets | `align`: a shared acoustic event (a pulse from a stated position) in every record; each node's offset is its lag against the reference node's record less the difference of the propagation delays, with its uncertainty (the sampling and the positions); the method and the reference are recorded with the offsets |
| Keep each source's identity and timing | records are never merged: each keeps its node, source and own clock; the alignment is a record beside them, applied only where asked |
| Compare local measurements with predicted states | `nodes`: measured phasors at the sensors against the coupled network, each node's phase corrected by its offset; E_n with the alignment's uncertainty as a phase uncertainty |
| Compare the network's field with measurements | `field`: field points' magnitudes against the network's field |
| Calibrate node-specific parameters | the laboratory model `distributed.node-transfer` (a node's transfer over frequency) with the ports' parameters, the nodes' positions and the sound speed as parameters; applied, a new revision of the system beside the original |
| Evaluate communication-channel models | `channels`: a message log's latency (offsets removed) and loss against each channel's model |
| Assess coupling-model accuracy; isolated against coupled | `nodes` reports the coupled model's and the isolated (direct paths) model's errors and which explains the data |
| Uncertainty, calibration history, provenance, independent validation | the laboratory's budgets, calibration and validation records (validation refused on the calibration's data); a revision names its parent and its fitted values |
| Validation reports | `report`: node behaviour, physical coupling, communication, cooperative performance, each with its status and data labels |

## Synthetic campaigns (no network was built)

`synthetic` generates a campaign from a stated "built" network: node clock offsets, port parameters or
positions, the sound speed, noise and a seed - pulse records of a shared event, phasors under a drive, a
message log, and transfer files for the laboratory - all labelled synthetic. They verify the method;
they are not evidence about the network. The repository holds no measurement of a distributed system, so
nothing here is experimentally validated, and every report says so.

## Example

`DistributedLaboratory.*`: CAN-1's nodes with offsets from -80 to 200 us; the alignment recovers each
within its uncertainty (about 1 us); aligned, the node states agree with the coupled model, unaligned they
do not; the isolated model explains less; the channels agree with their models only once the offsets are
removed; node N2 standing 2 cm off is found within 2 mm from its transfer to the target, validated on a
second run, and kept as revision 2 of the system beside the original.

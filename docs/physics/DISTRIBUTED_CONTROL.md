# Distributed sensing, messages, clocks and coordination

Prompt 38, stage 3 (REQ-CHAT-20261128-175; requirements RES-DPS-014..020 in
`docs/requirements/distributed_physical_systems.md`; decision ADR-000286). Code:

- `src/core/coupling/DistributedSensing.{h,cpp}`
- `src/core/coupling/DistributedMessaging.{h,cpp}`
- `src/core/coupling/DistributedCoordination.{h,cpp}`

Tests: `tests/core/test_distributed_control.cpp`.

## What a node knows

A node knows the world only through two things:

- **its instruments**, read against its own clock;
- **the messages it receives.**

A run records three things separately for every node:

| Record | Definition |
|---|---|
| The true field at its sensor | from the network operator, `docs/physics/DISTRIBUTED_NETWORK.md` |
| What the sensor reported | its measurement |
| What its Kalman filter made of it | its estimate |

### Instruments

A pressure sensor reports the complex amplitude of the field over one control period, as a
lock-in amplifier does. The steps, in order:

| Step | Effect |
|---|---|
| clock | P -> P e^{-j w delta(t)}, delta the node's offset (local time minus true time) |
| bandwidth B | y <- y + (x - y)(1 - e^{-2 pi B dt}) |
| drift | a bias growing by `driftPerSecond` t |
| `control::Sensor` on each component | gain error, bias, noise, saturation (per component), quantization, calibration, latency, dropouts |
| failure | *dead*: no reading; *stuck*: the last reading repeats, valid as far as the node can tell |

With a sample rate f_s and noise sigma per raw sample, a component of a reading over a control
period T carries sigma sqrt(2 / N), with N = f_s T: the standard deviation of a lock-in estimate
over N samples.

### Estimation

`control::KalmanFilter` on the state [Re P, Im P] with A = I and C = I:

- the random walk's variance per update says how fast the field may change (by default 1 % of
  the measurement variance);
- the measurement variance is the sensor's stated standard uncertainty squared;
- the normalized innovation squared has mean 2 when the stated noise is the true one, and the
  test checks this;
- for a constant field the posterior variance falls as sigma^2 / n.

No unscented Kalman filter is added. The estimated states here (a phasor, a clock offset) are
linear in their models, where the Kalman filter is exact.

## Messages

A message carries:

- its kind, from the closed list;
- a sequence number per sender;
- the sender's local time stamp, an expiry, a topic and a payload;
- its size in bits.

The receiver applies the protocol:

- **duplicates** (a sender and sequence already seen) are dropped and counted;
- **expired** messages (the receiver's clock past stamp + expiry) are dropped;
- **stale** ones (older than the maximum age) are flagged, and no law uses them;
- **reliable** messages are acknowledged; the sender repeats them after a time-out (three
  latencies by default), so a lost acknowledgment makes a duplicate.

### Digital channels

| Quantity | Value |
|---|---|
| latency | stated latency + bits / bandwidth |
| loss | the stated probability |
| energy | bits x energy per bit |

### Wave-mediated channels (acoustic, mechanical)

The sender keys M tones, `symbolRate` apart from the carrier, at its actuator's signalling
amplitude Q. The physics comes from the network operator and the receiver's sensor:

- **received amplitude:** A = |p| at the receiver's sensor, from the network operator, all
  scattering included.
- **noise:** the receiver's sensor noise sigma per sample at f_s, plus any in-band operating
  field a_i, counted as Gaussian noise of variance a_i^2 / 2. Its one-sided density is
  N0 = 2 (sigma^2 + a_i^2 / 2) / f_s.
- **energy per symbol:** Es = A^2 T_s / 2.
- **detection:** noncoherent orthogonal M-FSK (Proakis 4.5-43),
  P_s = sum_{n=1}^{M-1} (-1)^{n+1} C(M-1, n) / (n+1) e^{-n/(n+1) Es/N0}. For M = 2 this is
  e^{-Es / 2N0} / 2.
- **message:** a message of n symbols arrives with probability (1 - P_s)^n, after the travel
  time plus n T_s.
- **energy:** the actuator's injected power over n T_s.

A digital message is never represented as a wave. A wave-mediated channel names its couplings
(RES-DPS-004).

## Clocks

Local time = t + offset + drift t (+ jitter per time stamp) - correction. The phase a clock
offset makes at frequency f is 2 pi f delta:

- a phasor read against a local clock carries e^{-j w delta};
- a phasor emitted against it carries e^{+j w delta}.

**Phase conjugation** of a pilot carries the offset twice. The emitter reads
H e^{-j w delta} and emits its conjugate, which leaves the emitter as conj(H) e^{+2 j w delta}.
For emitters of contribution magnitudes w_i at the target, the coherence is

    |sum w_i e^{2 j w delta_i}|^2 / (sum w_i)^2

and for Gaussian offsets of standard deviation sigma its expectation is
exp(-(2 w sigma)^2). At 1 kHz, sigma = 50 us keeps 67 % of the focused intensity (it costs a third).

**An open-loop model** (set -arg H against each node's clock) carries the offset once:
|sum w_i e^{j w delta_i}|^2 / (sum w_i)^2.

**Synchronization** messages carry the sender's time stamp; the receiver stamps the arrival
with its own clock and subtracts the channel's nominal latency. Then:

| Mode | Update | Error dynamics |
|---|---|---|
| reference | correction += g x measured offset | x <- (1 - g) x |
| consensus | correction += eps x sum over neighbours of the measured offsets, applied together after the epoch's messages | x <- (I - eps L) x |

## The coordination engine

`runCoordination` advances the system in control epochs of length T (quasi-static: each epoch
is the network operator's steady state; a warning is given when T < 5 x the longest
propagation delay). In each epoch:

1. Actuators move towards their commands (first-order lag of their response time) and emit
   against their clocks.
2. The field: `solveNetwork` on the physical system. The physical system is the described one,
   changed by any moves of the run.
3. Sensors read the field; readings become available after their latency; Kalman filters
   update.
4. Messages that arrived pass the protocol and are acted on.
5. Laws run with what their node has.
6. Synchronization corrections are applied.
7. Everything is recorded.

### The laws

**pilot**: in the pilot slots (pilotEpochs every pilotPeriod, and any slot a supervisor
ordered), the target emits at full amplitude.

**phase-conjugation**: during a slot the node is silent and listens. After it, the node sets
its command to A_max conj(m) / |m| from its last slot reading m. This is focusing by
reciprocity: it needs no message, only the physical pilot. Without a valid pilot reading it
holds its last command.

**phase-stepping**: for each commanded unit, in turn, it commands the unit's phase plus
0, pi/2, pi, 3 pi/2. After each step it waits until the target's next report reflects it
(two epochs of pipeline plus the channels' latencies). From the four reports
m_k = |a + b e^{j(theta + k pi/2)}|^2 it forms

    c = ((m0 - m2) - j (m1 - m3)) / 4

and sets theta <- theta - arg c, the phase that maximizes the reported objective. It runs
`passes` passes. Static clock offsets are absorbed, because the measurement is through the
same clocks.

**model-phase**: sets each node to -arg H_target,i of the network operator of the system as
described. This is model knowledge, labelled as such, and open loop.

**supervise**: keeps the best reported objective. When `patience` reports in a row fall below
`degradation` x best, it orders a pilot slot for every pilot and conjugation node, and switches
nodes that report a failed sensor to fallback (silent).

**Reports:** every node whose policy sends measurements reports its latest reading's |p|^2 at
its policy rate, except during its own pilot.

### The architectures

| Architecture | Runs |
|---|---|
| Centralized | the central node runs phase-stepping (or model-phase) over every driven node; the target reports to it |
| Hierarchical | the supervisor gives each group's regional controller its turn (objective update); the regional controller steps its group once and reports done (health status); the supervisor then steps each group's common phase through its regional controller, which rotates its members |
| Decentralized | pilot and phase-conjugation; no message is needed |
| Hybrid | pilot and phase-conjugation under supervise |

### What a run reports

- the true objective and the optimum, per epoch (every driven node at its largest amplitude
  with ideal phases, on the true network of that epoch), and the efficiency
  (|p| / optimum)^2 over the run and its last tenth, over the epochs without a pilot: in a pilot
  slot the target hears its own pilot (the record's `pilot` marks those epochs), so the ratio there
  says nothing about the emitters' focus;
- the measurement and estimation errors;
- the message flow;
- every channel's statistics (sent, delivered, lost, duplicates, expired, retransmissions,
  energy, latency; for wave channels Es / N0 and the error probability of a 64-bit message);
- the control and communication energy;
- the decisions with their reasons;
- the assumptions, the warnings, and what was not executed.

## Stability

| Function | What it gives | Covers |
|---|---|---|
| `delayedCorrectionStability(g, d)` | the roots of z^{d+1} - z^d + g by its companion matrix; closed forms 0 < g < 2 (d = 0) and 0 < g < 1 (d = 1) | the reference synchronization loop and any delayed phase-correction loop |
| `consensusStability(L, eps)` | the eigenvalues 1 - eps lambda of I - eps L; the disagreement modes decay when eps lambda_max < 2; the agreement mode is neutral, so the mean is kept | a symmetric graph with every message delivered |
| `iterationStability(F, x*)` | the spectral radius of the Jacobian at a fixed point | local only, stated |

Phase stepping is a finite sequence and phase conjugation a one-shot map per pilot; neither is
an iteration with a stability question. The run reports no stability statement for them.

## Limits

- **Quasi-static epochs:** the transient of the field within an epoch is not simulated.
- **Laws:** only phase control of acoustic volume-velocity actuators at one frequency.
- **Mechanical channels:** need a mechanical sensor and actuator on each end and the
  mechanical network of stage 2.
- **Messages:** latency is fixed per channel (no queueing or contention).
- **No learning-based policy exists.**

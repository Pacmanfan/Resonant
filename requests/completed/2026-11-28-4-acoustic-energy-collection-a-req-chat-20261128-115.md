# Request: # 4. Acoustic energy collection and propagation

The incident acoustic field is 

**Request ID:** REQ-CHAT-20261128-115
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 4. Acoustic energy collection and propagation

The incident acoustic field is the input energy source.

Implement the necessary acoustic models using existing RESONANT solvers wherever possible.

The model must account for the parameters that materially influence energy capture:

- Incident pressure amplitude.
- Frequency and frequency spectrum.
- Waveform and temporal variation.
- Source distance and geometry, where relevant.
- Propagation medium and its properties.
- Boundary conditions.
- Acoustic impedance.
- Reflection and transmission.
- Absorption and dissipative losses.
- Spatial distribution of incident energy.

Support both:

**Single-frequency excitation**

Useful for identifying resonant behavior and measuring frequency response.

**Frequency-swept and broadband excitation**

Useful for measuring operating bandwidth, robustness, and performance under realistic environments.

Where supported, permit time-dependent excitation.

The application must distinguish incident acoustic intensity from pressure amplitude. Do not treat pressure amplitude as equivalent to energy flux.

For a plane progressive harmonic acoustic wave, the implementation should use the appropriate relationship between pressure, particle velocity, and intensity. For example, under the applicable plane-wave assumptions:

\[
I = \frac{p_{\mathrm{rms}}^2}{\rho c}
\]

where:

- \(p_{\mathrm{rms}}\) is RMS acoustic pressure.
- \(\rho\) is the medium density.
- \(c\) is the speed of sound.

This relationship must not be applied indiscriminately to standing waves, near fields, or arbitrary acoustic fields.

Use the appropriate local intensity or energy-flux formulation for the actual field model.

## 4.1 Collection geometry

Allow the user to define:

- Collector aperture.
- Resonator entrance geometry.
- Acoustic channel dimensions.
- Tapered or shaped collection structures.
- Reflective and absorptive surfaces.
- Focusing structures.
- Coupling interfaces between the acoustic and mechanical domains.

Where appropriate, calculate the effective acoustic collection area and compare it with the physical aperture.

Do not imply that a passive structure creates energy or increases total available energy. It may redistribute, concentrate, reflect, or redirect energy, subject to conservation and losses.

# 5. Mechanical resonator engineering

Implement the mechanical energy-capture component as a first-class design object.

Support the geometries that the existing mechanical infrastructure can reliably model, prioritizing:

- Cantilever resonators.
- Membrane or plate resonators.
- Beam-based resonators.
- Tuned mechanical masses.
- Multiple coupled resonators.
- Resonator arrays.

The user must be able to define:

- Geometry and dimensions.
- Mass distribution.
- Density.
- Elastic properties.
- Damping.
- Boundary conditions.
- Mechanical coupling.
- Attachment and support conditions.
- Transducer placement.

Reuse the existing modal-analysis and forced-response infrastructure.

## 5.1 Resonance characterization

Calculate and display:

- Natural frequencies.
- Mode shapes.
- Modal participation.
- Frequency response.
- Displacement.
- Velocity.
- Acceleration.
- Stress and strain.
- Mechanical energy storage.
- Damping losses.

Identify the frequency at which useful energy transfer to the electrical domain is maximized.

Do not assume this is always the undamped natural frequency or the maximum-displacement frequency.

Electrical loading can alter effective mechanical damping and resonance behavior. Where the coupled model supports it, demonstrate and quantify this interaction.

## 5.2 Coupled resonators

Allow multiple resonant elements to be configured in a common structure.

Support coupled modes and frequency splitting where the underlying mechanical model can calculate them.

A future design may use several resonators tuned to different frequencies to increase usable bandwidth.

Do not represent a collection of independent resonators as a coupled system unless their mechanical interaction is actually modeled.

# 7. Piezoelectric energy conversion

Reuse the piezoelectric model developed for Milestone 30.

The electrical conversion stage must be physically coupled to the mechanical resonator.

Use the appropriate constitutive formulation, such as:

\[
T = c^E S - e^T E
\]

\[
D = eS + \epsilon^S E
\]

where:

- \(T\) is mechanical stress.
- \(S\) is mechanical strain.
- \(c^E\) is stiffness at constant electric field.
- \(e\) is the piezoelectric coupling matrix.
- \(E\) is electric field.
- \(D\) is electric displacement.
- \(\epsilon^S\) is permittivity at constant strain.

Use the existing implementation's actual conventions and verify tensor orientation, sign conventions, and units.

Allow the user to define:

- Piezoelectric material.
- Transducer geometry.
- Electrode configuration.
- Polarization direction.
- Transducer placement.
- Electrical connection.
- Mechanical attachment.
- Electrical boundary conditions.

Calculate the electrical output supported by the selected model:

- Open-circuit voltage.
- Short-circuit charge or current.
- Loaded voltage.
- Loaded current.
- Instantaneous power.
- Average power.
- Electrical energy delivered over an interval.

Where spatially resolved electrical fields are available, provide their distribution and relevant derived quantities.

Do not infer electrical output from mechanical displacement using an arbitrary conversion coefficient when a constitutive model is available.

## 7.1 Electrical load matching

Integrate the electrical load model.

At minimum, support the existing validated load types, prioritizing:

- Open circuit.
- Short circuit.
- Resistive load.
- Capacitive load.
- RC load.

Permit parameter sweeps across load resistance and capacitance.

Identify the load conditions that maximize useful output for a defined operating condition.

Report the operating conditions under which the result is valid.

If the existing circuit infrastructure supports rectification, power conditioning, or energy storage, integrate those models.

Otherwise, clearly mark them as future extensions. Do not simulate a rectifier or battery using an unexplained efficiency multiplier.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Allow, Implement, Integrate, Milestone
  - evidence: 'Implement' [body]; 'Support both' [body]; 'should use' [body]; 'Allow' [body]; 'creates' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 2 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Coupled device simulation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 2 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Coupled device simulation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000110
- Evidence: pending

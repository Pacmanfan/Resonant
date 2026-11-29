# Request: # PROMPT 34 — ADAPTIVE RESONANT SYSTEMS
## Nonlinear Dynamics, Intelligent Reson

**Request ID:** REQ-CHAT-20261128-123
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:59-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROMPT 34 — ADAPTIVE RESONANT SYSTEMS
## Nonlinear Dynamics, Intelligent Resonance Tracking, Feedback Control, and Adaptive Energy Capture

**Project:** RESONANT — Wave Field Engineering Studio  
**Milestone:** 34  
**Type:** Major physics, dynamics, and control-system capability  
**Priority:** Foundational engineering expansion

---

# 1. Mission

Implement a general-purpose **Nonlinear Dynamics and Adaptive Resonant Systems** capability in RESONANT.

The objective is to extend the application from analyzing structures and systems with fixed properties into engineering systems whose dynamic behavior can change in response to excitation, operating conditions, sensor measurements, and control inputs.

Real physical systems do not always behave linearly.

Their resonant frequencies can depend on amplitude. Their stiffness can change with deformation. Their damping can depend on velocity, temperature, or material state. Multiple resonators can interact. Their response can exhibit hysteresis, bifurcations, mode coupling, and complex transient behavior.

Furthermore, an engineered system may need to change its operating state dynamically to maintain performance as its environment changes.

RESONANT must gain the ability to model, analyze, control, and optimize these behaviors.

This milestone establishes five integrated capabilities:

1. Nonlinear physical dynamics.
2. Resonance tracking and adaptive tuning.
3. Feedback control and state estimation.
4. Adaptive multi-resonator systems.
5. Joint physical and control-system optimization.

The initial flagship application will be an adaptive resonant energy harvester building on Milestone 33.

However, the architecture must be domain-independent and reusable across mechanical, acoustic, electrical, and other supported physical systems.

**The goal is not to make a system appear intelligent. The goal is to calculate and demonstrate how a physical system responds to changing conditions, what control action it takes, whether that action is stable, and whether it produces a measurable improvement.**

---

# 2. Architectural reconnaissance

Before implementation, audit the existing application.

Inspect:

- Mechanical dynamics and structural solvers.
- Modal analysis and forced response.
- Electric Bell and coupled energy-conversion infrastructure.
- Resonant Energy Harvester from Milestone 33.
- Acoustic propagation and metamaterial systems.
- Architected matter and dynamic material state.
- Existing transient and frequency-domain solvers.
- Optimization and inverse-design infrastructure.
- Experimental Laboratory.
- Measurement acquisition and signal-processing infrastructure.
- Automation and scripting systems.
- Universal Scientific Visualization Engine.
- Demo Studio.
- Project serialization and revision management.

Identify existing capabilities that can be reused.

In particular, determine whether the application already contains:

- Time-domain integration.
- Nonlinear constitutive models.
- State-space representations.
- Differential-equation solvers.
- Parameter sweeps.
- Eigenvalue analysis.
- Signal filtering.
- Feedback or automation primitives.
- Sensitivity analysis.
- Uncertainty propagation.

Do not duplicate existing functionality.

Create an architecture map and capability matrix identifying:

- Implemented and reusable.
- Implemented but requiring extension.
- Missing and required.
- Deferred to future milestones.

Verify implementation through source inspection and tests. Do not infer capability from class names or documentation alone.

---

# 3. General nonlinear dynamics framework

Establish reusable infrastructure for nonlinear dynamic systems.

A nonlinear system should be representable through a general state evolution model:

\[
\dot{x}=f(x,u,p,t)
\]

\[
y=g(x,u,p,t)
\]

where:

- \(x\) is the system state.
- \(u\) is the external input or control input.
- \(p\) is the parameter set.
- \(t\) is time.
- \(y\) is the observable output.

For second-order mechanical systems, support an appropriate formulation such as:

\[
M(q)\ddot q+C(q,\dot q)\dot q+K(q)=F(q,\dot q,u,t)
\]

The framework must accommodate nonlinear forces, nonlinear damping, nonlinear stiffness, coupled states, and time-varying parameters where supported.

The model must distinguish between:

- Physical state variables.
- Model parameters.
- External excitation.
- Control inputs.
- Measured outputs.
- Derived observables.

Preserve units and dimensional consistency throughout.

## 3.1 Nonlinear model components

Create reusable nonlinear model components rather than hardcoding nonlinear behavior into individual applications.

Prioritize:

- Polynomial stiffness.
- Amplitude-dependent stiffness.
- Nonlinear damping.
- Velocity-dependent drag.
- Nonlinear restoring forces.
- Piecewise constitutive behavior.
- Saturation.
- Dead zones.
- Hysteresis models where supported.
- State-dependent parameters.
- Coupled nonlinear forces.

Each model component must expose its mathematical definition, parameters, units, applicable range, and known limitations.

Do not permit arbitrary nonlinear expressions to bypass dimensional or numerical validation.

## 3.2 Nonlinear oscillator foundation

Implement a validated nonlinear oscillator reference model.

Start with the Duffing oscillator:

\[
m\ddot{x}+c\dot{x}+kx+\alpha x^3=F\cos(\omega t)
\]

where:

- \(m\) is mass.
- \(c\) is damping.
- \(k\) is linear stiffness.
- \(\alpha\) is the cubic stiffness coefficient.
- \(F\) is forcing amplitude.
- \(\omega\) is forcing angular frequency.

Support:

- Hardening behavior.
- Softening behavior.
- Linear behavior as a limiting case.
- Free response.
- Forced response.
- Transient response.
- Steady-state response.

The model must demonstrate amplitude-dependent resonance and distinguish hardening from softening behavior.

Use analytical or independently established numerical reference cases to validate the implementation.

---

# 4. Nonlinear resonance analysis

Extend resonance analysis beyond linear frequency-response curves.

Implement a nonlinear resonance analysis framework capable of identifying changes in response as excitation amplitude and frequency vary.

Support:

- Frequency sweeps.
- Amplitude sweeps.
- Upward and downward frequency sweeps.
- Transient response analysis.
- Steady-state response detection.
- Amplitude-dependent resonance.
- Hysteresis.
- Multiple stable response branches where supported.
- Jump phenomena.
- Nonlinear mode interaction where supported.

## 4.1 Frequency-response analysis

A conventional linear frequency-response curve is insufficient for nonlinear systems.

Provide nonlinear response diagrams showing response amplitude as a function of excitation frequency and amplitude.

Allow the user to compare:

- Linear prediction.
- Nonlinear steady-state response.
- Transient response.
- Up-sweep behavior.
- Down-sweep behavior.

Do not assume that the steady-state solution is unique.

Where multiple response branches exist, show the branches and their stability status when that status has been established.

## 4.2 Bifurcation analysis

Implement a staged bifurcation-analysis capability.

Prioritize:

- Saddle-node bifurcations.
- Period-doubling behavior.
- Limit cycles.
- Hopf bifurcations where the underlying model supports their identification.
- Parameter-dependent stability changes.

Provide parameter continuation where feasible.

Use established numerical methods and validation cases.

Do not label a change in a plotted curve as a bifurcation without evidence from the appropriate mathematical analysis.

## 4.3 Stability analysis

For equilibrium states and periodic responses, provide stability analysis appropriate to the system.

Potential techniques include:

- Linearization around equilibrium.
- Eigenvalue analysis of the linearized system.
- Jacobian analysis.
- Floquet multipliers for periodic solutions.
- Lyapunov-based methods where supported.

Clearly distinguish local stability from global stability.

Do not imply that a locally stable equilibrium guarantees stability under arbitrary disturbances.

---

# 5. Nonlinear coupling and interacting resonators

Extend the dynamics framework to systems containing multiple interacting resonators.

Support:

- Mechanically coupled oscillators.
- Coupled resonant beams.
- Coupled membranes.
- Resonator arrays.
- Nonlinear coupling terms.
- Amplitude-dependent coupling where supported.
- Shared support structures.
- Coupled resonator and transducer models.

Investigate:

- Mode splitting.
- Energy transfer between resonators.
- Internal resonance.
- Nonlinear synchronization.
- Energy localization.
- Beating.
- Mode interaction.
- Energy exchange between coupled modes.

Use appropriate mathematical models for each effect.

For example, coupled Duffing oscillators may be represented as:

\[
m_1\ddot{x}_1+c_1\dot{x}_1+k_1x_1+
\alpha_1x_1^3+
k_c(x_1-x_2)=F_1(t)
\]

\[
m_2\ddot{x}_2+c_2\dot{x}_2+k_2x_2+
\alpha_2x_2^3+
k_c(x_2-x_1)=F_2(t)
\]

Extend the model only as required by the actual physical configuration.

Do not treat independently simulated resonators as a physically coupled array.

## 5.1 Energy transfer visualization

Use the existing visualization engine to show energy exchange between resonators.

Display:

- Individual resonator energy.
- Total system energy.
- Coupling energy where defined.
- Dissipation.
- External work.
- Energy transfer over time.

The visualization must reflect actual calculated state variables.

---

# 6. Adaptive physical systems

Introduce a general adaptive-system architecture.

An adaptive system must be capable of changing one or more physical or operational parameters in response to a defined objective, measurement, or control policy.

Examples include:

- Adjustable stiffness.
- Adjustable damping.
- Variable effective mass.
- Tunable resonant boundary conditions.
- Adjustable transducer loading.
- Switchable resonant elements.
- Configurable coupling.
- Variable geometry where an actual actuator model exists.
- Material-state adjustment where supported.

Distinguish between three categories:

**Passive adaptation**

The system changes its response through inherent physical nonlinearities or passive mechanisms.

**Active adaptation**

An external actuator or control system changes a physical parameter.

**Computational adaptation**

The controller changes a target, operating mode, or signal-processing strategy without changing the physical structure.

Do not conflate these categories.

## 6.1 Tunable resonator models

Implement configurable tunable resonators with explicit physical parameters.

For example, a tunable stiffness model may be expressed as:

\[
k=k(u)
\]

where \(u\) is a control input.

The model must define:

- Available tuning range.
- Actuator dynamics.
- Response time.
- Physical limits.
- Power consumption.
- Hysteresis or backlash where applicable.
- Rate limits.
- Failure or saturation behavior.

If the physical actuator is not modeled, label the parameter change as an idealized control input rather than a physically realized mechanism.

## 6.2 Tuning mechanisms

Provide an extensible mechanism architecture.

Potential mechanisms include:

- Variable preload.
- Adjustable mechanical boundary conditions.
- Tunable electrical impedance.
- Switchable resonator coupling.
- Variable tension.
- Adjustable effective stiffness.
- Mechanically repositioned masses.
- Controlled material-state changes where supported.

Only implement mechanisms with defensible physical models.

Do not represent a parameter changing instantaneously if the real mechanism requires finite time or energy.

---

# 7. Resonance tracking

Implement a reusable resonance-tracking service.

Its purpose is to estimate the operating resonance from measurements or simulated signals and determine whether the current system should be retuned.

Support methods appropriate to the signal and system, such as:

- Peak tracking.
- Sliding-window spectral estimation.
- FFT-based frequency estimation.
- Phase-based tracking.
- Frequency-response fitting.
- Adaptive filtering where supported.
- State estimation using a physical model.

The service must expose:

- Estimated resonant frequency.
- Confidence or uncertainty.
- Tracking latency.
- Update rate.
- Signal quality.
- Frequency drift.
- Tracking error.
- Loss-of-lock or invalid-estimate state.

A resonance estimate must not be treated as exact when the signal-to-noise ratio, observation interval, or excitation spectrum does not support that precision.

## 7.1 Tracking under changing excitation

Test the tracker against:

- Frequency drift.
- Amplitude variation.
- Broadband excitation.
- Multiple nearby frequency components.
- Intermittent excitation.
- Noise.
- Abrupt changes.
- Slowly varying resonance.

Distinguish changes in excitation frequency from changes in the system's natural or effective resonant frequency.

These are not the same phenomenon.

## 7.2 Tracking and retuning

Provide a clear control loop:

1. Acquire or simulate measurements.
2. Estimate current resonance.
3. Compare against the desired operating condition.
4. Determine whether adjustment is necessary.
5. Generate a control command.
6. Apply actuator constraints.
7. Observe the resulting system response.
8. Verify whether the objective improved.

The system must not assume that a successful frequency estimate guarantees successful retuning.

---

# 8. Feedback control architecture

Establish a general-purpose control-system architecture.

The architecture should separate:

- Plant model.
- Sensors.
- State estimator.
- Controller.
- Actuator.
- Control constraints.
- Operating objective.
- Safety limits.
- Performance monitoring.

Support continuous-time and discrete-time models where appropriate.

## 8.1 Initial controllers

Implement and validate:

**PID control**

- Proportional action.
- Integral action.
- Derivative action.
- Output limits.
- Anti-windup.
- Setpoint changes.
- Controller tuning.

**State-space control**

- State-space representation.
- Controllability analysis.
- Observability analysis.
- Feedback gain.
- Pole placement where supported.

**Feedforward control**

Allow known excitation or operating-condition information to contribute to control decisions.

Do not use feedforward to conceal poor feedback performance.

**Supervisory control**

Implement higher-level logic for selecting operating modes, tuning objectives, and safety states.

Each controller must have a documented mathematical formulation and supported operating range.

## 8.2 Controller performance

Calculate:

- Tracking error.
- Settling time.
- Overshoot.
- Steady-state error.
- Control effort.
- Saturation time.
- Disturbance rejection.
- Stability margins where applicable.
- Energy consumed by control.

Allow users to compare controller configurations using reproducible test cases.

## 8.3 Control stability

Provide appropriate stability checks.

Where possible, evaluate:

- Closed-loop eigenvalues.
- Gain and phase margins for suitable linearized systems.
- Stability of the controlled operating point.
- Sensitivity to parameter uncertainty.
- Actuator saturation effects.
- Delay effects.

Clearly identify when an analysis applies only to a linearized approximation.

Do not claim a nonlinear closed-loop system is globally stable because its linearization is stable.

---

# 9. Sensors, measurements, and state estimation

Integrate the controller with the Experimental Laboratory and existing measurement architecture.

Support modeled sensor channels for quantities such as:

- Displacement.
- Velocity.
- Acceleration.
- Strain.
- Acoustic pressure.
- Voltage.
- Current.
- Temperature where supported.
- Resonant frequency estimates.

Each sensor must have an explicit measurement model.

Where appropriate, include:

- Measurement noise.
- Bias.
- Scale error.
- Quantization.
- Sampling rate.
- Latency.
- Calibration.
- Sensor location.
- Measurement uncertainty.

## 9.1 State estimation

Implement a staged state-estimation framework.

Prioritize:

- Direct state reconstruction where measurements permit.
- Observer-based estimation for linear systems.
- Kalman filtering for suitable linear stochastic models.
- Extended Kalman filtering where its assumptions are appropriate.
- Unscented Kalman filtering where justified.

Clearly distinguish estimated state from directly measured state.

Do not apply a filter simply because it is available. Document its assumptions and applicability.

## 9.2 Sensor fusion

Allow multiple measurement channels to contribute to a state estimate.

For example, an adaptive mechanical resonator could combine:

- Accelerometer data.
- Displacement measurements.
- Electrical output.
- Environmental temperature.

The system must account for differing sample rates, timestamps, uncertainty, and latency.

Preserve the provenance of all measurement streams.

---

# 10. Adaptive resonant energy harvester

Integrate the new dynamics and control capabilities into the REH-1 design from Milestone 33.

Create a new configuration:

**REH-1A — Adaptive Resonant Energy Harvester**

The device must build on the existing acoustic-to-mechanical-to-piezoelectric-to-electrical energy pathway.

Its additional capability is to adapt its resonant operating condition when the environment changes.

## 10.1 Operating modes

Support the following modes where the required physics and controls are implemented.

**Fixed resonance**

A conventional fixed-parameter baseline.

**Passive nonlinear resonance**

A resonator whose response changes naturally with excitation amplitude.

**Actively tuned resonance**

A controller adjusts a physical parameter to track a target operating frequency.

**Multi-resonator operation**

Multiple resonators operate across different frequency ranges.

**Adaptive multi-resonator operation**

A supervisory controller coordinates resonator tuning or electrical loading.

Each mode must use the appropriate underlying physical model.

## 10.2 Net useful energy

This is a mandatory requirement.

Active tuning consumes energy.

The application must account for:

- Useful electrical energy generated.
- Energy consumed by sensors.
- Energy consumed by control electronics.
- Actuator energy.
- Energy consumed during retuning.
- Energy consumed in standby.
- Any modeled conversion or conditioning losses.

Define:

\[
E_{\mathrm{net}} =
E_{\mathrm{useful\ output}}-
E_{\mathrm{control\ consumption}}
\]

The exact boundary must be configurable and documented.

Also calculate net average power over a defined operating interval.

An adaptive harvester must not be declared better than a passive design merely because it generates more gross electrical power.

Its control overhead must be included.

Compare:

- Fixed passive design.
- Passive nonlinear design.
- Actively tuned design.
- Multi-resonator design.

Use equivalent environmental conditions and consistent measurement boundaries.

## 10.3 Changing environmental conditions

Demonstrate adaptation under realistic changes, such as:

- Gradual excitation-frequency drift.
- Abrupt frequency changes.
- Varying excitation amplitude.
- Multiple frequency components.
- Changing damping.
- Material-property drift.
- Environmental variation where supported.

The system should report whether adaptation improves net energy capture, operating bandwidth, or another explicitly selected objective.

If adaptation does not improve the selected objective, report that result honestly.

---

# 11. Adaptive metamaterials and structures

Extend the adaptive architecture to metamaterial and architected-matter systems.

The long-term objective is to enable structures whose effective dynamic behavior can be controlled.

Potential future mechanisms include:

- Switchable resonant inclusions.
- Tunable unit-cell stiffness.
- Adjustable internal resonator mass.
- Variable inter-unit coupling.
- Reconfigurable boundary conditions.
- Adaptive structural damping.
- Mechanically reconfigurable geometry.

Implement only those for which an appropriate physical model exists.

Where supported, investigate:

- Tunable bandgap position.
- Tunable dispersion.
- Frequency-dependent transmission.
- Adaptive waveguiding.
- Controlled localization.
- Adjustable effective dynamic properties.

Do not claim that a material has a dynamically tunable bandgap merely because a parameter can be changed in a configuration file.

The model must calculate the resulting dispersion or finite-structure response.

Clearly distinguish:

- Static parameter variation.
- Time-varying parameter variation.
- Physical reconfiguration.
- Idealized mathematical control.

---

# 12. Joint physical and control optimization

Extend the optimization infrastructure to include both physical design and control strategy.

The optimizer should be able to evaluate a complete controlled physical system.

## 12.1 Design variables

Potential physical design variables:

- Mass.
- Stiffness.
- Damping.
- Resonator geometry.
- Material architecture.
- Transducer placement.
- Coupling coefficients.
- Tuning range.
- Actuator configuration.

Potential control variables:

- PID gains.
- State-feedback gains.
- Tracking parameters.
- Update interval.
- Setpoint strategy.
- Retuning thresholds.
- Supervisory operating modes.

Only expose variables that the selected model actually supports.

## 12.2 Objective functions

Support:

- Maximum net useful energy.
- Maximum net average power.
- Maximum operating bandwidth.
- Minimum response error.
- Minimum control energy.
- Minimum actuator activity.
- Minimum peak stress.
- Minimum settling time.
- Maximum robustness.
- Multiobjective tradeoffs.

## 12.3 Constraints

Support constraints such as:

- Maximum displacement.
- Maximum stress.
- Maximum strain.
- Maximum actuator force.
- Maximum tuning rate.
- Maximum control voltage.
- Maximum electrical current.
- Minimum stability margin.
- Maximum energy consumption.
- Manufacturing constraints.

The optimizer must evaluate constraints against actual model outputs.

Do not optimize a simplified objective and then present the result as an optimum of the full coupled system.

## 12.4 Robust adaptive design

Evaluate performance over a set of environmental scenarios.

Include:

- Nominal conditions.
- Frequency drift.
- Material variation.
- Measurement noise.
- Actuator uncertainty.
- Damping variation.
- Excitation variability.

Where probabilistic analysis is implemented, document the probability distributions and assumptions.

Distinguish worst-case optimization, scenario optimization, and probabilistic optimization.

---

# 13. Simulation and numerical methods

Nonlinear dynamics and feedback control introduce numerical challenges that must be treated as first-class engineering concerns.

Audit the existing numerical infrastructure and select appropriate integration methods.

Potential methods include:

- Explicit Runge-Kutta methods.
- Adaptive-step integration.
- Implicit methods for stiff systems.
- Newmark-family methods for structural dynamics.
- Generalized-alpha methods where appropriate.
- Symplectic methods for suitable conservative systems.

Do not implement every method indiscriminately.

Select methods based on the equations, stiffness, stability requirements, and existing solver architecture.

## 13.1 Numerical diagnostics

Expose:

- Integration method.
- Time-step size.
- Adaptive-step tolerances.
- Convergence information.
- Solver failures.
- State discontinuities.
- Energy residual.
- Stability warnings.
- Runtime.

## 13.2 Numerical convergence

Provide time-step convergence studies for representative nonlinear models.

Verify that important quantities such as:

- Resonant frequency.
- Peak amplitude.
- Settling time.
- Average power.
- Energy balance.
- Stability classification.

do not depend materially on an arbitrarily selected time step.

Where the system is chaotic or highly sensitive, explain the limitations of long-term trajectory comparisons and use suitable statistical or qualitative validation methods.

---

# 14. Scientific visualization

Integrate with the Universal Scientific Visualization Engine.

Do not introduce a separate renderer.

Provide synchronized visualization for:

**Physical dynamics**
- Position.
- Velocity.
- Acceleration.
- Displacement.
- Stress.
- Strain.
- Mode shapes.
- Nonlinear deformation.

**Nonlinear response**
- Amplitude-frequency curves.
- Hysteresis loops.
- Phase portraits.
- Poincaré sections.
- Bifurcation diagrams.
- Stability regions.
- Energy exchange.

**Control systems**
- Setpoint.
- Measured output.
- Estimated state.
- Controller output.
- Actuator state.
- Tracking error.
- Control effort.
- Saturation.

**Adaptive operation**
- Resonance estimate over time.
- Tuning parameter over time.
- Environmental frequency.
- Retuning events.
- Useful output.
- Control consumption.
- Net energy.

## 14.1 Phase-space visualization

Provide phase portraits for supported dynamical systems.

For a second-order oscillator:

\[
(x,\dot{x})
\]

Display:

- Trajectories.
- Equilibrium points.
- Limit cycles where calculated.
- Transient behavior.
- Periodic responses.
- Poincaré sampling where appropriate.

Do not draw stability boundaries or attractors based on illustrative graphics. They must be derived from the model.

## 14.2 Synchronized playback

Allow users to inspect a common simulation timeline across:

- Physical geometry.
- Resonator state.
- Sensor measurements.
- Controller outputs.
- Energy accounting.
- Environmental conditions.

The playback must use actual simulation time and preserve synchronization.

---

# 15. Adaptive Systems workspace

Create a dedicated workspace for building and analyzing adaptive systems.

Suggested sections:

1. **Plant** — define the physical system.
2. **Nonlinear Dynamics** — configure nonlinear constitutive and force models.
3. **Sensors** — configure measurement channels and sensor models.
4. **State Estimation** — configure observers and filters.
5. **Controller** — define control architecture and parameters.
6. **Actuators** — define physical tuning mechanisms and limits.
7. **Simulation** — configure transient and parameter studies.
8. **Analysis** — inspect resonance, stability, bifurcations, and phase space.
9. **Optimization** — optimize physical and control parameters.
10. **Energy Accounting** — calculate gross and net energy.
11. **Validation** — compare with experimental observations.

Follow existing RESONANT UI conventions.

Do not create a sprawling interface that duplicates functionality in existing panels.

The workspace should support a coherent workflow:

1. Define a physical system.
2. Add nonlinear behavior.
3. Add sensors.
4. Define a tuning mechanism.
5. Add a controller.
6. Simulate changing conditions.
7. Analyze stability and performance.
8. Optimize the design.
9. Validate against measurements.

---

# 16. Automation and reproducibility

Expose the new functionality through the existing service and automation architecture.

Provide appropriate API and MCP capabilities for:

- Creating nonlinear dynamic models.
- Configuring nonlinear parameters.
- Running transient simulations.
- Running nonlinear frequency sweeps.
- Analyzing stability.
- Configuring resonance tracking.
- Creating controllers.
- Connecting sensors and actuators.
- Running closed-loop simulations.
- Performing adaptive energy studies.
- Optimizing physical and control parameters.
- Exporting results.

Use existing naming, error handling, versioning, and request-management conventions.

Automation must not silently bypass safety limits or model validation.

All simulation and control results must preserve:

- Model revision.
- Parameter configuration.
- Solver configuration.
- Initial conditions.
- Excitation.
- Controller configuration.
- Sensor configuration.
- Random seed where applicable.
- Environmental conditions.
- Output metrics.

A user must be able to reproduce a result from its saved configuration.

---

# 17. Experimental validation

Extend the Experimental Laboratory to support nonlinear and adaptive-system validation.

Potential measurements include:

- Frequency-response sweeps at multiple amplitudes.
- Transient response.
- Resonance drift.
- Hysteresis loops.
- Displacement and acceleration.
- Actuator response.
- Controller output.
- Sensor noise.
- Electrical output.
- Energy consumption.

Support comparison between:

- Measured physical response.
- Predicted linear response.
- Predicted nonlinear response.
- Open-loop behavior.
- Closed-loop behavior.

Maintain separate calibration and independent validation datasets.

For adaptive systems, preserve the time relationship between:

- Input excitation.
- Sensor measurements.
- Estimated state.
- Control command.
- Actuator response.
- Physical output.

Account for measurement latency and synchronization uncertainty.

Do not claim a controller has been experimentally validated based solely on simulated measurements.

Where real hardware is unavailable, clearly label the workflow as simulation-based.

---

# 18. Safety and operating constraints

Although RESONANT is a simulation and engineering environment, the control architecture must be designed with physical operating constraints in mind.

Implement a general constraint and safety layer.

Support:

- Actuator limits.
- Rate limits.
- Parameter bounds.
- Output saturation.
- Safe operating envelopes.
- Fault states.
- Sensor-invalid states.
- Controller-disabled states.
- Loss-of-measurement behavior.
- Emergency shutdown behavior in the simulated plant.

The system must distinguish between:

- Simulation safety.
- Model-level operating constraints.
- Hardware safety requirements.

Do not imply that a simulated safety mechanism is sufficient for deployment on physical equipment.

No hardware control or actuation should be enabled merely because a simulation controller exists.

Any future hardware integration must require an explicit, separately validated interface and safety review.

---

# 19. Flagship engineering study

Create a reproducible reference study:

**ARS-1 — Adaptive Resonance Under Variable Excitation**

The study should use the REH-1A adaptive energy harvester where supported.

Define a changing excitation environment with documented frequency and amplitude variation.

Compare:

**Case A — Fixed linear resonator**

A conventional fixed-parameter baseline.

**Case B — Passive nonlinear resonator**

A resonator with amplitude-dependent behavior.

**Case C — Actively tuned resonator**

A resonator with a physical tuning parameter and feedback controller.

**Case D — Adaptive resonator array**

Multiple resonators with coordinated operation, where coupling is actually modeled.

For each case, calculate and compare:

- Frequency tracking error.
- Mechanical response.
- Electrical output.
- Useful energy.
- Control energy.
- Net energy.
- Operating bandwidth.
- Stability.
- Peak stress.
- Sensitivity to uncertainty.

The study must answer:

1. Does nonlinear behavior improve performance?
2. Does active tuning improve performance?
3. What is the energy cost of adaptation?
4. Does the controller remain stable under changing conditions?
5. How quickly can the system follow frequency drift?
6. Is the adaptive design actually better than the passive baseline?
7. Under what environmental conditions does adaptation cease to be worthwhile?

The results must come from the actual application.

Do not hardcode results into the study.

---

# 20. Demo Studio integration

Create a flagship demonstration:

**Demo P — The Adaptive Resonator**

The demonstration should communicate the progression from fixed physical behavior to intelligent adaptation.

Suggested sequence:

**Scene 1 — The fixed resonator**

Introduce a conventional resonator and its frequency response.

**Scene 2 — Nonlinear behavior**

Increase excitation amplitude and show the resulting nonlinear response.

Demonstrate hardening or softening behavior using actual calculated data.

**Scene 3 — Hysteresis**

Perform upward and downward frequency sweeps and show the resulting response branches where present.

**Scene 4 — Changing environment**

Introduce a changing excitation frequency.

Show the fixed resonator moving away from its optimal operating condition.

**Scene 5 — Resonance tracking**

Introduce the sensor and resonance-tracking system.

Show its estimated frequency and confidence.

**Scene 6 — Feedback control**

Activate the controller and show its control output.

**Scene 7 — Physical adaptation**

Show the modeled tuning mechanism changing the resonator's physical operating condition.

**Scene 8 — Adaptive performance**

Show the system following the changing environment.

**Scene 9 — Energy accounting**

Compare gross electrical output, control energy consumption, and net useful energy.

**Scene 10 — Engineering conclusion**

Compare fixed, passive nonlinear, and actively adaptive designs.

Explain the conditions under which adaptation helps and where it does not.

The demonstration must use actual simulation data.

Integrate with the existing Demo Studio timeline, cinematic camera system, visualization sequencing, and video export.

Clearly label simulated data.

Include a reproducibility manifest and documented limitations.

---

# 21. Testing and verification

Add rigorous automated tests.

## 21.1 Nonlinear dynamics

Test:

- Linear limit of the Duffing model.
- Hardening behavior.
- Softening behavior.
- Free response.
- Forced response.
- Damping behavior.
- Energy behavior.
- Sensitivity to integration step.
- Agreement with reference solutions.

## 21.2 Nonlinear resonance

Test:

- Frequency sweeps.
- Amplitude dependence.
- Hysteresis.
- Multiple response branches where applicable.
- Stability classification.
- Bifurcation detection against reference cases.

## 21.3 Coupled systems

Test:

- Two-resonator coupling.
- Energy transfer.
- Mode splitting.
- Uncoupled limit.
- Parameter sensitivity.
- Conservation and dissipation.

## 21.4 Resonance tracking

Test:

- Stationary sinusoidal input.
- Frequency drift.
- Amplitude changes.
- Noise.
- Broadband excitation.
- Multiple tones.
- Abrupt frequency changes.
- Invalid signal conditions.

Verify tracking error, latency, and confidence behavior.

## 21.5 Feedback control

Test:

- PID tracking.
- Saturation.
- Anti-windup.
- Disturbance rejection.
- State-space control.
- Observability and controllability checks.
- Stability diagnostics.
- Actuator limits.
- Sensor loss.

## 21.6 Adaptive energy harvester

Test:

- Fixed baseline.
- Passive nonlinear configuration.
- Active tuning.
- Control energy accounting.
- Net energy calculation.
- Frequency drift response.
- Stability under environmental variation.
- Comparison with independent reference calculations.

## 21.7 GUI and automation

Test:

- Model creation.
- Parameter editing.
- Controller configuration.
- Sensor configuration.
- Simulation execution.
- Visualization synchronization.
- Project persistence.
- API and MCP workflows.
- Optimization.
- Laboratory integration.
- Demo P execution.

Tests must verify numerical correctness, not merely successful execution.

---

# 22. Documentation and governance

Create or update:

- Nonlinear dynamics architecture.
- Nonlinear constitutive model documentation.
- Duffing oscillator reference documentation.
- Nonlinear resonance analysis guide.
- Bifurcation and stability documentation.
- Resonance-tracking documentation.
- Control-system architecture.
- Controller mathematical references.
- Sensor and state-estimation documentation.
- Adaptive energy-harvesting documentation.
- Safety and operating constraints.
- ARS-1 reference study.
- Demo P documentation.
- `DEMO_CATALOG.md`.
- Feature coverage reports.
- `IMPLEMENTATION_STATUS.md`.

Create the appropriate ADR, WORK item, and VER evidence record using established project conventions.

Maintain the project's existing licensing, packaging, and release governance.

---

# 23. Implementation sequence

Implement the milestone in the following order.

**Stage 1 — Nonlinear dynamics foundation**

- Audit existing numerical infrastructure.
- Implement reusable nonlinear model components.
- Implement the Duffing reference model.
- Verify analytical and numerical behavior.

**Stage 2 — Nonlinear resonance analysis**

- Implement nonlinear frequency sweeps.
- Add amplitude dependence.
- Add hysteresis analysis.
- Add stability analysis.
- Implement staged bifurcation capabilities.

**Stage 3 — Coupled nonlinear systems**

- Extend to coupled resonators.
- Implement energy-transfer analysis.
- Verify coupled and uncoupled limiting cases.

**Stage 4 — Resonance tracking**

- Implement signal-based resonance estimation.
- Add confidence and quality diagnostics.
- Verify tracking under changing excitation.

**Stage 5 — Control infrastructure**

- Implement controller abstractions.
- Add PID.
- Add state-space control where supported.
- Add sensor and actuator interfaces.
- Implement safety constraints.

**Stage 6 — Adaptive systems**

- Implement tunable physical models.
- Integrate tracking and feedback.
- Account for actuator dynamics and energy consumption.
- Verify closed-loop stability.

**Stage 7 — Adaptive energy harvester**

- Integrate with REH-1.
- Implement REH-1A.
- Compare fixed, passive nonlinear, and active designs.
- Calculate net useful energy.

**Stage 8 — Optimization and validation**

- Add joint physical/control optimization.
- Integrate Laboratory workflows.
- Add sensitivity and robustness studies.

**Stage 9 — Workspace and visualization**

- Build the Adaptive Systems workspace.
- Integrate scientific visualization.
- Synchronize physical and control-system playback.

**Stage 10 — Demonstration and completion**

- Create ARS-1.
- Create Demo P.
- Complete documentation.
- Run the full test and audit suite.
- Pass the T2 completion gate.

If a particular advanced analysis is too extensive for this milestone, implement the validated foundation first and document the deferred capability. Do not use placeholder calculations to claim completion.

---

# 24. Completion criteria

This milestone is complete only when:

1. A reusable nonlinear dynamics framework exists.
2. The Duffing oscillator is implemented and validated.
3. Hardening and softening behavior are demonstrated.
4. Nonlinear frequency-response analysis is available.
5. Hysteresis is demonstrated where applicable.
6. Stability analysis is available for supported systems.
7. Coupled nonlinear resonators can be modeled.
8. Resonance tracking operates on actual signals.
9. Tracking confidence and error are reported.
10. A reusable controller architecture exists.
11. PID control is implemented and tested.
12. State-space control is implemented if supported by the selected scope.
13. Sensors and actuators have explicit models.
14. Adaptive physical parameters are modeled with realistic constraints.
15. The adaptive energy harvester is integrated with REH-1.
16. Gross output and control energy are accounted for separately.
17. Net useful energy is calculated correctly.
18. Fixed and adaptive designs can be compared under equivalent conditions.
19. Joint physical and control optimization is available.
20. Experimental validation workflows are integrated.
21. Visualization uses actual calculated data.
22. ARS-1 is reproducible.
23. Demo P executes from a clean state.
24. Core, GUI, CMake build, CTest, and relevant audits pass.
25. The formal T2 completion gate passes.
26. ADR, WORK, VER, and project documentation are complete.
27. The work is committed and pushed according to project conventions.

Do not declare the milestone complete while mandatory criteria remain unfulfilled.

Clearly report partial implementations and deferred capabilities.

---

# 25. Final engineering objective

This milestone should establish a fundamental new capability in RESONANT.

Until now, we have primarily engineered physical structures and studied how they respond to excitation.

With this milestone, we begin engineering systems that can actively change their response.

A resonator can recognize that its operating environment has changed.

A measurement system can estimate its current state.

A controller can determine whether adjustment is necessary.

A physical tuning mechanism can change the system's properties.

The resulting behavior can be measured, analyzed, and optimized.

But every adjustment has a cost, every controller has stability limits, every sensor has uncertainty, and every physical model has a domain of validity.

RESONANT must account for all of them.

The larger vision is an engineering environment capable of designing physical systems that are not only optimized for a particular operating condition, but can maintain useful behavior as conditions evolve.

**We are moving from engineering static resonances to engineering adaptive physical systems.**


## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: ability to, capabilities, extend, milestone
  - evidence: 'Milestone' [body]; 'capability' [body]; 'Implement' [body]; 'capability' [body]; 'objective' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: User: 'add this ticket and process in order. work to completion' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 33 (REQ-CHAT-20261128-114 and its stages). Processed as the prompt's 10 implementation stages (section 23), each its own request; this one carries the full statement and stage 1 (reconnaissance, reusable nonlinear model components, the Duffing reference model, numerical methods). Builds on the lumped networks and transient integration (REQ-CHAT-20261126-018), P

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

User: 'add this ticket and process in order. work to completion' (sent while REQ-CHAT-20261128-002 was in progress). Queued after Prompt 33 (REQ-CHAT-20261128-114 and its stages). Processed as the prompt's 10 implementation stages (section 23), each its own request; this one carries the full statement and stage 1 (reconnaissance, reusable nonlinear model components, the Duffing reference model, numerical methods). Builds on the lumped networks and transient integration (REQ-CHAT-20261126-018), Prompt 33's REH-1 (REH-1A), the laboratory and the optimizers; Demo P. Simulation only: no hardware control or actuation is enabled by a simulated controller.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000040
- Evidence: pending

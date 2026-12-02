# Field-programmable materials in a distributed network

Prompt 38, stage 4 (REQ-CHAT-20261128-176; requirements RES-DPS-021..025 in
`docs/requirements/distributed_physical_systems.md`; decision ADR-000288). Code:

- `src/core/coupling/DistributedMaterials.{h,cpp}` (the chain, transitions, uncertainty and
  the comparison);
- `src/core/coupling/DistributedNetwork.{h,cpp}` (the material ports in the network operator);
- `src/core/distributed/DistributedSystem.{h,cpp}` (the port models and the port's material).

Tests: `tests/core/test_distributed_materials.cpp`.

## The chain

A node's material region changes the network only through four links. Each is reported with
its value and unit (`coupling::materialChain`):

| Link | Quantity | Where it comes from |
|---|---|---|
| control input | the shunt commanded across the layer's electrodes: open, short, a resistance, a capacitance, or both | the controller |
| material state | the ACTUAL shunt | the material's transition law from the previous state |
| constitutive response | Y_eff of the layer (Pa), its loss factor, the port's layer stiffness | `coupling::evaluateMechanism`, mechanism `piezoelectric.shunt-stiffness` (RES-FPCM-009) |
| network response | the objective: an output's magnitude, the shunts' power, or the devices' absorbed power | the network operator with that port (`docs/physics/DISTRIBUTED_NETWORK.md`) |

A command is never mapped onto a field or a gain. A different shunt changes the modulus, the
modulus changes the port, and the network is solved again.

## Material ports

The materials are the project's field-responsive materials (`fpcm` workspace), found by
`coupling::networkMaterials`. A material port without its material, or a material on a port
model that takes none, is refused when the description is validated. A network solve without
the material is refused too.

### `mechanical.piezo-shunted`

A lumped coordinate of mass m on a structural spring k_s and damper c, beside a piezoelectric
strip of length L, width w and thickness t, loaded along its length (31 mode):

    k_layer = Y_eff(shunt, omega) w t / L
    stiffness = k_s + Re(k_layer)        damping = c + Im(k_layer) / omega

Short-circuited, Y_eff is Young's modulus Y^E. Open, it is Y^E / (1 - k31^2), so the open strip
is stiffer by 1 / (1 - k31^2). A resistance R gives a complex modulus whose loss factor peaks at
k31^2 / (2 sqrt(1 - k31^2)) when omega R C^T sqrt(1 - k31^2) = 1.

### `acoustic.piezo-membrane`

A rigid piston of area S on such a strip. Its device impedance is

    Z = (c + j omega m + (k + k_layer) / (j omega)) / S^2

The network adds the radiation, as for every other aperture (stage 2), so the membrane is a
scatterer whose resonance the shunt moves.

### What a port reports

| Quantity | Definition |
|---|---|
| `modulus` | Y_eff (Pa, complex) |
| `layerStiffness` | Re(k_layer) (N/m) |
| `lossFactor` | Im / Re of Y_eff |
| `shuntPower` | 1/2 omega Im(k_layer) \|u\|^2 (W): the layer's loss, delivered to the shunt's circuit |
| `layerVoltage` | \|I / (Y_s + j omega C^S)\| with I = j omega e31 u w, e31 = d31 Y^E and C^S = eps33^T (1 - k31^2) w L / t (V) |

The power balance closes: what the drive supplies is the shunt's power plus the structural
damper's loss (mechanical), and injected = radiated + absorbed (acoustic).

## Transitions

`coupling::actualShunt` gives the material state a time after a command:

| Law | Behaviour |
|---|---|
| instantaneous | the command at once; labelled quasi-static (the switching time is not known) |
| first-order | conductance and capacitance relax with tau; a short is a switch that closes half-way through; switching time tau ln 100 (to 1 %) |
| threshold, hysteresis | refused: no switching mechanism with such a law has a model (as in `src/core/coupling/FpcmSwitching.h`) |

`coupling::switchingHistory` follows a step of the command and solves the network at every
sample, so the network response is seen along the transition.

## Costs and limits

Every chain carries:

- **switching time**, from the law;
- **switching-loss bound**: 1/2 C^S V^2 of the charge on the layer before the change. The
  mechanism assumes switching at zero voltage, which costs nothing; the bound is what a switch at
  the voltage the layer carried would discard;
- **control energy**: the shunt's power, which goes to its circuit (harvested or dissipated
  there);
- **material limits**: the layer's voltage, classified in the material's operating envelope
  (validated, documented, hard). Outside the validated range the chain carries a warning;
- **reversibility**: from the material's transition law;
- **not modelled**, stated with every chain: thermal effects (the shunt's heat is in its
  resistor, outside the material; the layer's own dielectric and mechanical losses are not in
  the mechanism), fatigue and degradation (no model; no count of switchings is kept), and
  hysteresis (refused).

## Uncertainty

`coupling::objectiveSpread` samples every material parameter that states a standard
uncertainty (normal, seeded), solves the network for each sample, and reports the nominal
value, mean, standard deviation and the 2.5 % and 97.5 % quantiles of the objective. A sample
outside the material model's validity is skipped; if most are, the spread is refused.

## The research question: coordinated against independent material states

`coupling::compareMaterialCoordination` answers whether coordinated material states improve
the network against independently chosen ones. Each controllable port has candidate states.

| Choice | How it is made |
|---|---|
| independent | each node takes the state that maximizes the power ITS OWN shunt takes, with the others as they were; it does not know their choices. All apply together. |
| cooperative | the joint state best for the network objective: exhaustive over the combinations up to 4096, otherwise coordinate ascent (3 passes, labelled as not guaranteed to find the joint optimum) |

Both are measured with the same objective on the same network, and the cooperative state of
every port is reported as a full chain with its costs and limits.

Measured in the test (a driven mass, two shunted masses, and a protected mass on a chain of
springs at 4 kHz; eight candidate shunts per port):

| Objective | Initial (open, open) | Independent | Cooperative |
|---|---|---|---|
| displacement of the protected mass (minimize) | 5.8e-9 m | 2.5e-9 m | 1.4e-9 m |
| power into both shunts (maximize) | not recorded | 14.5 uW | 19.5 uW |

Two selfish harvesters take less together than two that choose jointly, and quieting the
protected mass needs states that neither node would choose for itself. The improvement is a
property of this network and these candidates; it is computed, not assumed, for every other.

The cooperative choice is made at one place from the network model. It is not executed through
the stage-3 coordination engine, which runs phase laws only.

## Verification

`tests/core/test_distributed_materials.cpp` (`DistributedMaterials`):

| Case | Independent value |
|---|---|
| `TheChainRunsFromTheCommandThroughTheMaterialToTheNetwork` | the mass on its suspension and strip, F / (k_s + k_layer - omega^2 m + j omega c), by hand; the open-to-short ratio 1 / (1 - k31^2) |
| `AResistiveShuntTakesTheClosedFormLossAndItsPowerBalances` | the loss-factor peak k31^2 / (2 sqrt(1 - k31^2)); supplied = shunt + damper power |
| `AMembraneShuntRetunesAnAcousticScatterer` | the piston's impedance, read back as p / q; injected = radiated + absorbed |
| `TransitionsTakeTheirTimeAndLawsWithoutAModelAreRefused` | the first-order law 1 - e^{-t / tau}; threshold and hysteresis refused |
| `LimitsAndUncertaintyAreCarriedThroughTheChain` | the voltage outside the validated range warned; the spread of d31 through the chain; refusals |
| `CoordinatedMaterialStatesAgainstIndependentlyChosenOnes` | the exhaustive optimum checked against every single-node change |

Both port models have entries in the reference registry (`tests/core/test_reference_results.cpp`).

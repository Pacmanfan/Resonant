# Physical computing experiments in the laboratory

**Status:** current (REQ-CHAT-20261128-151, RES-PHC-043..047, ADR-000259; programmed networks REQ-CHAT-20261128-172,
RES-PHC-078, -079, ADR-000307). Prompt 36, section 17; Prompt 37, section 17.
Code: `src/core/coupling/ComputingExperiment.h`; the laboratory's own code in
`src/core/laboratory`, `src/core/coupling/LaboratoryStudies.h`, `src/core/experiments/Processing.h`.

A physical computing device is measured, its transfer estimated, compared with its model,
calibrated and validated with the Experimental Laboratory's own records - imports, processing,
comparisons, calibrations and validations (`docs/experiments/LABORATORY_ARCHITECTURE.md`). There
is no second laboratory: this stage adds what a computing network needs on top of it.

## The workflow

| Step | Where it is done | What the workflow report shows |
|---|---|---|
| Physical network identification | the design linked to the study (model link `physical-computing-design`, at its revision) | the design, its backend, nodes and couplings, the model's modes in the study's configuration, and the resonances of each estimated transfer within its coherent band (coherence at least 0.9), matched to those modes |
| Excitation signal definition | the design's excitation protocols (`excitationSignals`) | the protocols, and those the acquisitions name |
| Sensor configuration | the design's readouts | each sensor, its channel and model |
| Calibration | the readouts' calibration profiles (`computing::calibrateReadout`) | the profiles; "not done" when there are none |
| Measurement acquisition | an import (a file from an instrument) or a synthetic acquisition | each dataset, its role, its label, its source file and whether the laboratory keeps it |
| Transfer-function estimation | the processing step `transfer-function` with a reference | the H1 estimates and their method |
| Input/output comparison | the laboratory's comparison with the model `computing.network-transfer` | the comparisons and their verdicts |
| Repeatability assessment | repeated estimates of one transfer | the relative RMS and worst difference where both coherences are at least 0.9 |
| Uncertainty estimation | the datasets' budgets, the calibration's standard errors | both |
| Model calibration | the laboratory's calibration of `computing.network-transfer` | each parameter's estimate, standard error and identifiability |
| Independent validation | the laboratory's validation on other datasets | the validation, whether its datasets are independent of the calibration's, its label |

## Excitations

`excitationSignals(design, id, rate, duration)`: harmonic (A_c cos(2 pi f t + phi_c) per channel),
multitone (Schroeder phases, Schroeder 1970), linear sweep of stated amplitude, band-limited noise
(seeded Gaussian, zero outside the band, scaled to the rms). Pulses and slot sequences carry
information and come from the encodings.

## Synthetic acquisition (no hardware)

`syntheticAcquisition` (and `PhysicalComputingService.AcquirePhysicalComputingMeasurement`, which
imports the file into the laboratory) makes a stand-in for an acquisition from the model of a
"built" device - the design with stated parameters changed (`truth`) - driven by an excitation and
read through the readout's sensor models (noise, quantization, bandwidth, range):

- **periodic** (default): the steady response to the drive repeated with the record as its period,
  from the frequency response, so the network's frequency-dependent losses are included; the
  record is a power of two samples long and the drive has no static part; the power balance of the
  network at the drive's strongest lines is reported;
- **transient**: the response from rest by time integration, the resistances frozen at the model's
  reference frequency; the integrator's energy ledger is reported.

The file's header says `provenance: synthetic` and "not a physical measurement", and states the
model, design, configuration, excitation, readout, the changed parameters, the seed and the method.
Every dataset from it is labelled **synthetic**. The synthetic data come from the same family of
models that is then calibrated: they verify the workflow, they are not physical evidence.

## The network as a laboratory model

`computing.network-transfer` (configuration `{"design", "configuration", "input", "output"}`):
H(output, input) over frequency by the design's backend; its parameters are every numeric
parameter of the configuration's nodes and active couplings, as `<element>.<parameter>` with the
configuration's effective value and the catalog's SI unit. The calibration varies only these.

## Processing

- `transfer-function` takes its reference from the step (`"reference": <dataset>`); response and
  reference must come from one run, and an imported file is one run.
- `frequency-range {lowHz, highHz}` keeps the points within a band (the band the excitation
  covered), values unchanged: outside it the reference carries no power and H1 means nothing.

## Labels

| Label | Given to |
|---|---|
| synthetic | datasets whose provenance is synthetic (and what is processed from them) |
| simulated | datasets acquired from a simulated device |
| imported-experimental | datasets read from a file that states a measurement |
| live-experimental | datasets acquired by an instrument in a run |
| calibrated-model | a calibration of the network model, and a validation that did not pass |
| independently-validated | a validation that passed on datasets the calibration did not consume |

## Guarantees (the laboratory's)

The import keeps the file's bytes and checksum; processing makes new datasets and never changes
one; a calibration is its own record, applied only on request as a new revision; a validation on
data the calibration consumed is refused.

## Programmed networks (Prompt 37)

A design with programmable elements is measured, predicted and identified through the project's
field-programmable materials (RES-PHC-078):

- the laboratory model predicts through `programmedTransfer` (a resistive shunt resolved at each
  frequency); its parameters are the network parameters no material state determines and the
  material parameters of the mechanism that programs it - `material:<material>.youngsModulus`,
  `.d31`, `.eps33T` (relative), within half and one and a half times their values. The stiffness a
  material state determines is never a laboratory parameter: a value given for one is refused;
- a synthetic acquisition is generated from the network the configuration's material state programs,
  with the "built" device's network or material parameters as its `truth`; its record names the
  materials' revisions; a frequency-dependent state (a resistive shunt) is not acquired;
- the workflow identifies the measured resonances against the modes of the programmed network and
  reports its material state.

**Calibration makes new revisions (RES-PHC-079).** Applying a calibration of
`computing.network-transfer` changes nothing original: network estimates become a configuration
`<configuration>-cal-<id>` of the same device; material estimates become a calibrated copy of each
material (`<material>-cal-<id>`: the estimates as its parameters, provenance fitted, the standard
errors as uncertainties, the calibration as the source), a region of it, a device made of those
regions and a configuration of that device with the measured material states. The design becomes a
new revision chained to the previous key. Validation is made only on data the calibration did not
consume, and only a passed validation labels a result independently validated.

**Data.** Without acquisition hardware, measurements are synthetic acquisitions (labelled synthetic)
or imported files (labelled imported experimental, their bytes kept with their checksum). The
repository holds no measurement of a programmed network, so none is imported and no programmed
operation is experimentally validated.

`ComputingExperiment.AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData`: the
tunable resonator of `examples/computing/programmable-resonator.resonant` in configuration `t-c1`
(a 4 nF shunt), "built" with a layer 8 % softer than its material says; two synthetic runs of its
identification noise; the modulus estimated on one run through the material state within 1 %; the
validation refused on that run and passed on the other; the calibration applied as a calibrated
material, region, device and configuration whose stiffness is the built device's, the original
material and configuration unchanged.

## Example

`ComputingExperiment.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`: RAPN-1
(`examples/computing/rapn-1.resonant`) "built" with neck 1-2 3 mm and cavity 2 2 mm longer than
designed; two synthetic runs of its identification noise (4.096 s at 16 kHz, different sensor
noise); H1 from mouth 1 to cavity 2 (16384-sample segments), banded to 120-950 Hz; the nominal
design is inconsistent with run 1; calibrating neck 1-2's length and cavity 2's length on run 1
recovers both within 0.2 % (their 95 % intervals contain the built values); the validation on
run 2 passes; the workflow reports every step but the sensor calibration, which RAPN-1 does not
have.

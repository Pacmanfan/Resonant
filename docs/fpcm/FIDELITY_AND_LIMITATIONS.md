# Field-programmable materials: fidelity, limitations, verification and completion

**Status:** current (REQ-CHAT-20261128-162, RES-FPCM-041, ADR-000316). Prompt 36 (second), sections 20, 21
and 23. The architecture and the audit: `docs/architecture/FPCM_ARCHITECTURE.md`; the requirements:
`docs/requirements/fpcm.md` RES-FPCM-001..041.

## What is implemented, and what is not

| Question | Answer |
|---|---|
| Physical mechanisms implemented | two, both piezoelectric: the converse strain and prestress of a poled layer (RES-FPCM-008), and a passive shunt's effective stiffness and loss (RES-FPCM-009) |
| Material families supported | piezoelectric (PZT and the other tabulated catalog materials). Ferroelectric, electroactive polymer, liquid crystal, electrorheological, magnetostrictive, magnetic, thermal, phase change and electrochemical are interfaces that name what they miss (`fpcm/Mechanisms`) |
| Properties that can actually change | the free strain (geometric), the restrained in-plane prestress (effective), a shunted layer's effective modulus and loss factor (effective), and through them a laminate's bending stiffness and loss |
| Intrinsic against effective | no intrinsic change is modelled: c^E, d, eps^T and the density of a material never change with a control. Every change is effective (prestress, shunt) or geometric (free strain) |
| Simulated against experimentally validated | everything is simulated. The laboratory compares, calibrates and validates against measurements, but the repository holds no physical measurement of a field-responsive material, so no mechanism is experimentally validated; synthetic files verify only the method |
| Future work | the interface families above; ferroelectric switching (a threshold or hysteresis law is refused); a plate geometric stiffness (the prestress mechanism's effect on waves is a closed-form estimate); temperature-dependent constants; ageing; negative-capacitance (active) shunts; the MCP tool rows |

## Fidelity of each model

| Model | Fidelity | Checked against |
|---|---|---|
| Converse strain and prestress | material point, reduced-order field V / t (or the solved field per cell) | the closed forms (`FpcmMechanisms`) |
| Shunt stiffness | the 31 mode of a thin layer in uniaxial stress, a linear passive shunt | 1 / (1 - k31^2) and the resistive loss peak |
| Control field | the coupled static piezoelectric solid (finite elements, monolithic) | V / t within 2 %; 1/2 sum V Q against the stored energy to 1e-6 |
| Switching | a lumped RC drive, first-order law | C V2 (V2 - V1), 1/2 C (V2 - V1)^2 |
| Property maps | cell-constant, integer resampling only | the mechanism per cell |
| Plate waves | Kirchhoff plate finite elements, the patch cells as equivalent isotropic laminates, an absorbing border | the bare plate's wavenumber; input against dissipated power to 1e-6 |
| EPEWL-1 | the lens law on the solver's laminate; the focus found in the solved field | symmetric and mirrored configurations; the laminate re-derived |
| Laboratory models | the mechanisms and the first-order law as functions of the material's constants | the closed forms (`FpcmLaboratory`) |

## Section 20: the tests, item by item

| Item | Tests |
|---|---|
| Material-state creation, serialization, provenance, spatial regions, revisions | `FpcmArchitecture.AMaterialIsAReferenceWithAMechanismAndItsStateIsSpatialAndRevisioned`, `-WhatDoesNotFitIsRefusedWithItsReason`; `FpcmLaboratory.AMaterialIsCalibratedIntoACopy...` (a new revision beside the original) |
| Constitutive model selection | `FpcmMechanisms.OnlyMechanismsWithPhysicsAreImplemented`; `FpcmArchitecture.TheMechanismsCatalogueClaimsNoChangeWithoutAPhysicalRelation` |
| Electrode geometry, potential boundary conditions, field calculation, field distribution | `FpcmElectrostatics.FullElectrodesGiveTheUniformFieldAndTheEnergyCloses`, `-ASegmentedElectrodeConcentratesTheFieldAndItDecaysBeyond` |
| Voltage limits, breakdown constraints, operating envelope | `FpcmArchitecture.TheEnvelopeClassifiesEveryValueAndExtrapolatesNothing`; `FpcmStudio.EditsGoThroughTheWorkspacesRules` (a channel past the hard limit refused) |
| Control-region addressing | `FpcmStudio.EditsGoThroughTheWorkspacesRules` (segmentation per cell); `FpcmPropertyFields.AGradedCommandFollowsItsFieldAndTheSolvedFieldDrivesTheResponse` |
| Field-induced strain, piezoelectric coupling, prestress | `FpcmMechanisms.TheConversePiezoelectricStrainAndPrestressAreTheClosedForms`, `-AShuntSetsTheLayersEffectiveStiffnessAndDamping`; `FpcmLens.TheStudyFocuses...` (the prestress resultant) |
| State-dependent properties | `FpcmPropertyFields.PerCellShuntsMakeAStiffnessAndDampingMap` |
| Anisotropy | `FpcmStudio.TheSceneShowsTheChainFromControlToWave` (the strain tensor in the poling frame); `FpcmVerification.OpeningThePatchesRaisesAPlatesResonancesByTheirKindOfCurvature` (a shunt changes the dilatational, not the twisting, stiffness) |
| Orientation transformations | not applicable: the poling direction is the layer's normal in every implemented mechanism (stated) |
| Hysteresis where implemented | not implemented: `FpcmSwitching.TheStateFollowsTheCommandThroughTheDriveAndTheEnergyCloses` (the law refused); `FpcmLaboratory.CharacterizationReportsWhatTheMechanismsDoNotModel` (a measured loop characterized against the linear model) |
| Relaxation where implemented | `FpcmSwitching.TheStateFollowsTheCommandThroughTheDriveAndTheEnergyCloses` (first-order) |
| Electrical-mechanical coupling, energy balance | `FpcmElectrostatics.*`; `FpcmWaves.TheFieldIsResolvedAndItsPowerBalances`; `FpcmSwitching.*` |
| Material-state evolution | `FpcmSwitching.*`; `FpcmStudio.TransitionsCyclesUncertaintyAndValidation` |
| Wave propagation, numerical stability | `FpcmWaves.TheFieldIsResolvedAndItsPowerBalances`; `FpcmVerification.APlatesResonanceConvergesWithTheMesh` |
| Baseline against controlled, configuration comparisons | `FpcmWaves.TheShuntSetsThePatchesStiffness...`, `-ASecondConfigurationBendsTheWave`; `FpcmLens.*` |
| Focusing metrics | `FpcmLens.TheStudyFocusesTheWaveAndTheSecondConfigurationMovesTheFocus` |
| Wave-routing objectives | `FpcmWaves.ASecondConfigurationBendsTheWave`; `FpcmOptimization.*` |
| Reflection and transmission | `FpcmVerification.ARegionOfPatchesReflectsAndTransmitsAndCreatesNoEnergy` |
| Resonance changes | `FpcmVerification.OpeningThePatchesRaisesAPlatesResonancesByTheirKindOfCurvature` |
| Control-field constraints, physical feasibility, objective evaluation | `FpcmOptimization.TheAdapterOffersTheCellsAchievableStatesAndSolvesEachCandidate` |
| Sensitivity | `FpcmOptimization.TheEngineFindsTheBestConfigurationAndPromotesItAsACommandedState` |
| Reproducibility | `FpcmVerification.AnInverseDesignIsReproducibleFromItsSeed`; `FpcmSwitching.APropertysSpreadFollowsItsParametersUncertainty` (seeded) |
| Electrical energy accounting, dissipation, switching limits | `FpcmSwitching.ACycleCostsCVSquaredAndItsLimitsAreChecked`; `FpcmLens.TheStudyFocuses...` (the shunts' zero loss, the driven cell's energy) |
| The studio, visualization | `FpcmStudio.*`; `FpcmPanelTest.*` |
| Existing material systems and solvers | `ComputingProgrammable.*`, `DistributedMaterials.*` (programmed elements and nodes through these materials); the plate is `mechanics` |
| Optimization | `FpcmOptimization.*` |
| Experimental Laboratory | `FpcmLaboratory.*` |
| Automation and MCP | `python/tests/test_fpcm_api.py` (the six RPCs, a job); MCP: open (below) |
| Demo Studio | `DemoStudio/EveryDemonstrationRunsFromACleanStateWithRealResults` (Demo S) |
| GUI and end-to-end of the reference application | `FpcmPanelTest.TheLensStudyRunsAsAJob`; Demo S |
| Regression | the t2 tier of every request: every core, GUI and demo suite of the repository |

No test needs laboratory hardware: every measurement in them is a synthetic file.

## Section 23: the completion criteria

| Criterion | Status |
|---|---|
| Field-programmable material architecture exists | met (RES-FPCM-001..006, `src/core/fpcm`) |
| Material internal state is spatially and temporally represented | met: per-cell state snapshots (commanded, actual, measured) at a revision; transitions in time (RES-FPCM-005, -014) |
| Constitutive models depend on supported control fields and material states | met for the two piezoelectric mechanisms (RES-FPCM-007..009) |
| At least one genuine field-responsive physical mechanism | met: two |
| Electrical control and electrode configurations represented | met (RES-FPCM-005, -028) |
| The electric field calculated or explicitly approximated | met: solved by the coupled piezoelectric solid; the reduced-order V / t stated where used (RES-FPCM-010) |
| Material response coupled to mechanical and wave physics | met: the plate's laminates (RES-FPCM-020); the prestress route estimated only (no geometric stiffness) |
| Spatially varying properties evaluated | met (RES-FPCM-017..019) |
| A field-controlled elastic-wave transformation demonstrated | met: suppression, bending, focusing and a moved focus (RES-FPCM-023, -033..036) |
| Baseline and controlled configurations compared quantitatively | met (RES-FPCM-022, -034) |
| Inverse design of physically achievable configurations | met (RES-FPCM-024..026) |
| Operating limits and energy costs | met to the extent the models support: envelope classes, C V^2 per cycle, the shunts' zero holding power; switching hardware's energy not modelled |
| Field-Programmable Materials Studio functional | met (RES-FPCM-027..031) |
| Experimental Laboratory integration available | met (RES-FPCM-037..039); no physical measurement exists, so nothing is experimentally validated |
| EPEWL-1 reproducible | met: from `examples/fpcm/epewl-1.resonant` by the evaluation `lensStudy`, the studio and Demo S |
| Demo S runs unattended and produces its artifact manifest | met (RES-FPCM-040) |
| Automation and MCP documented and tested | automation met (`docs/fpcm/API_AND_MCP.md`, `test_fpcm_api.py`); **MCP open**: the tool rows are not in `python/resonant_api/mcp.py` (held by another request) |
| Numerical verification and regression tests pass | the t2 run linked in each stage's evidence |
| Scientific limitations documented | this page, each stage's document, `IMPLEMENTATION_STATUS.md` |
| ADR, WORK, VER, status and coverage records | ADR-000279, -000312, ADR-000316; each stage's WORK and VER |
| The full T2 gate: core, GUI, audits, the reference application, the demos | the t2 tier; the CMake build and CTest run in the lead's periodic verification of master (ADR-000277), not in t2; packaging runs at release (ADR-000230), not per request |

The milestone is therefore complete except for the MCP tool rows, and nothing in it is experimentally
validated.

# Demonstration N - The Resonant Pendulum: presenter notes

*Two pendulums, one twisting rod: coupled motion, energy transfer, resonance and damping.*

Everything on screen is calculated by the application in this run from the
example's apparatus and the project's materials. It is a **simulation**:
nothing is measured. The narration states no numbers; read them from the
overlay, where each one comes from the calculation.

**What couples the pendulums.** Only the steel rod's twist between the two
clamps. The model has exactly that coupling (a torque proportional to the
difference of the two angles) and nothing else: no shared swinging support,
no air between the bobs. Do not describe any other coupling.

| Scene | Show | Say |
|---|---|---|
| 1. The apparatus | The orbit around the apparatus; the table of the model's values | Masses, coupling and drag follow from the geometry and the library's steel and air. |
| 2. The initial state | Pendulum 1 held aside, pendulum 2 hanging | Both are held, so the rod starts slightly twisted; that energy is in the ledger. |
| 3. The excitation | The release | The release is the only excitation; no force acts afterwards. |
| 4. The motion | The swing with the bobs' paths | The paths are the calculated samples, nothing smoothed beyond the cubic through angle and rate. |
| 5. The coupled response | In-phase mode, anti-phase mode, then the release again | Each mode on its own keeps its amplitude; the release is both, so it beats. |
| 6. Energy transfer | The energy curves and the transfer table | Almost all of it moves across in about half a beat period; the ledger residual is shown. |
| 7. Resonance | The sweep, then the build-up at each peak | Two peaks near the two modes; in the steady swing the drive's power equals the dissipation. |
| 8. Phase space | The phase portraits of the lossless release | Without losses the loops breathe; they never settle. |
| 9. Damping | The dampers and the air's drag | The dampers take almost everything; the air's share is small for steel spheres. |
| 10. Energy dissipation | The damped ledger | Stored plus dissipated equals the release's energy, within the stated residual. |

Run it unattended: `resonant --run-demo demo-n-resonant-pendulum` (add
`--demo-output <folder>`, and `--demo-video` to record it).

# ADR-000274: The visualization dock: contextual sections over the one workspace, closed until asked for

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-031 (Prompt 28, Part XIX)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-087..089.

**Builds on:** the visualization workspace (RES-VIS-084..086).

## Context

Part XIX asks for a coherent visualization workspace in the application - layer manager,
technique and quantity selectors, colour-map and transfer-function editors, probes, time,
slice, camera and comparison controls and a preset browser - without overcrowding the
primary workspace, with contextual panels, useful defaults and discoverability.

## Decision

1. **One dock, `VisualizationPanel`, with expandable sections** (a tool box): Layers, Layer,
   Probe, Time, Slice, Camera, Compare, Presets, Diagnostics. The Layer section shows only
   what applies to the selected layer's technique. Its layout is a Qt Designer form
   (`src/app/forms/VisualizationPanel.ui`), like every panel of the application; the
   engine's catalogs (techniques, quantities, colour maps, transfer functions, presets)
   fill its lists in code, so they never go out of step with the engine.
2. **The panel holds no state:** every control reads and writes the workspace through the
   same calls the Demo Studio makes, and refreshes on its `changed` signal.
3. **Useful defaults:** a new layer's technique fits its data, phasors start as their
   magnitude, a symmetric tensor as its von Mises equivalent, and the default colour map
   follows the quantity.
4. **Discoverable, not intrusive:** the dock is listed in Panels and closed by default; its
   help topic is reached by context help.

## Consequences

- A layer whose technique does not fit is not applied; the reason is shown in the panel.

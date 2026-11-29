# Port plan: per-slot hotends and mixed nozzle diameters (H3C) from Bambu Studio to Orca

Goal: slice one plate that uses a 0.2 mm Standard, a 0.4 mm and a 0.6 mm High Flow hotend on the H3C, with each hotend tracked by its rack slot (slot N = hotend N). Source: Bambu Studio HEAD 23a3375; target: Orca branch h3c-test-build. Both are AGPL-3.0, so porting is allowed with attribution. Research was read-only; line counts are estimates.

## How Bambu Studio does it
- A project-level switch, `multi_nozzle_diameter_mode`, allowed only for printers listed in `multi_nozzle_rules.json` (H3C, P3C).
- The diameter is chosen per filament (`filament_diameter_map`), not per object. A part gets a diameter through the filament it prints with. The filament slot switches to the sibling filament preset for that diameter.
- Printer and process presets stay on the 0.4 variant. Line widths scale by nozzle ratio; per-diameter retraction, wall loops, shells, support gaps and prime tower values come from the JSON rules.
- Layer heights: a 0.1 mm grid (for a 0.2 mm preset layer); the 0.2 nozzle prints every grid layer (0.1), the 0.4 merges two (0.2), the 0.6 merges three (0.3). This is the same band idea as Orca PR #17272, which Bambu's code it was adapted from.
- Note: Bambu has no 0.2 mm High Flow hotend. The target plate is 0.2 Standard + 0.4 + 0.6 High Flow.

## What Orca has today
- Counts per nozzle type on one extruder (`extruder_nozzle_stats`), one diameter per extruder. Now editable and synced from the printer for the H3C (local commit 1699b8bee).
- `filament_volume_map`, `filament_nozzle_map` and the layered nozzle grouping already exist.
- Everything that computes widths, flow, supports and layer limits asks "the extruder's diameter", so all H3C filaments resolve to one diameter.
- PR #17272 (per-extruder layer heights) is not in the current test build; it lives on its own branch and keys heights per physical extruder, which the H3C has only one of.

## Stages (each builds and is tested on its own; all gated behind the mode, so other printers must slice byte-identically)
1. Config keys: `extruder_nozzle_diameter`, `extruder_nozzle_slot`, `filament_diameter_map`, `multi_nozzle_diameter_mode`; project/3MF round trip. About 150 lines.
2. Per-slot nozzle list in libslic3r: nozzle id = physical slot. About 250 lines, with unit tests.
3. Nozzle inventory (project, printer sync, user edits, per-printer history). About 1300 lines.
4. Rack UI in the sidebar: per-slot cards (diameter + type), sync each slot from the printer. About 2500 to 3500 lines. After this stage: per-slot tracking, still single-diameter slicing.
5. Diameter per filament: width and flow scaling, nozzle matching by diameter. About 400 lines.
6. Per-diameter rules (retraction, walls, shells, supports, prime tower) and per-hotend retraction state. About 500 lines.
7. Layer bands per nozzle: rebase #17272 and key it per nozzle instead of per extruder, plus supports. 3000+ lines; the riskiest stage.
8. GUI: per-filament diameter picker, sibling filament presets, the mode toggle. About 1000 lines.
9. 3MF slice info for the printer (mode + per-plate diameters). About 60 lines.

Total: roughly 9,000 to 10,000 lines, mostly ported, not new. Stages 1 to 4 are useful on their own (per-slot tracking). Stages 5 to 7 are the slicing engine and need the PR author and Orca maintainers to agree on the design, since #17272 overlaps stage 7.

## Risks
- Output for every other printer (H2D, H2C, X1, non-Bambu) must not change with the mode off: run Orca's slice-check G-code comparison at every stage.
- Older Orca versions opening new 3MF files will report unknown keys.
- Orca's extra nozzle type (Extra High Flow, value 6) must never be written into files for Bambu printers.
- Printer sync uses data Orca already parses; slicing does not need Bambu's closed network plugin.

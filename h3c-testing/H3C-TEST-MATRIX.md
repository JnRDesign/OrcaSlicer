# H3C real-hardware test matrix for the norjms stack

Stack under test: #18017 (multi-nozzle slicing) + #18055 (H3C profiles) + #18052 / #18053 / #18054 (Device tab, rack, dryer) + Jake's #18116 (calibration) + branch `fix-manual-nozzle-diameter` (Nozzle Manual fix, stacked on #18017). Build: jnr-daily or a fresh integrated build; write the commit in the header of the results.

Printer: Bambu Lab H3C, firmware (fill in), AMS 3H, LAN mode, Linux (Fedora 45). Do not run printer tests while another print is running.

Rack layout since 2026-12-07 (check the live layout on the Device tab or the HA `hotendrack_printtool_N` sensors before each session): T1, T3, T5, T6, T7 = 0.4 hardened steel; T2, T4 = 0.6 High Flow (side by side, auto-refill pair); T8 = 0.4 TPU 2.85 (HT01); T9 = 0.2 hardened steel. AMS slot N feeds hotend N.

Reused from TEST-PLAN.md and results/: the Gridfinity bin (`~/Downloads/GridFinity Boxes v2/single parts/bin-2x2x1.3mf`, part "bin" = filament 1, "bin-band" = filament 2), the 04-slice Bambu Studio comparison (Studio 3h05m vs Orca 2h50m for that bin), the XenoToy 0.2 print (Studio, 2026-12-05, good), and the prime tower lesson (keep prime volume 45; tower position x200 y220 for mixed 0.2 + 0.4 or the slice fails "outside printable area").

How to read a sliced file (for the "Expected" checks):

- `unzip -p file.gcode.3mf Metadata/plate_1.gcode | grep -nE "M620.10|M983.3|M620 S|T[0-9]+$" | head`
- `unzip -p file.gcode.3mf Metadata/slice_info.config`
- `unzip -p file.gcode.3mf Metadata/project_settings.config | grep -E "extruder_nozzle_(slot|diameter|volume_type)|filament_nozzle_map|filament_map_mode"`

Result column: PASS / FAIL / PARTIAL plus a one-line note and the file name in results/. "Prior" lists evidence that already exists, so the row can be re-run or skipped.

## A. File acceptance (slice_info, HMS 0502-4010)

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| A1 | Printer accepts an Orca file | Bin, 1 color | H3C 0.4, 0.20mm Standard, PETG in slot 1 | Sends, starts, no HMS 0502-4010. slice_info has `pause_count`, `support_material_on_wipe_tower`, `multi_nozzle_diameter_mode` per plate and `directly_used`, `total_load_time`, `total_unload_time` per filament | Calibration job accepted in the #18116 test (posted 12-07). #17273 files were rejected with 0502-4010 | |
| A2 | Rack slots match the printer | Same file as A1 | Rack synced in the Device tab before slicing | `extruder_nozzle_slot` and `extruder_nozzle_diameter` in the file list the real rack (0..8 with the sizes above) | | |
| A3 | Rack changed after slicing | A1 file sliced, then swap one hotend (or pick a file sliced before a swap) | Send without re-slicing | Orca re-syncs and warns, or the printer rejects with 0502-4010. Note which | | |

## B. Single nozzle

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| B1 | Single 0.4 | Bin, 1 color | 0.4 PETG, slot 1 (T1) | Prints on T1, no tool change, time within 10% of Studio | Slice only: Orca 2h50m vs Studio 3h05m (04-slice-notes) | |
| B2 | Single 0.2 | XenoToy | 0.10mm Standard @BBL H3C 0.2 nozzle, PETG 0.2 preset (max volumetric 1.5), slot 9 (T9) | Prints on T9, `M620.10 ... H0.2`, detail matches the Studio print | Studio print 12-05 was good | |
| B3 | Single 0.6 HF | Bin, 1 color | 0.6 nozzle preset, High Flow, PETG slot 2 (T2) | Prints on T2, `H0.6`, High Flow K value used | | |

## C. Mixed diameters (0.2 / 0.4 / 0.6 HF)

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| C1 | Two colors, same size | Bin + band | 0.4, slots 1 and 3, Auto For Flush | Two hotends, one filament change, tower clean | Slice only (04-slice-notes): 1 change, matches Studio | |
| C2 | 0.6 body + 0.4 band | Bin + band | Mixed nozzle sizes on, body on 0.6 HF (slot 2), band on 0.4 (slot 1), Auto For Flush | Body filament: `M620.10 ... H0.6`, `M983.3 ... A0.6`; band: `H0.4`. Walls and widths scale to each size. Prints clean | G-code check only (12-03, 0.4/0.4/0.6 HF): correct in Auto For Flush | |
| C3 | Three sizes | Small part with a fine-detail feature and support interface | 0.2 (slot 9) detail/interface, 0.4 (slot 1), 0.6 HF (slot 2) body; 0.20mm process | Layers on the shared grid: 0.1 / 0.2 / 0.3. Each filament on its own size. Tower at x200 y220 | | |
| C4 | Size not installed | Bin + band | Set the band filament to 0.8 | Clear message before slicing or sending (missing hotend size), no silent fallback | | |
| C5 | Mixed mode off | Bin + band | Mixed nozzle sizes off, both filaments 0.4 | Only 0.4 hotends used; the 0.6 and 0.2 are never picked | | |

## D. TPU nozzle (TPU285)

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| D1 | TPU alone | Small flexible part | 2.85 TPU in slot 8 (T8) | Prints on T8. File carries `TPU285` for slot 8. Printer accepts | | |
| D2 | TPU + rigid | Part with a TPU pad | PETG slot 1 + TPU slot 8 | TPU stays on T8 in every grouping mode; PETG never goes to T8 | | |
| D3 | Wrong filament on the TPU hotend | Bin | Force PETG onto T8 (Manual map via a Studio 3mf) | Refused or a clear warning, no print on the TPU hotend | | |

## E. Filament grouping: auto vs manual

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| E1 | Auto For Flush | 3 filaments: 0.4, 0.4, 0.6 HF | Default mode | `filament_nozzle_map` picks real slots, each `H` value matches its hotend | 12-03: map 2,0,3, `H0.6` correct (G-code only) | |
| E2 | Auto For Match (filament saving) | Same | Filament-saving mode | Filaments stay on the hotends that already hold them | | |
| E3 | Nozzle Manual | Same plate saved from Bambu Studio in Nozzle Manual, hotends 1, 3, 4 | Open the 3mf in Orca, slice | Without the fix: map becomes 0,1,2 and the 0.6 gets `H0.4` (reproduced 12-03). With `fix-manual-nozzle-diameter`: map stays 0,2,3 and hotend 4 gets `H0.6` / `A0.6` | Bug reproduced 12-03 | |
| E4 | By object (sequential) | 2 objects, 2 filaments on 0.4 and 0.6 HF | Print sequence: by object | Same per-hotend `H` values as E1 (uses the by-object grouping path the fix also covers) | | |
| E5 | Auto-refill pair | Long single-color print | Same PETG in slots 2 and 4 (both 0.6 HF) | Printer switches to T4 when slot 2 runs out (needs auto-refill support; note if Orca blocks or ignores it) | | |

## F. Prime tower

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| F1 | Default tower | C2 plate | Prime volume 45, tower max speed 150 | Clean walls at every change, tower stands to the last change | Studio lesson 12-09: prime 15 ruined walls, keep 45 | |
| F2 | Tower position | C3 plate | Tower near the back edge | Slices without "outside printable area"; G-code stays inside the bed | x200 y220 needed for 0.2 + 0.4 (12-05) | |
| F3 | Temperature after the tower | C2 plate, ASA or PETG above `nozzle_temperature_range_high` | Tower interface on | Print temperature restored after each tower visit (watch for #13807: `M104` missing after the interface `M109`) | | |

## G. Tree supports

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| G1 | Tree support, one size | Overhang test | Tree (auto), 0.4, same filament | Same quality as Studio | | |
| G2 | Interface on a smaller nozzle | Overhang test | Body 0.6 HF, Support for PLA/PETG interface on 0.2 or 0.4 | Interface printed by the smaller hotend, removes cleanly, layer grid holds | | |
| G3 | Support filament on another material | ASA part | Support for ABS interface on its own 0.4 hotend | Clean separation, no blobs at the interface changes | | |

## H. Calibration on rack hotends (#18116)

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| H1 | Auto Flow Dynamics, 0.4 | Calibration wizard | Slot 7, Bambu PLA Pure, 0.4 Standard, Textured PEI | Accepted, finishes, result saved to that hotend | PASS (posted on #18116, 12-07) | |
| H2 | Auto Flow Dynamics, 0.6 HF | Calibration wizard | Slot 2 or 4, PETG, 0.6 High Flow | Only 0.6 HF slots selectable, file sends `H0.6`, result stored per hotend | | |
| H3 | Multi-filament auto run | Calibration wizard | Two or three slots at once, mixed sizes | No crash (#18130), `filament_ids` filled, one result per hotend | | |
| H4 | Manual PA line and flow ratio on 0.2 | Calibration wizard | Slot 9, PETG 0.2 | Pattern prints on T9, saved result shows in the history with the Nozzle ID | | |

## I. Dryer (#18054)

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| I1 | Start and stop | Device tab | AMS 3H, 45 to 85 C range, PETG temperature | State goes idle, heating, dehumidifying; image changes per state; Stop returns to idle | | |
| I2 | During a print | Device tab while printing | Dryer on | State shown correctly; no print disturbance | | |

## J. Send

| ID | Feature | Test file / plate | Settings | Expected | Prior | Result |
|---|---|---|---|---|---|---|
| J1 | LAN send, external storage on | A1 file | "Store sent files on external storage" on, USB drive in | File lands on the USB drive; HA cover image, weight and Bambuddy thumbnail show | | |
| J2 | Send through Bambuddy | A1 file | H3C Queue virtual printer (.250) | Bambuddy accepts and dispatches; printer starts | | |
| J3 | No external storage | A1 file | USB drive removed | Clear message or prints from internal storage; note which | | |
| J4 | Device tab, rack and slots | Device tab | Connected | Nine slots, nine rack positions with temperatures, slot to hotend labels | PASS for slots and labels (12-07, #18053); rack controls and status panel not checked | |

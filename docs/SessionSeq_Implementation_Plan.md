# SessionSeq Implementation Plan (v1)

## 0. Preconditions
- Read `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/Designing for Rec Access.md`.
- Confirm VCV SDK/toolchain availability before build (local `~/Rack-SDK` or equivalent).
- Confirm project folder/repo location for code (`/Users/studiomac/Documents/open code projects/SessionSeq`).
- This spec set was reviewed 2026-12-19 for internal consistency (scope, control names, run/reset behavior, queue/stop-all rules, and RackAccess constraints). Re-review if scope changes.

## 1. Project setup
1. Create project folder `/Users/studiomac/Documents/open code projects/SessionSeq` (if missing).
2. Scaffold standard VCV Rack plugin (`plugin.json`, `Makefile`, `src/plugin.*`, `src/SessionSeq.cpp`, `res/SessionSeq.svg`, `LICENSE`/metadata as needed).
3. Set manifest version to `2.x` (Rack 2 ABI major), e.g. `2.0.0`.
4. Use slug/name/brand consistent with repo naming.

## 2. Data structures
1. Define enums for params/inputs/outputs/lights in panel/tab order groups.
2. Add `SceneData` struct:
   - lengthBars, followAction, followTarget, randomStart, randomEnd, sceneCvValue
   - targetAction[16]
3. Add module state:
   - global settings
   - selected/active/queued scene
   - per-output gate state and pulse generators
   - transport counters and triggers
4. Add clamp/sanitize helpers for all loaded/runtime values.

## 3. Core engine
1. Implement run/reset/clock behavior matching SessionSwitch/SessionMod:
   - run input gate when connected
   - reset to Scene 1 + counters reset + reset pulse
   - manual active scene change resets bar counters
   - follow-stop syncs Run switch
2. Implement scene selection/active/queued logic.
3. Implement quantized queue/launch-next.
4. Implement follow actions at scene-length boundary.
5. Implement target actions:
   - No Action
   - Trigger (pulse)
   - Gate On
   - Gate Off
6. Implement Stop All (gates off all 16 outputs, clear pulses, clear queued state).
7. Implement CV outputs by mode.

## 4. Focused editor wiring (accessibility-critical)
1. Selected Scene drives scene-setting params.
2. Selected Target + Selected Scene drives Target Action param.
3. When Selected Scene/Target changes, load stored values into editor params.
4. When editor param changes, write back to stored scene data.
5. Avoid feedback loops (only write when changed; initialize on load/reset).
6. Keep tab order contiguous and small (no per-scene/per-target exposed grid).

## 5. UI/panel
1. Build SVG panel with clear labels and grouped sections.
2. Add widgets in exact tab-order groups:
   - Transport/Global
   - Scene control
   - Scene settings editor
   - Target action editor
   - CV output settings
   - Fixed action output jacks
   - Optional performance inputs (end)
3. Use standard widgets only.
4. Ensure names are specific (SJ Action Output 1 etc.).

## 6. Save/load
1. JSON serialize global + all scenes + selected/active/queued indices.
2. JSON deserialize with clamping/default fallback.
3. Reset transient runtime state on load (pulses/counters) safely.
4. Verify no stale trigger pulse on load.

## 7. Documentation
1. Keep `docs/` specs updated with any implementation deltas.
2. Add README usage notes:
   - Sample Jockey patch recipes
   - changeover/stop limitations (no SJ stop jack)
   - ConFlyp mapping note (no built-in MIDI learn)

## 8. Mandatory completion cycle (per build)
1. Bug sweep (whole module).
2. Fix all found issues before proceeding.
3. Behaviour-preserving cleanup.
4. Accessibility/stability/reliability sweep (whole module).
5. Safe refinements (no regressions).
6. Confirm manifest major matches Rack 2 before packaging.
7. Clean build + dist; hash-verified install to Rack plugins folder.
8. Copy package to test-build location and live-machine location (no build number in filename).
9. Publish to GitHub only with explicit owner go-ahead.
10. Update MemoryWrites.md before finishing.

## 9. Suggested build order (checkpoints)
- CP1: scaffold + params/ports + panel/tab order (no engine logic beyond defaults)
- CP2: run/reset/clock/scene progression
- CP3: queue/launch/follow/stop-all/target actions
- CP4: save/load + status/readouts
- CP5: sweeps/cleanup/refinement + package/install/copy (+ publish only if requested)

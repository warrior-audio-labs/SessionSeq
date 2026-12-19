# SessionSeq Acceptance Checklist (v1)

## A. Build/readiness
- [ ] Plugin scaffold builds on macOS (Rack SDK 2).
- [ ] `plugin.json` major version is `2` (Rack 2 ABI).
- [ ] No build-numbered plugin filename.
- [ ] Clean rebuild passes before packaging.

## B. Accessibility (RackAccess)
- [ ] No 2D scene/target grid; focused editors only.
- [ ] All params/inputs/outputs have clear, specific names.
- [ ] Tab order is contiguous by functional group.
- [ ] Selected Scene / Selected Target / Target Action workflow is usable by keyboard + VoiceOver.
- [ ] Active/Queued/Selected status is readable.
- [ ] No hidden gesture-only important actions.
- [ ] Standard VCV widgets/ports only.

## C. Functional
- [ ] Run/Reset matches SessionSwitch/SessionMod behavior.
- [ ] Run input gate wins when connected; Run switch works when disconnected.
- [ ] Reset goes to Scene 1, resets counters, fires reset pulse.
- [ ] Manual active scene change resets bar/scene counters.
- [ ] Follow Stop keeps Run switch in sync.
- [ ] Queue Selected Scene works.
- [ ] Queued launch happens at next quantize boundary when Run is On.
- [ ] Launch Selected Scene Now works (immediate; works when stopped without forcing Run On).
- [ ] Cancel Queued Scene works.
- [ ] Quantize options work (Immediate/1 beat/1 bar/2 bars/4 bars).
- [ ] Follow actions work (Next/Previous/Repeat/Stop/Jump/Random).
- [ ] Scene length respected.
- [ ] Per-target actions work: No Action/Trigger/Gate On/Gate Off.
- [ ] Trigger pulse length applied.
- [ ] Stop All gates off all 16 outputs and clears pulses/queued state.
- [ ] CV outputs follow selected modes.

## D. Integration
- [ ] SJ Action outputs can drive Sample Jockey slot trigger inputs.
- [ ] SJ Action outputs can drive Sample Jockey group trigger inputs.
- [ ] Generic Action outputs can drive external sequencer/sound-source trigger/gate inputs.
- [ ] Recommended changeover recipes documented.

## E. Stability/reliability
- [ ] No crashes on malformed/missing JSON.
- [ ] Loaded values clamped.
- [ ] No stale pulses on load/reset.
- [ ] No NaN/inf propagation in outputs/state.
- [ ] Save/load preserves per-scene target actions.

## F. Cross-machine / packaging
- [ ] No hardcoded machine-specific paths in plugin runtime.
- [ ] macOS package/install/copy steps verified when built.
- [ ] GitHub publish only with explicit owner go-ahead.

## G. Completion report
- [ ] Plain-English report includes what changed, sweeps/fixes, install/copy/publish status, and pending testing.

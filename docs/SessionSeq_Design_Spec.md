# SessionSeq Design Spec (v1)

## 1. Purpose
SessionSeq is an accessible, RackAccess-first scene launcher/orchestrator for live use in VCV Rack.

It launches scene-based actions to control:
- Sample Jockey (primary focus)
- other samplers/sequencers/sound sources (generic focus)

SessionSeq sends control signals (trigger/gate/CV/clock/run/reset). It does **not** play audio and does **not** provide an Ableton-style 2D clip grid.

## 2. Scope

### In scope (v1)
- Scene launcher with 1–64 scenes.
- Focused editor model (no grid): Selected Scene + Selected Target.
- Fixed output banks (Option A):
  - 8 SJ Action outputs
  - 8 Generic Action outputs
  - 2 CV outputs
  - Clock/Run/Reset inputs and outputs
- Per-scene, per-target actions: `No Action`, `Trigger`, `Gate On`, `Gate Off`.
- Queued/pending scene + launch next (quantized).
- Launch quantize: Immediate / 1 beat / 1 bar / 2 bars / 4 bars.
- Follow actions: Next / Previous / Repeat / Stop / Jump to scene / Random.
- Scene length (bars).
- Stop All (gates off all action outputs).
- Trigger pulse length.
- Per-scene CV value and CV output modes.
- All important controls exposed as standard Rack params/inputs/outputs with clear names for ConFlyp/MIDI-Map.

### Out of scope (v1)
- Built-in MIDI Learn (use ConFlyp/VCV MIDI-Map instead).
- Audio playback/sampling/recording.
- Visual 2D clip matrix UI.
- Per-cell hidden gestures.
- Probability/conditional launch, independent per-track follow actions, scene banks/naming UI (possible later).

## 3. User/accessibility constraints (non-negotiable)
- RackAccess compatibility is first priority.
- VoiceOver-first: clear spoken names, real units, predictable state.
- No tab-order explosion. No 2D scene/target grid.
- Contiguous functional groups in panel layout and RackAccess tab order.
- Standard VCV widgets/params/ports/menus only.
- No hidden gesture-only actions for important functions.
- Accessibility, stability, reliability, and cross-machine compatibility must not regress.

## 4. Integration model

### Sample Jockey (primary)
SessionSeq controls Sample Jockey by patching outputs to SJ inputs:
- SJ slot trigger inputs (`Slot N Trigger Input`)
- SJ group trigger inputs (`Trigger Group 1-8 CV Input`)

SJ has no dedicated stop jack. Reliable stop/changeover uses:
- Trigger actions (start/change)
- Gate Off actions (for gate-controlled setups)
- SJ Exclusive trigger groups for takeover
- Stop All = gates off on all action outputs

### Generic
The same action outputs can be patched to any sequencer/sound-source trigger/gate/run/reset-style input (as appropriate).

## 5. Core concepts

### Scene
A stored scene preset containing:
- scene timing/follow settings
- scene CV value
- 16 target actions (one per fixed action output)

### Target
A fixed control destination represented by one physical output jack.
- Targets 1–8: SJ Action Output 1–8
- Targets 9–16: Generic Action Output 1–8

The user patches a target output to the actual destination module input.

### Action (per scene per target)
- `No Action`: leave output state unchanged
- `Trigger`: send a one-shot pulse (Trigger Pulse Length)
- `Gate On`: set output high
- `Gate Off`: set output low

## 6. Run/Reset behavior (match SessionSwitch/SessionMod)
- Run input follows gate when connected (high = run, low = stop); Run switch is kept in sync.
- When no Run input is connected, Run switch controls playback.
- When Run is Off, scene progression/follow actions stop.
- Follow-action Stop keeps latching Run switch in sync (Off).
- Reset (button or input) resets transport counters/clock phase, sets Active Scene to Scene 1, fires reset pulse/output.
- Manual active-scene change resets bar/scene counters for predictable timing.

## 7. Scene launch behavior
- `Queue Selected Scene` arms pending scene.
- Queued scene launches at the next quantize boundary when Run is On.
- `Launch Selected Scene Now` launches immediately (allowed even when stopped, for prep; this does not force Run On).
- `Cancel Queued Scene` clears pending scene.
- Quantize options: Immediate, 1 beat, 1 bar, 2 bars, 4 bars.
- Follow actions evaluated at scene length boundary (clock-synced) while running.

## 8. Stop All behavior
- Sets all 16 action outputs to Gate Off.
- Cancels active trigger pulses.
- Clears queued/pending launch state (recommended, avoids surprise launches).
- Does not alter stored scene data.

## 9. Data model

### Global
- clockSource, bpm, run, quantize, triggerPulseLengthMs
- sceneCount, selectedSceneIndex, activeSceneIndex, queuedSceneIndex
- cvOut1Mode, cvOut2Mode
- transport runtime counters (phase/clockCount/barsInScene)

### Per scene (1..64)
- lengthBars
- followAction
- followTargetScene
- randomRangeStart
- randomRangeEnd
- sceneCvValue
- targetActions[16] (`NoAction|Trigger|GateOn|GateOff`)

### Runtime
- per-output gate state[16]
- per-output pulse generator[16]
- pending launch state
- status/readout values

## 10. Save/load rules
- Persist global settings and all per-scene data.
- Persist selected/active/queued scene indices (clamped on load).
- On load: clamp ranges; reset transient pulse/timing state safely; no stale pulses.
- Do not crash on malformed/missing JSON; fall back to defaults.

## 11. Risks / constraints
- No stop jack in Sample Jockey: stop is by gate-off/patch pattern.
- No grid UI: all editing via focused selectors.
- Avoid scope creep into sampling/clip editing.
- Keep panel/control count manageable.

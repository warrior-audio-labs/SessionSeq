# SessionSeq Control Spec (v1)

## Tab/order groups (contiguous)
1. Transport / Global
2. Scene control (focused)
3. Scene settings editor (Selected Scene)
4. Target action editor (Selected Scene + Selected Target)
5. CV output settings
6. Fixed action output jacks
7. Optional performance inputs

## A. Transport / Global

| ID (proposed) | Type | Range / options | Default | Name / label |
|---|---|---:|---:|---|
| CLOCK_SOURCE_PARAM | switch/enum | Internal, External | Internal | Clock Source |
| BPM_PARAM | knob | 30–300 BPM | 120 BPM | BPM |
| CLOCKS_PER_BAR_PARAM | snap knob | 1–32 | 16 | Clocks per Bar |
| RUN_PARAM | latch switch | Off, On | Off | Run |
| RESET_PARAM | momentary button | trigger | - | Reset |
| QUANTIZE_PARAM | enum | Immediate, 1 beat, 1 bar, 2 bars, 4 bars | 1 bar | Launch Quantize |
| TRIGGER_PULSE_LENGTH_PARAM | knob | 1–500 ms | 50 ms | Trigger Pulse Length |
| CLOCK_INPUT | input | clock/gate | - | Clock Input |
| RUN_INPUT | input | gate (>=1V run) | - | Run Input |
| RESET_INPUT | input | trigger/gate | - | Reset Input |
| CLOCK_OUTPUT | output | 10V pulse | - | Clock Output |
| RUN_OUTPUT | output | 10V gate | - | Run Output |
| RESET_OUTPUT | output | 10V pulse | - | Reset Output |

## B. Scene control (focused)

| ID (proposed) | Type | Range / options | Default | Name / label |
|---|---|---:|---:|---|
| SCENE_COUNT_PARAM | snap knob | 1–64 | 8 | Scene Count |
| SELECTED_SCENE_PARAM | snap knob | 1–64 | 1 | Selected Scene |
| ACTIVE_SCENE_PARAM | readout param | 1–64 | 1 | Active Scene |
| QUEUED_SCENE_PARAM | readout param | None + 1–64 (internal -1/0-63) | None | Queued Scene |
| QUEUE_SELECTED_SCENE_PARAM | button | trigger | - | Queue Selected Scene |
| LAUNCH_SELECTED_SCENE_PARAM | button | trigger | - | Launch Selected Scene Now |
| CANCEL_QUEUED_SCENE_PARAM | button | trigger | - | Cancel Queued Scene |
| STOP_ALL_PARAM | button | trigger | - | Stop All |

## C. Scene settings editor (Selected Scene)

| ID (proposed) | Type | Range / options | Default | Name / label |
|---|---|---:|---:|---|
| SCENE_LENGTH_PARAM | snap knob | 1–64 bars | 4 bars | Scene Length |
| FOLLOW_ACTION_PARAM | enum | Next, Previous, Repeat, Stop, Jump to scene, Random | Next | Follow Action |
| FOLLOW_TARGET_PARAM | snap knob | 1–64 | 1 | Follow Target Scene |
| RANDOM_RANGE_START_PARAM | snap knob | 1–64 | 1 | Random Range Start |
| RANDOM_RANGE_END_PARAM | snap knob | 1–64 | 8 | Random Range End |
| SCENE_CV_VALUE_PARAM | knob | 0–10 V | 0 V | Scene CV Value |

## D. Target action editor (focused)

| ID (proposed) | Type | Range / options | Default | Name / label |
|---|---|---:|---:|---|
| SELECTED_TARGET_PARAM | snap knob | 1–16 | 1 | Selected Target |
| TARGET_BANK_PARAM | readout param | SJ Action 1-8, Generic Action 1-8 | SJ Action 1-8 | Target Bank |
| TARGET_ACTION_PARAM | enum | No Action, Trigger, Gate On, Gate Off | No Action | Target Action |

### Internal (not exposed as per-cell params)
- `sceneData[64].targetAction[16]`

## E. CV outputs

| ID (proposed) | Type | Range / options | Default | Name / label |
|---|---|---:|---:|---|
| CV_OUT1_MODE_PARAM | enum | Scene CV Value, Active Scene Number, Selected Scene Number, Queued Scene Number | Scene CV Value | CV Output 1 Mode |
| CV_OUT2_MODE_PARAM | enum | Scene CV Value, Active Scene Number, Selected Scene Number, Queued Scene Number | Active Scene Number | CV Output 2 Mode |
| CV_OUTPUT_1 | output | voltage | - | CV Output 1 |
| CV_OUTPUT_2 | output | voltage | - | CV Output 2 |

## F. Fixed action outputs

| ID (proposed) | Type | Default | Name / label |
|---|---|---:|---|
| SJ_ACTION_OUTPUT_1..8 | output | 0V | SJ Action Output 1..8 |
| GENERIC_ACTION_OUTPUT_1..8 | output | 0V | Generic Action Output 1..8 |

## G. Optional performance inputs (v1 if panel space allows; otherwise v1.1)

| ID (proposed) | Type | Name / label |
|---|---|---|
| SCENE_SELECT_CV_INPUT | input | Scene Select CV Input |
| QUEUE_LAUNCH_TRIGGER_INPUT | input | Queue or Launch Trigger Input |
| STOP_ALL_TRIGGER_INPUT | input | Stop All Trigger Input |

## Behavior notes
- Run input gate wins when connected; otherwise Run switch controls.
- Reset = Scene 1, counters cleared, reset pulse fired.
- Manual active scene change resets bar/scene counters.
- Follow Stop keeps Run switch in sync.
- Queue Selected Scene arms pending scene; queued launch happens at next quantize boundary when Run is On.
- Launch Selected Scene Now launches immediately (even when stopped) and resets scene timing counters for predictability.
- Stop All = Gate Off for all 16 outputs, clear pulses, clear queued state.
- Trigger uses Trigger Pulse Length.
- CV Out modes include Scene CV Value / Active Scene Number / Selected Scene Number / Queued Scene Number.
- No built-in MIDI Learn; all controls standard/named for ConFlyp/MIDI-Map.

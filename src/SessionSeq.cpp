
#include "plugin.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace {

static inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
static inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
static inline float sanitize(float v) {
	return std::isfinite(v) ? v : 0.f;
}

enum QuantizeMode {
	QUANT_IMMEDIATE = 0,
	QUANT_1_BEAT,
	QUANT_1_BAR,
	QUANT_2_BARS,
	QUANT_4_BARS,
	QUANT_LEN
};

enum FollowAction {
	FOLLOW_NEXT = 0,
	FOLLOW_PREVIOUS,
	FOLLOW_REPEAT,
	FOLLOW_STOP,
	FOLLOW_JUMP,
	FOLLOW_RANDOM,
	FOLLOW_LEN
};

enum TargetAction {
	ACTION_NONE = 0,
	ACTION_TRIGGER,
	ACTION_GATE_ON,
	ACTION_GATE_OFF,
	ACTION_LEN
};

static constexpr int MAX_SCENES = 64;
static constexpr int TARGETS = 16;
static constexpr int SJ_TARGETS = 8;
static constexpr int GENERIC_TARGETS = 8;

struct SceneData {
	int lengthBars = 4;
	int followAction = FOLLOW_NEXT;
	int followTarget = 0;
	int randomRangeStart = 0;
	int randomRangeEnd = 7;
	float sceneCvValue = 0.f;
	uint8_t targetAction[TARGETS] = {};

	void clamp(int sceneCount) {
		lengthBars = clampi(lengthBars, 1, 64);
		followAction = clampi(followAction, 0, FOLLOW_LEN - 1);
		int maxScene = clampi(sceneCount - 1, 0, MAX_SCENES - 1);
		followTarget = clampi(followTarget, 0, maxScene);
		randomRangeStart = clampi(randomRangeStart, 0, maxScene);
		randomRangeEnd = clampi(randomRangeEnd, 0, maxScene);
		sceneCvValue = clampf(sanitize(sceneCvValue), 0.f, 10.f);
		for (int i = 0; i < TARGETS; i++)
			targetAction[i] = (uint8_t)clampi(targetAction[i], 0, ACTION_LEN - 1);
	}
};

struct SessionSeq : Module {
	enum ParamId {
		// 1) Transport / Global
		CLOCK_SOURCE_PARAM,
		BPM_PARAM,
		CLOCKS_PER_BAR_PARAM,
		RUN_PARAM,
		RESET_PARAM,
		QUANTIZE_PARAM,
		TRIGGER_PULSE_LENGTH_PARAM,
		// 2) Scene control
		SCENE_COUNT_PARAM,
		SELECTED_SCENE_PARAM,
		ACTIVE_SCENE_PARAM,
		QUEUED_SCENE_PARAM,
		QUEUE_SELECTED_SCENE_PARAM,
		LAUNCH_SELECTED_SCENE_PARAM,
		CANCEL_QUEUED_SCENE_PARAM,
		STOP_ALL_PARAM,
		// 3) Scene settings editor
		SCENE_LENGTH_PARAM,
		FOLLOW_ACTION_PARAM,
		FOLLOW_TARGET_PARAM,
		RANDOM_RANGE_START_PARAM,
		RANDOM_RANGE_END_PARAM,
		SCENE_CV_VALUE_PARAM,
		// 4) Target action editor
		SELECTED_TARGET_PARAM,
		TARGET_BANK_PARAM,
		TARGET_ACTION_PARAM,
		// 5) CV output settings
		CV_OUT1_MODE_PARAM,
		CV_OUT2_MODE_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		CLOCK_INPUT,
		RUN_INPUT,
		RESET_INPUT,
		SCENE_SELECT_CV_INPUT,
		QUEUE_LAUNCH_TRIGGER_INPUT,
		STOP_ALL_TRIGGER_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		CLOCK_OUTPUT,
		RUN_OUTPUT,
		RESET_OUTPUT,
		CV_OUTPUT_1,
		CV_OUTPUT_2,
		SJ_ACTION_OUTPUT_1,
		SJ_ACTION_OUTPUT_2,
		SJ_ACTION_OUTPUT_3,
		SJ_ACTION_OUTPUT_4,
		SJ_ACTION_OUTPUT_5,
		SJ_ACTION_OUTPUT_6,
		SJ_ACTION_OUTPUT_7,
		SJ_ACTION_OUTPUT_8,
		GENERIC_ACTION_OUTPUT_1,
		GENERIC_ACTION_OUTPUT_2,
		GENERIC_ACTION_OUTPUT_3,
		GENERIC_ACTION_OUTPUT_4,
		GENERIC_ACTION_OUTPUT_5,
		GENERIC_ACTION_OUTPUT_6,
		GENERIC_ACTION_OUTPUT_7,
		GENERIC_ACTION_OUTPUT_8,
		OUTPUTS_LEN
	};
	enum LightId {
		RUN_LIGHT,
		LIGHTS_LEN
	};

	SceneData scenes[MAX_SCENES];

	// Transport/runtime
	bool running = false;
	float internalClockPhase = 0.f;
	int clockCountInBar = 0;
	int barsInScene = 0;
	int prevActiveScene = 0;
	int queuedScene = -1; // -1 = none

	// Output runtime
	bool gateState[TARGETS] = {};
	dsp::PulseGenerator triggerPulse[TARGETS];
	dsp::PulseGenerator clockPulse;
	dsp::PulseGenerator resetPulse;

	// Triggers
	dsp::SchmittTrigger clockInTrig;
	dsp::SchmittTrigger runInTrig;
	dsp::SchmittTrigger resetInTrig;
	dsp::SchmittTrigger resetBtnTrig;
	dsp::SchmittTrigger queueBtnTrig;
	dsp::SchmittTrigger launchBtnTrig;
	dsp::SchmittTrigger cancelQueueBtnTrig;
	dsp::SchmittTrigger stopAllBtnTrig;
	dsp::SchmittTrigger sceneSelectCvTrig;
	dsp::SchmittTrigger queueLaunchInTrig;
	dsp::SchmittTrigger stopAllInTrig;

	// Focused editor sync
	int lastSelectedScene = -1;
	int lastSelectedTarget = -1;
	int lastEditorSceneAction = -1;


	SessionSeq() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		configSwitch(CLOCK_SOURCE_PARAM, 0.f, 1.f, 0.f, "Clock Source", {"Internal", "External"});
		configParam(BPM_PARAM, 30.f, 300.f, 120.f, "BPM", " BPM");
		configParam(CLOCKS_PER_BAR_PARAM, 1.f, 32.f, 16.f, "Clocks per Bar");
		getParamQuantity(CLOCKS_PER_BAR_PARAM)->snapEnabled = true;
		configSwitch(RUN_PARAM, 0.f, 1.f, 0.f, "Run", {"Off", "On"});
		configButton(RESET_PARAM, "Reset");
		configSwitch(QUANTIZE_PARAM, 0.f, QUANT_LEN - 1, QUANT_1_BAR, "Launch Quantize", {"Immediate", "1 beat", "1 bar", "2 bars", "4 bars"});
		configParam(TRIGGER_PULSE_LENGTH_PARAM, 0.001f, 0.5f, 0.05f, "Trigger Pulse Length", " ms", 0.f, 1000.f);

		configParam(SCENE_COUNT_PARAM, 1.f, MAX_SCENES, 8.f, "Scene Count", " scenes");
		getParamQuantity(SCENE_COUNT_PARAM)->snapEnabled = true;
		configParam(SELECTED_SCENE_PARAM, 1.f, MAX_SCENES, 1.f, "Selected Scene");
		getParamQuantity(SELECTED_SCENE_PARAM)->snapEnabled = true;
		configParam(ACTIVE_SCENE_PARAM, 1.f, MAX_SCENES, 1.f, "Active Scene");
		getParamQuantity(ACTIVE_SCENE_PARAM)->snapEnabled = true;
		configParam(QUEUED_SCENE_PARAM, 0.f, MAX_SCENES, 0.f, "Queued Scene"); // 0 = none, 1..64 = scene
		getParamQuantity(QUEUED_SCENE_PARAM)->snapEnabled = true;
		configButton(QUEUE_SELECTED_SCENE_PARAM, "Queue Selected Scene");
		configButton(LAUNCH_SELECTED_SCENE_PARAM, "Launch Selected Scene Now");
		configButton(CANCEL_QUEUED_SCENE_PARAM, "Cancel Queued Scene");
		configButton(STOP_ALL_PARAM, "Stop All");

		configParam(SCENE_LENGTH_PARAM, 1.f, 64.f, 4.f, "Scene Length", " bars");
		getParamQuantity(SCENE_LENGTH_PARAM)->snapEnabled = true;
		configSwitch(FOLLOW_ACTION_PARAM, 0.f, FOLLOW_LEN - 1, FOLLOW_NEXT, "Follow Action", {"Next", "Previous", "Repeat", "Stop", "Jump to scene", "Random"});
		configParam(FOLLOW_TARGET_PARAM, 1.f, MAX_SCENES, 1.f, "Follow Target Scene");
		getParamQuantity(FOLLOW_TARGET_PARAM)->snapEnabled = true;
		configParam(RANDOM_RANGE_START_PARAM, 1.f, MAX_SCENES, 1.f, "Random Range Start");
		getParamQuantity(RANDOM_RANGE_START_PARAM)->snapEnabled = true;
		configParam(RANDOM_RANGE_END_PARAM, 1.f, MAX_SCENES, 8.f, "Random Range End");
		getParamQuantity(RANDOM_RANGE_END_PARAM)->snapEnabled = true;
		configParam(SCENE_CV_VALUE_PARAM, 0.f, 10.f, 0.f, "Scene CV Value", " V");

		configParam(SELECTED_TARGET_PARAM, 1.f, TARGETS, 1.f, "Selected Target");
		getParamQuantity(SELECTED_TARGET_PARAM)->snapEnabled = true;
		configSwitch(TARGET_BANK_PARAM, 0.f, 1.f, 0.f, "Target Bank", {"SJ Action 1-8", "Generic Action 1-8"});
		configSwitch(TARGET_ACTION_PARAM, 0.f, ACTION_LEN - 1, ACTION_NONE, "Target Action", {"No Action", "Trigger", "Gate On", "Gate Off"});

		configSwitch(CV_OUT1_MODE_PARAM, 0.f, 3.f, 0.f, "CV Output 1 Mode", {"Scene CV Value", "Active Scene Number", "Selected Scene Number", "Queued Scene Number"});
		configSwitch(CV_OUT2_MODE_PARAM, 0.f, 3.f, 1.f, "CV Output 2 Mode", {"Scene CV Value", "Active Scene Number", "Selected Scene Number", "Queued Scene Number"});

		configInput(CLOCK_INPUT, "Clock Input");
		configInput(RUN_INPUT, "Run Input");
		configInput(RESET_INPUT, "Reset Input");
		configInput(SCENE_SELECT_CV_INPUT, "Scene Select CV Input");
		configInput(QUEUE_LAUNCH_TRIGGER_INPUT, "Queue or Launch Trigger Input");
		configInput(STOP_ALL_TRIGGER_INPUT, "Stop All Trigger Input");

		configOutput(CLOCK_OUTPUT, "Clock Output");
		configOutput(RUN_OUTPUT, "Run Output");
		configOutput(RESET_OUTPUT, "Reset Output");
		configOutput(CV_OUTPUT_1, "CV Output 1");
		configOutput(CV_OUTPUT_2, "CV Output 2");
		for (int i = 0; i < SJ_TARGETS; i++)
			configOutput(SJ_ACTION_OUTPUT_1 + i, string::f("SJ Action Output %d", i + 1));
		for (int i = 0; i < GENERIC_TARGETS; i++)
			configOutput(GENERIC_ACTION_OUTPUT_1 + i, string::f("Generic Action Output %d", i + 1));

		// default scene ranges
		for (int i = 0; i < MAX_SCENES; i++) {
			scenes[i] = SceneData();
			scenes[i].randomRangeEnd = clampi(7, 0, MAX_SCENES - 1);
		}
		onReset();
	}

	int sceneCount() {
		return clampi((int) std::round(params[SCENE_COUNT_PARAM].getValue()), 1, MAX_SCENES);
	}
	int selectedScene() {
		return clampi((int) std::round(params[SELECTED_SCENE_PARAM].getValue()) - 1, 0, sceneCount() - 1);
	}
	int activeScene() {
		return clampi((int) std::round(params[ACTIVE_SCENE_PARAM].getValue()) - 1, 0, sceneCount() - 1);
	}
	int selectedTarget() {
		return clampi((int) std::round(params[SELECTED_TARGET_PARAM].getValue()) - 1, 0, TARGETS - 1);
	}
	int quantizeMode() {
		return clampi((int) std::round(params[QUANTIZE_PARAM].getValue()), 0, QUANT_LEN - 1);
	}

	void setQueuedScene(int sceneOrMinus1) {
		queuedScene = sceneOrMinus1 < 0 ? -1 : clampi(sceneOrMinus1, 0, sceneCount() - 1);
		params[QUEUED_SCENE_PARAM].setValue(queuedScene < 0 ? 0.f : (float)(queuedScene + 1));
	}

	void syncReadouts() {
		params[ACTIVE_SCENE_PARAM].setValue((float)(activeScene() + 1));
		params[QUEUED_SCENE_PARAM].setValue(queuedScene < 0 ? 0.f : (float)(queuedScene + 1));
		int t = selectedTarget();
		params[TARGET_BANK_PARAM].setValue(t < SJ_TARGETS ? 0.f : 1.f);
	}

	void loadSceneEditorFromData() {
		int s = selectedScene();
		const SceneData& sd = scenes[s];
		params[SCENE_LENGTH_PARAM].setValue((float)sd.lengthBars);
		params[FOLLOW_ACTION_PARAM].setValue((float)sd.followAction);
		params[FOLLOW_TARGET_PARAM].setValue((float)(sd.followTarget + 1));
		params[RANDOM_RANGE_START_PARAM].setValue((float)(sd.randomRangeStart + 1));
		params[RANDOM_RANGE_END_PARAM].setValue((float)(sd.randomRangeEnd + 1));
		params[SCENE_CV_VALUE_PARAM].setValue(sd.sceneCvValue);
	}

	void storeSceneEditorToData() {
		int s = selectedScene();
		SceneData& sd = scenes[s];
		sd.lengthBars = clampi((int) std::round(params[SCENE_LENGTH_PARAM].getValue()), 1, 64);
		sd.followAction = clampi((int) std::round(params[FOLLOW_ACTION_PARAM].getValue()), 0, FOLLOW_LEN - 1);
		sd.followTarget = clampi((int) std::round(params[FOLLOW_TARGET_PARAM].getValue()) - 1, 0, sceneCount() - 1);
		sd.randomRangeStart = clampi((int) std::round(params[RANDOM_RANGE_START_PARAM].getValue()) - 1, 0, sceneCount() - 1);
		sd.randomRangeEnd = clampi((int) std::round(params[RANDOM_RANGE_END_PARAM].getValue()) - 1, 0, sceneCount() - 1);
		sd.sceneCvValue = clampf(sanitize(params[SCENE_CV_VALUE_PARAM].getValue()), 0.f, 10.f);
	}

	void loadTargetEditorFromData() {
		int s = selectedScene();
		int t = selectedTarget();
		int a = clampi(scenes[s].targetAction[t], 0, ACTION_LEN - 1);
		params[TARGET_ACTION_PARAM].setValue((float)a);
		lastEditorSceneAction = a;
	}

	void storeTargetEditorToData() {
		int s = selectedScene();
		int t = selectedTarget();
		int a = clampi((int) std::round(params[TARGET_ACTION_PARAM].getValue()), 0, ACTION_LEN - 1);
		scenes[s].targetAction[t] = (uint8_t)a;
		lastEditorSceneAction = a;
	}

	void syncFocusedEditors() {
		int sc = sceneCount();
		params[SELECTED_SCENE_PARAM].setValue((float)(selectedScene() + 1));
		params[ACTIVE_SCENE_PARAM].setValue((float)(activeScene() + 1));
		if (queuedScene >= sc) setQueuedScene(-1);
		params[QUEUED_SCENE_PARAM].setValue(queuedScene < 0 ? 0.f : (float)(queuedScene + 1));

		int s = selectedScene();
		int t = selectedTarget();

		if (lastSelectedScene < 0) {
			// Initial load
			loadSceneEditorFromData();
			loadTargetEditorFromData();
			lastSelectedScene = s;
			lastSelectedTarget = t;
			syncReadouts();
			return;
		}

		if (s != lastSelectedScene) {
			// Store editor values for previous scene before switching.
			// Scene-level fields belong to previous scene.
			SceneData& prev = scenes[lastSelectedScene];
			prev.lengthBars = clampi((int) std::round(params[SCENE_LENGTH_PARAM].getValue()), 1, 64);
			prev.followAction = clampi((int) std::round(params[FOLLOW_ACTION_PARAM].getValue()), 0, FOLLOW_LEN - 1);
			prev.followTarget = clampi((int) std::round(params[FOLLOW_TARGET_PARAM].getValue()) - 1, 0, sc - 1);
			prev.randomRangeStart = clampi((int) std::round(params[RANDOM_RANGE_START_PARAM].getValue()) - 1, 0, sc - 1);
			prev.randomRangeEnd = clampi((int) std::round(params[RANDOM_RANGE_END_PARAM].getValue()) - 1, 0, sc - 1);
			prev.sceneCvValue = clampf(sanitize(params[SCENE_CV_VALUE_PARAM].getValue()), 0.f, 10.f);
			// Store previous target action for previous scene.
			int prevTarget = clampi(lastSelectedTarget, 0, TARGETS - 1);
			prev.targetAction[prevTarget] = (uint8_t)clampi((int) std::round(params[TARGET_ACTION_PARAM].getValue()), 0, ACTION_LEN - 1);

			loadSceneEditorFromData();
			loadTargetEditorFromData();
			lastSelectedScene = s;
			lastSelectedTarget = t;
			syncReadouts();
			return;
		}

		// Same scene: store scene-level edits
		storeSceneEditorToData();

		if (t != lastSelectedTarget) {
			// Store previous target action, then load new target action.
			int prevTarget = clampi(lastSelectedTarget, 0, TARGETS - 1);
			scenes[s].targetAction[prevTarget] = (uint8_t)clampi(lastEditorSceneAction >= 0 ? lastEditorSceneAction : (int)std::round(params[TARGET_ACTION_PARAM].getValue()), 0, ACTION_LEN - 1);
			// Load new target
			loadTargetEditorFromData();
			lastSelectedTarget = t;
		} else {
			int a = clampi((int) std::round(params[TARGET_ACTION_PARAM].getValue()), 0, ACTION_LEN - 1);
			if (a != lastEditorSceneAction) {
				scenes[s].targetAction[t] = (uint8_t)a;
				lastEditorSceneAction = a;
			}
		}

		// Keep readouts in sync (Active/Queued may be edited by user; clamp)
		params[TARGET_BANK_PARAM].setValue(t < SJ_TARGETS ? 0.f : 1.f);
		syncReadouts();
	}

	void applySceneActions(int sceneIndex) {
		sceneIndex = clampi(sceneIndex, 0, sceneCount() - 1);
		const SceneData& sd = scenes[sceneIndex];
		for (int i = 0; i < TARGETS; i++) {
			int action = clampi(sd.targetAction[i], 0, ACTION_LEN - 1);
			switch (action) {
				case ACTION_TRIGGER:
					triggerPulse[i].trigger(std::max(0.001f, clampf(params[TRIGGER_PULSE_LENGTH_PARAM].getValue(), 0.001f, 0.5f)));
					// Trigger is pulse-only; do not latch gate state.
					break;
				case ACTION_GATE_ON:
					gateState[i] = true;
					break;
				case ACTION_GATE_OFF:
					gateState[i] = false;
					break;
				case ACTION_NONE:
				default:
					break;
			}
		}
	}

	void startScene(int index, bool resetCounters) {
		index = clampi(index, 0, sceneCount() - 1);
		params[ACTIVE_SCENE_PARAM].setValue((float)(index + 1));
		prevActiveScene = index;
		if (resetCounters) {
			clockCountInBar = 0;
			barsInScene = 0;
		}
		applySceneActions(index);
	}

	void stopAllActions() {
		for (int i = 0; i < TARGETS; i++) {
			gateState[i] = false;
			triggerPulse[i].reset();
		}
		setQueuedScene(-1);
	}

	void doReset() {
		internalClockPhase = 0.f;
		clockCountInBar = 0;
		barsInScene = 0;
		resetPulse.trigger(0.001f);
		params[ACTIVE_SCENE_PARAM].setValue(1.f);
		prevActiveScene = 0;
		// Keep selected scene as-is; active goes to scene 1.
	}

	int randomSceneInRange(int sceneIndex) {
		const SceneData& sd = scenes[clampi(sceneIndex, 0, MAX_SCENES - 1)];
		int sc = sceneCount();
		int a = clampi(sd.randomRangeStart, 0, sc - 1);
		int b = clampi(sd.randomRangeEnd, 0, sc - 1);
		if (b < a) std::swap(a, b);
		// deterministic-ish enough for runtime, but simple random
		float r = random::uniform();
		int span = b - a + 1;
		int pick = a + clampi((int) std::floor(r * span), 0, span - 1);
		return pick;
	}

	void advanceScene() {
		int sc = sceneCount();
		int cur = activeScene();
		const SceneData& sd = scenes[cur];
		int next = cur;
		switch (sd.followAction) {
			case FOLLOW_NEXT: next = (cur + 1) % sc; break;
			case FOLLOW_PREVIOUS: next = (cur - 1 + sc) % sc; break;
			case FOLLOW_REPEAT: next = cur; break;
			case FOLLOW_STOP:
				running = false;
				params[RUN_PARAM].setValue(0.f);
				return;
			case FOLLOW_JUMP: next = clampi(sd.followTarget, 0, sc - 1); break;
			case FOLLOW_RANDOM: next = randomSceneInRange(cur); break;
			default: next = (cur + 1) % sc; break;
		}
		startScene(next, true);
	}

	bool isQuantizeBoundary(int quant) {
		if (quant == QUANT_IMMEDIATE) return true;
		if (quant == QUANT_1_BEAT) {
			// Assume 4 clocks per bar by default? No clocks-per-bar param in spec. Use bar-based count.
			// With external clock we can't know beats; treat 1 beat as every clock. Internal clock: every quarter-note.
			return true; // handled by caller for internal beat pulses; for clock pulses treat as each clock
		}
		if (quant == QUANT_1_BAR) return clockCountInBar == 0;
		if (quant == QUANT_2_BARS) return (clockCountInBar == 0 && (barsInScene % 2 == 0));
		if (quant == QUANT_4_BARS) return (clockCountInBar == 0 && (barsInScene % 4 == 0));
		return true;
	}

	void maybeLaunchQueued(bool boundary) {
		if (queuedScene < 0) return;
		if (!running) return;
		int q = quantizeMode();
		bool launchNow = (q == QUANT_IMMEDIATE) || boundary;
		if (launchNow) {
			int s = queuedScene;
			setQueuedScene(-1);
			startScene(s, true);
		}
	}

	void process(const ProcessArgs& args) override {
		// Keep editor/data in sync
		syncFocusedEditors();

		// Run/reset logic matching SessionSwitch/SessionMod
		if (inputs[RUN_INPUT].isConnected()) {
			bool wantRun = sanitize(inputs[RUN_INPUT].getVoltage()) >= 1.f;
			params[RUN_PARAM].setValue(wantRun ? 1.f : 0.f);
			running = wantRun;
		} else {
			running = params[RUN_PARAM].getValue() > 0.5f;
		}

		if (resetBtnTrig.process(params[RESET_PARAM].getValue() > 0.5f)) {
			doReset();
		}
		if (resetInTrig.process(sanitize(inputs[RESET_INPUT].getVoltage()))) {
			doReset();
		}

		// Manual Active Scene param change -> reset counters/apply scene (SessionSwitch/SessionMod style)
		{
			int ap = clampi((int) std::round(params[ACTIVE_SCENE_PARAM].getValue()) - 1, 0, sceneCount() - 1);
			if (ap != prevActiveScene) {
				startScene(ap, true);
			}
		}

		// Manual scene change buttons
		if (queueBtnTrig.process(params[QUEUE_SELECTED_SCENE_PARAM].getValue() > 0.5f)) {
			setQueuedScene(selectedScene());
			if (quantizeMode() == QUANT_IMMEDIATE && running) {
				maybeLaunchQueued(true);
			}
		}
		if (launchBtnTrig.process(params[LAUNCH_SELECTED_SCENE_PARAM].getValue() > 0.5f)) {
			startScene(selectedScene(), true);
			setQueuedScene(-1);
		}
		if (cancelQueueBtnTrig.process(params[CANCEL_QUEUED_SCENE_PARAM].getValue() > 0.5f)) {
			setQueuedScene(-1);
		}
		if (stopAllBtnTrig.process(params[STOP_ALL_PARAM].getValue() > 0.5f)) {
			stopAllActions();
		}

		// Optional inputs
		if (stopAllInTrig.process(sanitize(inputs[STOP_ALL_TRIGGER_INPUT].getVoltage()))) {
			stopAllActions();
		}
		if (queueLaunchInTrig.process(sanitize(inputs[QUEUE_LAUNCH_TRIGGER_INPUT].getVoltage()))) {
			setQueuedScene(selectedScene());
			if (quantizeMode() == QUANT_IMMEDIATE && running) {
				maybeLaunchQueued(true);
			}
		}
		// Scene select CV (0-10V maps across scene count). Only updates when mapped scene changes.
		if (inputs[SCENE_SELECT_CV_INPUT].isConnected()) {
			float v = clampf(sanitize(inputs[SCENE_SELECT_CV_INPUT].getVoltage()), 0.f, 10.f);
			int sc = sceneCount();
			int idx = clampi((int) std::floor((v / 10.0001f) * sc), 0, sc - 1);
			if (idx != selectedScene()) {
				params[SELECTED_SCENE_PARAM].setValue((float)(idx + 1));
			}
		}

		// Clock handling
		bool clockTick = false;
		int clocksPerBar = clampi((int) std::round(params[CLOCKS_PER_BAR_PARAM].getValue()), 1, 32);
		if (clocksPerBar < 1) clocksPerBar = 1;

		if (inputs[CLOCK_INPUT].isConnected()) {
			// External clock: each rising edge is a clock tick.
			if (clockInTrig.process(sanitize(inputs[CLOCK_INPUT].getVoltage()))) {
				clockTick = true;
				clockPulse.trigger(0.001f);
			}
		} else {
			// Internal clock: BPM is quarter-note tempo; clocksPerBar defines pulses per bar (4/4 bar).
			if (running) {
				float bpm = clampf(sanitize(params[BPM_PARAM].getValue()), 30.f, 300.f);
				float pulsesPerSecond = (bpm / 60.f) * ((float)clocksPerBar / 4.f);
				internalClockPhase += pulsesPerSecond * args.sampleTime;
				if (internalClockPhase >= 1.f) {
					internalClockPhase -= std::floor(internalClockPhase);
					clockTick = true;
					clockPulse.trigger(0.001f);
				}
			} else {
				internalClockPhase = 0.f;
			}
		}

		bool clockOut = clockPulse.process(args.sampleTime);

		if (clockTick && running) {
			int q = quantizeMode();
			bool boundaryNow = false;
			if (q == QUANT_IMMEDIATE) boundaryNow = true;
			else if (q == QUANT_1_BEAT) {
				int clocksPerBeat = std::max(1, clocksPerBar / 4);
				boundaryNow = (clockCountInBar % clocksPerBeat) == 0;
			}
			else if (q == QUANT_1_BAR) boundaryNow = (clockCountInBar == 0);
			else if (q == QUANT_2_BARS) boundaryNow = (clockCountInBar == 0 && (barsInScene % 2 == 0));
			else if (q == QUANT_4_BARS) boundaryNow = (clockCountInBar == 0 && (barsInScene % 4 == 0));
			maybeLaunchQueued(boundaryNow);

			// advance timing
			clockCountInBar++;
			if (clockCountInBar >= clocksPerBar) {
				clockCountInBar = 0;
				barsInScene++;
				int len = clampi(scenes[activeScene()].lengthBars, 1, 64);
				if (barsInScene >= len) {
					barsInScene = 0;
					advanceScene();
				}
			}
		}

		// Outputs
		outputs[CLOCK_OUTPUT].setVoltage(clockOut ? 10.f : 0.f);
		outputs[RUN_OUTPUT].setVoltage(running ? 10.f : 0.f);
		bool resetGate = resetPulse.process(args.sampleTime);
		outputs[RESET_OUTPUT].setVoltage(resetGate ? 10.f : 0.f);

		// Action outputs
		for (int i = 0; i < TARGETS; i++) {
			bool pulse = triggerPulse[i].process(args.sampleTime);
			bool high = pulse || gateState[i];
			outputs[SJ_ACTION_OUTPUT_1 + i].setVoltage(high ? 10.f : 0.f);
		}

		// CV outputs
		auto cvForMode = [&](int mode) -> float {
			int sc = sceneCount();
			int act = activeScene();
			int sel = selectedScene();
			int q = queuedScene;
			switch (mode) {
				case 0: return clampf(scenes[act].sceneCvValue, 0.f, 10.f);
				case 1: return clampf(((float)(act + 1) / std::max(1, sc)) * 10.f, 0.f, 10.f);
				case 2: return clampf(((float)(sel + 1) / std::max(1, sc)) * 10.f, 0.f, 10.f);
				case 3: return q < 0 ? 0.f : clampf(((float)(q + 1) / std::max(1, sc)) * 10.f, 0.f, 10.f);
				default: return 0.f;
			}
		};
		outputs[CV_OUTPUT_1].setVoltage(cvForMode(clampi((int) std::round(params[CV_OUT1_MODE_PARAM].getValue()), 0, 3)));
		outputs[CV_OUTPUT_2].setVoltage(cvForMode(clampi((int) std::round(params[CV_OUT2_MODE_PARAM].getValue()), 0, 3)));

		lights[RUN_LIGHT].setBrightness(running ? 1.f : 0.f);

		syncReadouts();
	}

	void onReset() override {
		for (int i = 0; i < MAX_SCENES; i++) {
			scenes[i] = SceneData();
			scenes[i].randomRangeEnd = 7;
			scenes[i].clamp(8);
		}
		for (int i = 0; i < TARGETS; i++) {
			gateState[i] = false;
			triggerPulse[i].reset();
		}
		running = false;
		internalClockPhase = 0.f;
		clockCountInBar = 0;
		barsInScene = 0;
		prevActiveScene = 0;
		queuedScene = -1;
		clockPulse.reset();
		resetPulse.reset();
		clockInTrig.reset();
		runInTrig.reset();
		resetInTrig.reset();
		resetBtnTrig.reset();
		queueBtnTrig.reset();
		launchBtnTrig.reset();
		cancelQueueBtnTrig.reset();
		stopAllBtnTrig.reset();
		sceneSelectCvTrig.reset();
		queueLaunchInTrig.reset();
		stopAllInTrig.reset();
		lastSelectedScene = -1;
		lastSelectedTarget = -1;
		lastEditorSceneAction = -1;
		params[ACTIVE_SCENE_PARAM].setValue(1.f);
		params[QUEUED_SCENE_PARAM].setValue(0.f);
		params[SELECTED_SCENE_PARAM].setValue(1.f);
		params[SCENE_COUNT_PARAM].setValue(8.f);
		params[RUN_PARAM].setValue(0.f);
		loadSceneEditorFromData();
		loadTargetEditorFromData();
		syncReadouts();
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "running", json_boolean(running));
		json_object_set_new(rootJ, "selectedScene", json_integer(selectedScene()));
		json_object_set_new(rootJ, "activeScene", json_integer(activeScene()));
		json_object_set_new(rootJ, "queuedScene", json_integer(queuedScene));
		json_t* scenesJ = json_array();
		for (int i = 0; i < MAX_SCENES; i++) {
			json_t* sJ = json_object();
			json_object_set_new(sJ, "lengthBars", json_integer(scenes[i].lengthBars));
			json_object_set_new(sJ, "followAction", json_integer(scenes[i].followAction));
			json_object_set_new(sJ, "followTarget", json_integer(scenes[i].followTarget));
			json_object_set_new(sJ, "randomRangeStart", json_integer(scenes[i].randomRangeStart));
			json_object_set_new(sJ, "randomRangeEnd", json_integer(scenes[i].randomRangeEnd));
			json_object_set_new(sJ, "sceneCvValue", json_real(scenes[i].sceneCvValue));
			json_t* arr = json_array();
			for (int t = 0; t < TARGETS; t++) json_array_append_new(arr, json_integer(scenes[i].targetAction[t]));
			json_object_set_new(sJ, "targetActions", arr);
			json_array_append_new(scenesJ, sJ);
		}
		json_object_set_new(rootJ, "scenes", scenesJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ) return;
		json_t* scenesJ = json_object_get(rootJ, "scenes");
		if (json_is_array(scenesJ)) {
			size_t n = std::min((size_t)MAX_SCENES, json_array_size(scenesJ));
			for (size_t i = 0; i < n; i++) {
				json_t* sJ = json_array_get(scenesJ, i);
				if (!json_is_object(sJ)) continue;
				SceneData& sd = scenes[i];
				auto ji = [&](const char* k, int def) {
					json_t* v = json_object_get(sJ, k);
					return json_is_integer(v) ? (int)json_integer_value(v) : def;
				};
				auto jr = [&](const char* k, float def) {
					json_t* v = json_object_get(sJ, k);
					return json_is_number(v) ? (float)json_number_value(v) : def;
				};
				sd.lengthBars = ji("lengthBars", sd.lengthBars);
				sd.followAction = ji("followAction", sd.followAction);
				sd.followTarget = ji("followTarget", sd.followTarget);
				sd.randomRangeStart = ji("randomRangeStart", sd.randomRangeStart);
				sd.randomRangeEnd = ji("randomRangeEnd", sd.randomRangeEnd);
				sd.sceneCvValue = jr("sceneCvValue", sd.sceneCvValue);
				json_t* arr = json_object_get(sJ, "targetActions");
				if (json_is_array(arr)) {
					size_t m = std::min((size_t)TARGETS, json_array_size(arr));
					for (size_t t = 0; t < m; t++) {
						json_t* v = json_array_get(arr, t);
						if (json_is_integer(v)) sd.targetAction[t] = (uint8_t)clampi((int)json_integer_value(v), 0, ACTION_LEN - 1);
					}
				}
				sd.clamp(MAX_SCENES);
			}
		}
		// runtime/state
		json_t* rs = json_object_get(rootJ, "running");
		running = json_is_boolean(rs) ? json_boolean_value(rs) : (params[RUN_PARAM].getValue() > 0.5f);
		params[RUN_PARAM].setValue(running ? 1.f : 0.f);
		json_t* sel = json_object_get(rootJ, "selectedScene");
		if (json_is_integer(sel)) params[SELECTED_SCENE_PARAM].setValue((float)(clampi((int)json_integer_value(sel), 0, sceneCount() - 1) + 1));
		json_t* act = json_object_get(rootJ, "activeScene");
		if (json_is_integer(act)) params[ACTIVE_SCENE_PARAM].setValue((float)(clampi((int)json_integer_value(act), 0, sceneCount() - 1) + 1));
		json_t* q = json_object_get(rootJ, "queuedScene");
		if (json_is_integer(q)) queuedScene = (int)json_integer_value(q);
		if (queuedScene >= sceneCount()) queuedScene = -1;
		if (queuedScene < -1) queuedScene = -1;
		// reset transient state
		for (int i = 0; i < TARGETS; i++) { gateState[i] = false; triggerPulse[i].reset(); }
		internalClockPhase = 0.f;
		clockCountInBar = 0;
		barsInScene = 0;
		clockPulse.reset();
		resetPulse.reset();
		lastSelectedScene = -1;
		lastSelectedTarget = -1;
		lastEditorSceneAction = -1;
		// reload editors
		loadSceneEditorFromData();
		loadTargetEditorFromData();
		syncReadouts();
	}
};

struct SessionSeqWidget : ModuleWidget {
	SessionSeqWidget(SessionSeq* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SessionSeq.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		float x1 = 45.f, x2 = 120.f, x3 = 195.f, x4 = 270.f, x5 = 345.f, x6 = 420.f, x7 = 495.f, x8 = 570.f;
		// 1) Transport / Global
		addParam(createParamCentered<CKSS>(Vec(x1, 55.f), module, SessionSeq::CLOCK_SOURCE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x2, 55.f), module, SessionSeq::BPM_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(165.f, 55.f), module, SessionSeq::CLOCKS_PER_BAR_PARAM));
		addParam(createParamCentered<CKSS>(Vec(225.f, 55.f), module, SessionSeq::RUN_PARAM));
		addChild(createLightCentered<MediumLight<RedLight>>(Vec(225.f, 78.f), module, SessionSeq::RUN_LIGHT));
		addParam(createParamCentered<VCVButton>(Vec(285.f, 55.f), module, SessionSeq::RESET_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(355.f, 55.f), module, SessionSeq::QUANTIZE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(425.f, 55.f), module, SessionSeq::TRIGGER_PULSE_LENGTH_PARAM));

		addInput(createInputCentered<PJ301MPort>(Vec(x1, 105.f), module, SessionSeq::CLOCK_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(x2, 105.f), module, SessionSeq::RUN_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(x3, 105.f), module, SessionSeq::RESET_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(x4, 105.f), module, SessionSeq::CLOCK_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(x5, 105.f), module, SessionSeq::RUN_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(x6, 105.f), module, SessionSeq::RESET_OUTPUT));

		// 2) Scene control
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x1, 155.f), module, SessionSeq::SCENE_COUNT_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x2, 155.f), module, SessionSeq::SELECTED_SCENE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x3, 155.f), module, SessionSeq::ACTIVE_SCENE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x4, 155.f), module, SessionSeq::QUEUED_SCENE_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x5, 155.f), module, SessionSeq::QUEUE_SELECTED_SCENE_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x6, 155.f), module, SessionSeq::LAUNCH_SELECTED_SCENE_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x7, 155.f), module, SessionSeq::CANCEL_QUEUED_SCENE_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(x8, 155.f), module, SessionSeq::STOP_ALL_PARAM));

		// 3) Scene settings editor
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x1, 205.f), module, SessionSeq::SCENE_LENGTH_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x2, 205.f), module, SessionSeq::FOLLOW_ACTION_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x3, 205.f), module, SessionSeq::FOLLOW_TARGET_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x4, 205.f), module, SessionSeq::RANDOM_RANGE_START_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x5, 205.f), module, SessionSeq::RANDOM_RANGE_END_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(x6, 205.f), module, SessionSeq::SCENE_CV_VALUE_PARAM));

		// 4) Target action editor
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x1, 255.f), module, SessionSeq::SELECTED_TARGET_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x2, 255.f), module, SessionSeq::TARGET_BANK_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x3, 255.f), module, SessionSeq::TARGET_ACTION_PARAM));

		// 5) CV output settings
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x5, 255.f), module, SessionSeq::CV_OUT1_MODE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(x6, 255.f), module, SessionSeq::CV_OUT2_MODE_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(x7, 255.f), module, SessionSeq::CV_OUTPUT_1));
		addOutput(createOutputCentered<PJ301MPort>(Vec(x8, 255.f), module, SessionSeq::CV_OUTPUT_2));

		// 6) Fixed action output jacks
		for (int i = 0; i < 8; i++) {
			float x = 45.f + i * 70.f;
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 300.f), module, SessionSeq::SJ_ACTION_OUTPUT_1 + i));
		}
		for (int i = 0; i < 8; i++) {
			float x = 45.f + i * 70.f;
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 340.f), module, SessionSeq::GENERIC_ACTION_OUTPUT_1 + i));
		}

		// 7) Optional performance inputs (end of tab order)
		addInput(createInputCentered<PJ301MPort>(Vec(600.f, 300.f), module, SessionSeq::SCENE_SELECT_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(600.f, 340.f), module, SessionSeq::QUEUE_LAUNCH_TRIGGER_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(645.f, 340.f), module, SessionSeq::STOP_ALL_TRIGGER_INPUT));
	}
};

} // namespace

Model* modelSessionSeq = createModel<SessionSeq, SessionSeqWidget>("SessionSeq");

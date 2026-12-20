# SessionSeq

This is SessionSeq, a plugin module for VCV Rack. It takes the concept of follow actions and scenes found in Session Switch and Session Mod, and it uses them to control the playing of sample sources or other sequencers. It pairs well with Sample Jockey. SessionSeq does not play audio itself — it sends triggers, gates, CV, clock, and run/reset signals to control other modules.

It can be used to, for example, play a group of loops you have in a sampler in sequence. If you have, for example, two bass lines, two drum lines, and two melody lines, you can use SessionSeq's scenes, queued launches, and follow actions to play these samples in different and interesting combinations.

It is completely compatible with RackAccess and should be 100% usable by blind users using screen readers. It was vibe-coded with AI, OpenCode specifically. I am not a software developer and I do not claim to be one. If you are a user, feel free to enjoy this plugin and report any bugs or errors that you encounter. If you are a developer and feel that you can make a meaningful contribution to this plugin or any other plugins in this project, please feel free to submit your contributions for review.

## What SessionSeq does

- Launches scene-based control actions (triggers, gates, CV).
- Uses a focused editor (no 2D clip grid): select a scene, select a target, set the action.
- Supports queued launches, quantized launch, follow actions, scene length, and stop-all.
- Provides fixed output banks:
  - 8 SJ Action Outputs
  - 8 Generic Action Outputs
  - 2 CV Outputs
  - Clock / Run / Reset outputs (and Clock / Run / Reset inputs)

## Build/spec documents

- `docs/SessionSeq_Design_Spec.md`
- `docs/SessionSeq_Control_Spec.md`
- `docs/SessionSeq_Implementation_Plan.md`
- `docs/SessionSeq_Acceptance_Checklist.md`

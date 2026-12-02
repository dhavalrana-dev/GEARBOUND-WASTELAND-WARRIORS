---
inclusion: always
---

# Repository structure

| Path | Contents |
|---|---|
| `shared/` | Source of truth: `configs/`, `gears/`, `enemies/`, `heroes/`, `waves/` (one mission per route node), `missions/campaign_route.json`, `economy/`, `events/`, `monetization/`, `art/asset_manifest.json`, `schemas/`, `test-fixtures/` |
| `unreal/Source/` (planned) | Unreal C++ modules; deterministic simulation core and Unreal presentation/client, split after the project is created |
| `unity/Assets/Game/Core` | Legacy C# simulation/reference: gear network, output clocks, combat, battle session, shop, wave director, shared loaders |
| `unity/Assets/Game/Economy` | Legacy wallet ledger and ad policy reference |
| `unity/Assets/Game/Workshop` | Legacy workshop-controller rules reference |
| `unity/Assets/Tests/EditMode` | Legacy NUnit tests and fixture replays; not Unreal validation |
| `flutter/lib/mechanical`, `combat`, `core`, `economy` | Current playable-prototype rules and Dart mirror of shared rules |
| `flutter/lib/data` | Shared JSON loaders; runtime asset bundle |
| `flutter/lib/features` | `campaign/` hub and `workshop/` screen, controller, checkpoints |
| `flutter/lib/game` | Flame rendering and input |
| `flutter/lib/progression`, `services` | Campaign progress, rewards, saves; ad policy and mock provider |
| `flutter/assets/shared` | Synced copy of runtime shared JSON (never edit by hand) |
| `flutter/tool` | Pure-Dart tools, e.g. the workshop fixture generator |
| `tools/` | Validator, Python reference rules, asset sync, legacy C# combat trace generator, phase progress check |
| `docs/` | Design, roadmap, backlog, status, parity, art direction (v3 plus its specifications: style bible, materials, characters, rigging, animation, environment, rendering, performance budget, inventory, prompts, validation) |
| `.kiro/specs/gearbound-production` | Requirements, design and the phase checklist |

## Conventions
- Gameplay IDs are stable dotted strings (`unit.rivetguard`, `boss.scrapmaw`); never renumber backlog IDs (GB-xxx).
- A change to shared data is followed by the asset sync, the validator and the fixture checks.
- Unreal is the target runtime. Preserve the Flutter prototype and legacy Unity code as migration references until an Unreal slice replays the shared fixtures.
- During the port, implement shared rules in Unreal C++ and replay the same fixtures; don't claim target parity from Unity/Flutter results alone.
- After finishing a task: tick it in `tasks.md`, update the progress table, add evidence to `docs/DEVELOPMENT_STATUS.md` and the backlog row.

# Design Document

## Overview

GEARBOUND keeps one rules contract described by shared JSON. **Unreal Engine 5.8 is now the target runtime**; the owner is installing it on D:. The existing Unity C# core and Flutter/Flame client remain migration references until Unreal C++ replays the shared fixtures. This document summarizes the design; the detail lives in the linked docs and `docs/ENGINE_MIGRATION_UNREAL.md`.

## Architecture

```
shared/ (versioned JSON: rules, content, fixtures)
       │                         │
       ▼                         ▼
Unreal C++ (planned)       Flutter/Dart (existing prototype)
deterministic core         workshop, campaign, presentation
       ▲                         ▲
       └── Python reference + shared fixtures ──┘

unity/ (legacy C# parity runner; migration reference only)
```

- **Simulation:** 30 Hz fixed ticks, stable IDs, `xorshift32-v1` randomness. See `docs/MECHANICAL_ENGINE.md` and `docs/COMBAT_ENGINE.md`.
- **Gear network:** a 5×5 board with reciprocal orthogonal ports, one core per component, alternating rotation parity, jams on odd loops and conflicts on multiple cores, and boosters capped by config.
- **Outputs:** fixed clocks spawn infantry (4 per lane) or fire turret projectiles (24 live), and hold one pending output when capped.
- **Battle session:** waves from the wave director, intermissions with rewards and a rebuild, hero lane commands and the SP special, plus the existing boss wind-up and cleave. A separate Boss Hunt and phase scheduler are planned only after the validated vertical slice.
- **Workshop:** a seeded shop (`mixSeed32` seed), mission-scoped battle scrap in a ledger wallet, and placement, drag, merge, sell and undo. See `docs/FLUTTER_ARCHITECTURE.md`.
- **Economy and saves:** an idempotent ledger with separated currencies, current save v6 with migration, two-slot recovery and a clock-rollback guard. Hero ownership, fragments and typed inventory are proposed future schema additions. See `docs/REWARD_TRANSACTION_SYSTEM.md` and `docs/SAVE_MIGRATION.md`.
- **Monetization:** a shared ad policy and a mock provider only. See `docs/MONETIZATION_STRATEGY.md`.

## Components and Interfaces

| Component | Unreal target | Flutter prototype | Legacy Unity reference | Shared proof |
|---|---|---|---|---|
| RNG and seeds | Pending C++ port | `seeded_random.dart` | `SeededRandom`, `MixSeed32` | `random_vectors.json`, `workshop_cases.json` |
| Gear network | Pending C++ port | `gear_network.dart` | `GearNetwork.cs` | `network_cases.json` |
| Shop | Pending C++ port | `shared_rules.dart` | `GearShop.cs` | `shop_cases.json` |
| Waves | Pending C++ port | `scheduleWave` / `buildWave` | `WaveDirector.cs` | `mission_001_spawns.json` |
| Combat | Pending C++ port | `combat/` | `CombatSimulation.cs`, `BattleSession.cs` | `combat_traces.json` |
| Workshop | Pending C++ port | `workshop_controller.dart` | `WorkshopController.cs` | `workshop_cases.json` |
| Wallet | Pending Unreal service | `wallet.dart` | `Wallet.cs` | `reward_transaction_cases.json` |
| Ad policy | Pending Unreal service | `ad_policy.dart` | `AdPolicy.cs` | `ad_policy_cases.json` |
| Boss Hunt scheduler (planned) | Unreal C++ after vertical slice | `combat/` | Legacy core reference | boss encounter and trace fixtures |
| Hero progression (planned) | Unreal service after vertical slice | `progression/economy` | Legacy economy reference | hero, inventory and effective-stat fixtures |

The full legacy parity matrix is in `docs/CROSS_ENGINE_PARITY.md`; Unreal parity is not yet implemented.

## Data Models

The schemas live in `shared/schemas/`. The main documents are `gear_rules.json`, `starter_gears.json`, `enemies.json`, `heroes.json`, the `waves/*.json` missions, `campaign_route.json`, `shop.json`, `currencies.json`, `ad_policy.json`, `progression_rewards.json` and `art/asset_manifest.json`. Proposed feature contracts are summarized in `docs/HERO_COLLECTION_AND_PROGRESSION.md` and `docs/BOSS_HUNT_MODE.md`; they are not implemented schemas.

## Error Handling

- The loaders reject an unknown `schemaVersion` and duplicate IDs.
- The ledger rejects invalid, unverified-premium, insufficient and overflowing transactions, and returns duplicates without applying them.
- A corrupt save falls back to the second slot.
- A checkpoint that no longer fits the data is discarded.

## Testing Strategy

- Unreal C++ and Flutter/Dart must replay the same fixtures for target parity; legacy C# tests are a migration cross-check only.
- Shared fixtures: Python-generated (`reference_rules.py`), legacy C#-generated combat traces and Dart-generated workshop cases. Add an Unreal runner and verify it against the Python/Dart outputs before claiming target parity.
- Flutter widget tests for screens, layouts and lifecycle; headless balance probes become guard tests.
- Device: `integration_test/baseline_device_test.dart` replays the fixtures on Android (emulator, debug and AOT) and checks the app opens on the route. Not yet done: a physical phone and performance measurements; never claim either without evidence.

## Visual Direction

The official identity is **Tactile Industrial Comic 2.5D**: `docs/ART_DIRECTION.md` v3 holds the decisions, gates (ART-01 to ART-06, plus the ART-B visual benchmark) and the 19-step execution order. It maps every topic to a specification: `VISUAL_STYLE_BIBLE`, `MATERIAL_LIBRARY`, `CHARACTER_DESIGN`, `CHARACTER_RIGGING_GUIDE`, `ANIMATION_SPECIFICATION`, `ENVIRONMENT_PRODUCTION`, `UI_UX_SPECIFICATION`, `RENDERING_ARCHITECTURE`, `VISUAL_PERFORMANCE_BUDGET`, `ASSET_GENERATION_PROMPTS`, `ASSET_VALIDATION_GUIDE` and `ASSET_INVENTORY`.

Rendering shares metadata and images between the engines, not internals (`RENDERING_ARCHITECTURE.md`). `shared/art/asset_manifest.json` (337 records; one working concept, nothing approved) tracks every vertical-slice asset through its approval gates.

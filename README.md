# GEARBOUND: Wasteland Warriors

**Build the machine. Command the battle.**

An original mobile mechanical strategy and action game. Players wire a compact gear network to power soldiers, defenses, and battlefield support, then steer Rivet through short lane-based encounters.

## Project status

Early Flutter/Flame prototype with placeholder graphics. **Target-engine decision (2026-12-02): Unreal Engine 5.8.** UE 5.8.4 is installed at `D:\Epic Games\UE_5.8`; the `unreal/` editor target builds and its `Gearbound.Core.*` automation tests pass (2026-12-02). No Unreal Android build or playable client exists yet. See [the Unreal migration decision](docs/ENGINE_MIGRATION_UNREAL.md).

- **Shared rules and current prototype:** versioned JSON defines tunable rules; cross-engine fixtures and combat traces currently prove the legacy Unity C# core and Flutter/Dart prototype agree. Unreal C++ parity is not implemented yet.
- **Flutter/Flame client:** a 12-node campaign route loading shared mission data, the workshop (shop, drag and drop, merge, undo), stars, daily contracts, a weekly offline event, streaks, chests and boosters, pause and checkpoints.
- **Visual direction:** Tactile Industrial Comic 2.5D ([art direction v3](docs/ART_DIRECTION.md)), proposed and awaiting owner approval; a working reference board is in `assets-source/style-bible/`.
- **Not yet:** an Unreal project or Unreal build, ART-B acceptance in Unreal, production art, a playable Unreal client, multi-wave tuning for nodes 2–12, and any ad or purchase SDK. The Flutter prototype and Xiaomi captures are migration/review references; they do not verify Unreal behavior or performance. See the [phase checklist](.kiro/specs/gearbound-production/tasks.md), [development status](docs/DEVELOPMENT_STATUS.md), [phase roadmap](docs/PHASE_ROADMAP.md), and [backlog](docs/TASK_BACKLOG.md).

## Structure

- `shared/`: schemas, balancing configuration, and cross-engine fixtures.
- `unity/`: legacy Unity 6.3 C# simulation and tests; migration reference only.
- `flutter/`: existing Flutter/Flame prototype, workshop and Dart simulation implementation.
- `unreal/`: planned Unreal Engine 5.8 project location; not created until the editor installation is ready.
- `docs/`: design, technical decisions, reference analysis, risks, and production tracking.
- `assets-source/`: original source art (the inventory is `docs/ASSET_INVENTORY.md` and `shared/art/asset_manifest.json`).
- `.kiro/`: Kiro steering files and the production spec (`requirements.md`, `design.md`, phase-wise `tasks.md`).

## First prototype rules

The 5x5 board uses orthogonal, reciprocal gear ports. A single core powers a component. A component with multiple cores or an odd rotational loop becomes safely inactive. Boosters add at most 30% total speed. The simulation runs at 30 fixed ticks per second.

## Unreal migration status

The target is Unreal Engine 5.8. The Epic Launcher screenshot shows installation in progress on D:, but the completed installation, Android toolchain, `.uproject`, and first Unreal build have not been verified. Existing shared JSON and fixtures remain the gameplay contract. Unity C# remains available as a legacy comparison implementation while deterministic rules are ported to Unreal C++.

## Flutter checks

From `flutter/`, run `flutter pub get`, `flutter analyze`, and `flutter test`. Flame 1.38.2 is the resolved renderer dependency. Shared-data checks are listed in `AGENTS.md`.

To review the game on a Windows PC, turn on Windows Developer Mode and run `flutter run -d windows` from `flutter/` (debug build only). Android builds use the Android Studio SDK (`flutter build apk --debug`, or `flutter run` with the Pixel 10 Pro XL emulator running); see `docs/TOOLCHAIN_REPORT.md`.

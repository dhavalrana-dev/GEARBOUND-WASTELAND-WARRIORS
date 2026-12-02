---
inclusion: always
---

# Tech stack and commands

## Engines
- **Unreal Engine 5.8** is the target runtime, installed at `D:\Epic Games\UE_5.8` (5.8.4); the `unreal/Gearbound.uproject` editor target builds there. Android packaging from Unreal is not verified yet. Implement the target simulation in Unreal C++ with a presentation-free deterministic core. Unity 6.3 C# remains legacy migration/reference code, not the target runtime.
- **Flutter 3.47.7 / Dart 3.13.5 with Flame 1.38.2** is the playable client today. Toolchain at `E:\flutter\bin`.
- Shared, versioned JSON in `shared/` remains authoritative. Python is the independent reference; existing C# and Dart runners are useful migration checks. Add and verify Unreal C++ fixture replay before claiming Unreal parity.

## Determinism contract
- 30 fixed integer ticks per second; stable IDs; ties broken by ID; explicit event order.
- Randomness only through `xorshift32-v1` (`SeededRandom`); derive seeds from small integers with `mixSeed32`.
- Combat traces hash every tick with FNV-1a; a checkpoint every 30 ticks locates divergence.
- The future Unreal core must preserve this contract without tying simulation decisions to UObject timing, rendering or frame rate.

## Commands
- Flutter (from `flutter/`): `flutter pub get`, `flutter analyze`, `flutter test`.
- Review build on Windows: `flutter run -d windows` (needs Windows Developer Mode; debug only).
- Unreal Automation/build commands are pending creation of `unreal/*.uproject` and verification of the owner's D: installation. Do not report Unity builds as target-engine verification.
- Shared data checks:
  - `python -I tools/data-validation/validate_shared.py`
  - `python -I tools/simulation/reference_rules.py --check`
  - `python -I tools/build/sync_flutter_shared.py --check` (run without `--check` after any shared edit)
  - `tools/simulation/generate_combat_traces.ps1 -Check`
  - from `flutter/`: `dart run tool/workshop_cases.dart --check`
  - from `flutter/`: `dart run tool/baseline_check.dart`; for AOT, `dart compile exe tool/baseline_check.dart -o build/baseline_check.exe` and run it
  - The validator also enforces every `shared/schemas/*.json` against its data file; a new data file needs a schema entry in `SCHEMA_FOR`
  - `python -I tools/build/phase_progress.py --check` (this checklist's progress table)

## Constraints
- Add packages only when justified and compatible with the installed SDKs.
- `.gitattributes` pins JSON, Dart, C#, C++, Python and Markdown to LF; byte-for-byte checks depend on it.
- Never regenerate a fixture to hide a behavior change; intentional changes are reviewed and recorded.
- Android SDK: the owner's Android Studio SDK at `F:\Android\Sdk` (licenses accepted by the owner; never accept licenses for them). Emulator: Pixel 10 Pro XL AVD (`flutter emulators --launch Pixel_10_Pro_XL`).
- Device baseline: `dart run tool/baseline_check.dart --write-device-fixtures`, then `flutter test integration_test/baseline_device_test.dart -d emulator-5554`, and for AOT `flutter drive --profile --driver test_driver/integration_test.dart --target integration_test/baseline_device_test.dart -d emulator-5554`.
- `android/gradle.properties` keeps `kotlin.incremental=false` (the pub cache on C: and the project on F: break Kotlin's incremental caches).
- Commits use the repo-local primary email; stage by path; never stage `Reference APK/`.

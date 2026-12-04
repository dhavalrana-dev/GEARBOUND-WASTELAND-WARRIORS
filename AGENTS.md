# Gearbound contributor guide

## Project direction
- Working title: **GEARBOUND: Wasteland Warriors**. Build an original game; references inform broad mechanics and presentation only.
- Unreal Engine 5.8 is the target runtime (the owner is installing it on D:). Do not treat Unity as the target. Shared, versioned JSON remains authoritative for tunable rules; keep simulation code engine-independent where practical. The existing Unity C# and Flutter implementations are migration references until Unreal parity is verified.
- The game is **portrait only** on every device (owner decision, 2026-12-03): no landscape layouts, and Android ships with a locked portrait orientation. Wider screens such as desktop windows show the portrait column centred.
- Ship a validated vertical slice before widening content. Record real implementation and verification status in `docs/DEVELOPMENT_STATUS.md`.
- Track phase progress in `.kiro/specs/gearbound-production/tasks.md` (Kiro spec: `requirements.md`, `design.md`, `tasks.md`; steering in `.kiro/steering/`). Tick a box only when its evidence is recorded, then refresh the table with `python -I tools/build/phase_progress.py`.

## Repository rules
- Keep source art under `assets-source/`; runtime exports under each engine's asset folder.
- Visual identity is Tactile Industrial Comic 2.5D (`docs/ART_DIRECTION.md` v3). Follow its execution order: no full-scale art production before the visual benchmark (ART-B) is approved in Unreal, and no asset is production-ready until it reaches `approved` in `shared/art/asset_manifest.json` after visual, technical and Unreal validation.
- Never use proprietary reference assets. Offline campaign play must never require a network connection.
- Use stable IDs, seeded randomness, fixed integer ticks (30 Hz), and explicit event order for gameplay.
- Never mark unexecuted builds, tests, or device profiles as passed. Do not claim performance targets without measurements.
- Add plugins/packages only when justified and compatible with the installed Unreal/Flutter SDKs.

## Initial simulation contract
- Board is 5x5; connections are orthogonal and require reciprocal ports.
- A single power core drives a connected component. A component touching multiple cores or containing an odd-parity gear loop is conflicted and inactive.
- A gear's rotation alternates across each physical mesh edge. Gameplay uses graph rules, not rigid-body physics.
- Booster modifiers are additive, capped by shared config. Output clocks are fixed-tick and unit caps are explicit.

## Monetization and rewards policy (revised 2026-11-27)
- Approved: optional rewarded ads, interstitial ads at natural transitions, and fixed-content in-app purchases (premium Alloy, No Ads, bundles, cosmetics). See `docs/MONETIZATION_STRATEGY.md`.
- Forbidden: paid random rewards (loot boxes), ads during combat, gear placement, tutorials or purchases, ads at app startup, misleading purchase or reward screens, and difficulty spikes designed to push spending.
- Interstitial rules live in `shared/monetization/ad_policy.json` and must pass `shared/test-fixtures/ad_policy_cases.json`. The first three missions are ad-free, and a failed or missing ad never blocks progress.
- The normal reward is always granted without watching an ad. Ad rewards add to it and are paid exactly once, through the wallet ledger.
- Every balance change goes through the wallet ledger with an idempotency key. The Flutter implementation is `flutter/lib/economy/wallet.dart`; the Unreal C++ port is `unreal/Source/GearboundCore` (`Wallet`, `CampaignSave`, `Progression`), checked against the shared fixtures. UI code never mutates balances. The Unity ledger is legacy migration reference only.
- Premium currency (`alloy`) and entitlements are granted only from verified purchases or server-verified rewards. Never mark mock ad or purchase providers as live, and never commit ad unit IDs, store keys or backend secrets.
- Monetization never changes deterministic combat. Combat boosters enter the simulation only as explicit, validated mission-start commands.

## Working commands
- Unreal Engine 5.8.4 is installed at `D:\Epic Games\UE_5.8` (verified 2026-12-02). Per-user Unreal data (`%LOCALAPPDATA%\UnrealEngine`, `%LOCALAPPDATA%\UnrealBuildTool`, `%APPDATA%\Unreal Engine`) are junctions to `D:\AppData-Moved\`; keep new Unreal caches off C:.
- Unreal editor build (from the repo root): `& "D:\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" GearboundEditor Win64 Development "-Project=$PWD\unreal\Gearbound.uproject" -WaitMutex`.
- Unreal automation tests (headless): `& "D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\unreal\Gearbound.uproject" '-ExecCmds=Automation RunTests Gearbound.Core;Quit' -TestExit="Automation Test Queue Empty" -unattended -nullrhi -nosplash -nopause -nosound "-abslog=$PWD\unreal\Saved\Logs\AutomationRun.log"`, then read the `Test Completed` lines in that log. `RunTests Gearbound` also runs the `Gearbound.Client.*` tests (the shared mission replay, claims and Vanguard through the client class, and the HUD layout and touch-size check). When restoring a source file after a mutation check, make sure its modification time changes (`Copy-Item` keeps the old one), or UnrealBuildTool keeps the stale binary. Standalone core parity without the editor: `powershell -File unreal/Tools/CoreParity/run_core_parity.ps1`.
- Unreal Android development package (verified 2026-12-02 on the Xiaomi 14): for that process set `ANDROID_HOME=F:\Android\Sdk`, `NDKROOT=F:\Android\Sdk\ndk\28.2.13676358` and `JAVA_HOME` to a JDK 17 or 21 (Gradle 8.13 rejects JDK 25), then run `& "D:\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$PWD\unreal\Gearbound.uproject" -noP4 -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -package -pak -archive "-archivedirectory=$PWD\unreal\Saved\Packages" -unattended`.
- Flutter/Dart toolchain is expected at `E:\flutter\bin`; record command failures instead of inferring SDK compatibility.
- Unreal runtime data: run `python -I tools/build/sync_unreal_runtime.py` (needs ffmpeg) before building or packaging, and use `--check` to verify it. Regenerate the card material with `UnrealEditor-Cmd ... -run=pythonscript -script=unreal/Tools/ArtBenchmark/create_card_material.py` (see the script header).
- Shared data checks: `python -I tools/data-validation/validate_shared.py`, `python -I tools/simulation/reference_rules.py --check`, `python -I tools/build/sync_flutter_shared.py --check`, `tools/simulation/generate_combat_traces.ps1 -Check`, `python -I tools/build/phase_progress.py --check`, and from `flutter/`: `dart run tool/workshop_cases.dart --check`, `dart run tool/progression_cases.dart --check`, `dart run tool/projection_cases.dart --check`, `dart run tool/ui_tokens.dart --check`, `dart run tool/mission_replay_cases.dart --check`, `dart run tool/route_pressure.dart --check` and `dart run tool/baseline_check.dart` (also compile it with `dart compile exe` to check AOT).
- `.gitattributes` pins JSON, Dart, C#, C++, Python and Markdown to LF; byte-for-byte fixture checks depend on it.

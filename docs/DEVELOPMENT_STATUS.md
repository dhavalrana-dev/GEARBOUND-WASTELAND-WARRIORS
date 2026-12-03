# Development status

Updated: 2026-12-03 (Asia/Calcutta)

### 2026-12-02 session 123 (standalone JDK 21 Android package)
- Installed Eclipse Temurin JDK 21.0.13.1+2 at `D:\Java\jdk-21` from the official Adoptium API. Verified the downloaded ZIP against its published SHA-256; `java -version` reports 21.0.13.1. JDK selection was process-local (`JAVA_HOME` and `PATH`); machine-wide Java settings were not changed.
- Re-ran Unreal 5.8.4 `BuildCookRun` for Android ASTC Development with NDK r28c. UBT confirmed the editor and ARM64 targets were up to date; the full cook completed 585 packages and 6,318 shader jobs. Gradle 8.13 assembled the debug APK successfully (79 tasks, 1m21s); package and archive completed; AutomationTool exited 0 after 847.86s.
- Artifacts: `unreal/Saved/Packages/Android_ASTC/Gearbound-arm64.apk` (116,615,802 bytes, SHA-256 `3F78FE042465BA9C5045BF3EDFBD6A7E343F27DA5FAC2366F0E4978B1635FEDD`) and `main.1.com.YourCompany.Gearbound.obb` (67,471,620 bytes). This confirms Android packaging; it does not add a Gearbound map or provide new device performance measurements. The earlier Xiaomi 14 launch evidence is recorded in session 121b. 6.10 (GB-085) is complete.

### 2026-12-02 session 122 (Android package attempt after enabling target platform)
- With Unreal's Android target-platform component available, `RunUAT BuildCookRun -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -package -pak -archive` compiled all 25 arm64 actions and linked `Gearbound-arm64.so`; the Android cook completed (585 packages). Packaging then failed in Gradle 8.13 before producing an APK: `Unsupported class file major version 69` while Gradle ran with Android Studio JBR / JDK 25 (`E:\Android\Android Studio\jbr`). This is consistent with the Java 25 class-file version being unsupported by the build's Gradle/Groovy tooling.
- Checked common installed JDK locations and the Gradle JDK cache; the only `java.exe` found was that JDK 25. No APK or device launch was produced. 6.10 stays open pending a compatible JDK and successful package; log `unreal/Saved/Logs/AndroidPackage-session121b.log`.

### 2026-12-03 session 123 (ART-B benchmark scene in Unreal, portrait only)
- The owner chose **3D cards + UMG** for Unreal (`RENDERING_ARCHITECTURE.md` §5a). Mid-session the owner made the game **portrait only on every device**. `AGENTS.md`, the requirements, tasks 4.12 and 5.7, `ART_DIRECTION.md` and `ASSET_VALIDATION_GUIDE.md` now say so. Android is locked to `Orientation=Portrait`, and desktop windows keep a centred portrait column.
- New `unreal/Source/Gearbound` code:
  - `GearboundArt` decodes staged PNGs into transient textures with CPU-built mips.
  - `GearboundBattleState` runs the benchmark board and the `copperwash_01` waves on the C++ `BattleSession` at 30 Hz. A demo driver starts waves, steers the hero and loops the mission.
  - `GearboundBattlefield` draws unlit procedural-mesh cards under a fixed orthographic camera with no tone curve, exposure, bloom or vignette.
  - `GearboundHud` is the UMG HUD, built in C++.
  - `GearboundViewportClient` and `GearboundLayout` handle the portrait layout and the 16:9 battlefield view rectangle.
  - `GearboundGameMode` logs a frame-stat line every 10 s and has an optional timed capture.
- `tools/build/sync_unreal_runtime.py` (with `--check`) copies the shared JSON and review art into the gitignored `unreal/Content/RuntimeData`, using ffmpeg for WebP. The files ship as raw pak files, so review art is never cooked.
- `unreal/Tools/ArtBenchmark/create_card_material.py` generates `/Game/ArtBenchmark/M_Card`. The first version failed to compile because a vector parameter's default output is RGB only; it was fixed and regenerated.
- The core headers gained `GEARBOUNDCORE_API` (`Export.h`, empty in the standalone runner), because the modular editor build links the game module against the core DLL.
- Checks:
  - The editor build passes, and all 12 `Gearbound.Core.*` automation tests report `Success` (`unreal/Saved/Logs/AutomationRun-artb.log`).
  - `run_core_parity.ps1` passes.
  - The Android development package builds (`unreal/Saved/Logs/AndroidPackage-artb.log`).
- Device reading (Xiaomi 14, Vulkan): 210 s on screen at 60 fps average (16.60–16.67 ms per 10-s window), worst frame 41.08 ms; battery from 35.3 °C to 35.8 °C. The details and limits are in task 4.12.
- A first reading attempt was discarded: the phone was in use, so the game was not on screen and the captures showed other apps. Those captures and that log were deleted. The capture script now only saves a screenshot while the game is the app on screen, and reads only the game's own `UE` log lines.
- 4.12 is ticked: the owner approved the Unreal portrait ART-B scene on 2026-12-03, as captured in session 123 (owner's words: "Approve, close 4.12"). The approval covers the scene as it stands and its first device reading. These items carry forward and are not approved: the shop, board drag/merge, the victory screen, the campaign map, the event card, the reward chest, effects beyond the 3-frame strips, full-resolution rendering (the 3D view is 576 x 1280 on the Xiaomi 14), compressed textures, and a reading on a mid-range reference phone. Asset manifest states are unchanged: each asset still reaches `approved` only through its own validation. Phase 04 is 12/12. The Android package still uses the template name `com.YourCompany.Gearbound`.

### 2026-12-03 session 122 (campaign progress rules in Unreal C++)
- Ported the claim and progress rules from `flutter/lib/progression/campaign_progress.dart` and `rewards.dart` to `unreal/Source/GearboundCore` (`Progression.h/.cpp`, plain C++20). It covers the Supply Log, star chests, first-clear scrap, the Overclock Streak, daily and weekly contracts with the FNV period selection, the weekly completion chest, Scrapstorm tiers, weekly rule-set bonuses, achievements and idempotent booster use. Every payout goes through the wallet ledger with the same keys as Dart, and the clock is monotonic so rolling it back cannot reopen claims. Tuning comes from `shared/events/progression_rewards.json`, and the level order from `shared/missions/campaign_route.json`.
- Added `flutter/tool/progression_cases.dart`, which writes `shared/test-fixtures/progression_cases.json` from the Dart rules (with `--check`): 3 scripted cases, 76 steps with a state snapshot each, 3 save round trips where C++ must write Dart's exact save and then resume from Dart's JSON, the final save of each case, 24 contract-selection and 8 weekly-rule vectors. The generator also fails if a Dart chapter stops matching the level-id prefix rule that C++ uses.
- `run_core_parity.ps1` passes 562 checks in 12 groups (ProgressionCases: 121). A corrupted copy of the fixture (one ledger time, one rollback flag) made the check fail as expected, and the fixture was restored. `GearboundEditor` rebuilds, and all 12 `Gearbound.Core.*` automation tests report `Success` (`unreal/Saved/Logs/AutomationRun-session122.log`). `validate_shared.py` and `sync_flutter_shared.py --check` pass.
- `unreal/Config/DefaultEngine.ini` now turns the Android File Server off with an explicit empty `SecurityToken`, so the editor stops writing a per-machine token. The automation run left the file unchanged.
- 6.9 stays open: no Unreal save store that survives an app restart yet, and no Unreal client uses this code (GB-087).

### 2026-12-02 session 121b (Unreal Android development build and Xiaomi 14 launch)
- The Android target platform was installed for UE 5.8.4 through the Epic Games Launcher (2.037 GB download, 38.978 GB total engine install). `BuildCookRun -platform=Android -cookflavor=ASTC -clientconfig=Development` then compiled 25 arm64 actions with NDK r28c (clang 19.0.1) and linked `Gearbound-arm64.so` in 328 s. The cook took 897 s, with 0 errors and 0 warnings, and staging passed.
- Gradle 8.13 cannot run on JDK 25 ("Unsupported class file major version 69"). Rerunning only stage and package with JDK 17.0.18 (Unity 6000.3.27f1's bundled OpenJDK, set for that process only) passed: `unreal/Saved/Packages/Android_ASTC/Gearbound-arm64.apk` (116.6 MB) and `main.1.com.YourCompany.Gearbound.obb` (67.5 MB). Gradle's cache is under `~/.gradle`, already a junction to `D:\Dev-Caches\gradle`. Logs: `unreal/Saved/Logs/AndroidPackage-session121b.log` (build and cook) and `AndroidPackage-session121c.log` (package).
- On the Xiaomi 14 (USB, ADB) the APK installed and launched. Unreal selected Vulkan (`VULKAN_ES3_1_ANDROID`, API 1.1), initialized the engine in 2.41 s, and loaded `/Engine/Maps/Templates/OpenWorld`, because the project has no map of its own yet. The app was still running after 25 s. Evidence: [first launch](evidence/phase04/xiaomi14-unreal-first-launch-2026-12-02.png).
- 6.10 (GB-085) is ticked. The standalone JDK 21 package rebuild is recorded in session 123. The package name is still `com.YourCompany.Gearbound`, and there is no Gearbound map, so the engine template maps are cooked into the package. No frame rate, memory or thermal reading was taken.

### 2026-12-02 session 121 (first Unreal Android build attempt)
- Ran `RunUAT BuildCookRun -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -package -pak -archive`, with `ANDROID_HOME`, `NDKROOT` and `JAVA_HOME` set for that process only. UnrealBuildTool stopped before compiling: "Missing files required to build Android targets. Enable Android as an optional download component in the Epic Games Launcher." The engine install has no Android target-platform binaries yet.
- The host side is ready as far as file checks show: SDK `F:\Android\Sdk` (platform android-36, build-tools 36.0.0, CMake 3.22.1, `licenses/android-sdk-license` present, no `cmdline-tools`), NDK r28c (28.2.13676358, inside Unreal 5.8's r27c–r29 range) and JDK 25 (Android Studio JBR at `E:\Android\Android Studio\jbr`). Whether Unreal's Gradle accepts JDK 25 and NDK r28c is unverified until the build gets that far.
- No Android build, package or device run has succeeded. 6.10 stays open; log `unreal/Saved/Logs/AndroidPackage-session121.log`.

### 2026-12-02 session 120 (remaining shared fixtures ported to Unreal C++)
- `GearboundCore` adds the shop roll (`GearShop`), workshop controller with checkpoints (`Workshop`), wallet ledger (`Wallet`), ad policy (`AdPolicy`) and campaign save load/migration for versions 1–6 (`CampaignSave`), plus JSON writing and order-insensitive comparison in `SharedJson`. All plain C++20 with no Unreal headers.
- New parity groups: ShopRolls (30 checks), WorkshopCases (140: mixSeed32, all 8 cases step by step, C++ checkpoints equal to Dart's and resuming from Dart's JSON, plus wave-reward-once, all-held reroll, held offers across waves and checkpoints without holds), RewardTransactions (45), AdPolicy (19) and SaveMigration (26). `run_core_parity.ps1` (MSVC 14.51, `/W4 /WX`) passes all 441 checks in 11 groups.
- `GearboundEditor Win64 Development` rebuilds, and all 11 `Gearbound.Core.*` automation tests report `Success` in `UnrealEditor-Cmd` with `-nullrhi` (log `unreal/Saved/Logs/AutomationRun-session120.log`, exit code 0). 6.11 (GB-086) is ticked.
- Save migration is checked for the format, migrated balances and values, a v6 round trip and the state that refuses replayed claims (claimed star chests and event tiers with their processed ledger keys, the Supply Log day). The contract, event, Supply Log and star-chest claim flows are not ported; they belong to 6.9 (GB-089). The editor GUI, Android packaging (6.10) and any device run are still not verified.

### 2026-12-02 session 119 (Unreal data moved to D: and first editor verification)
- Moved per-user Unreal data off C: with byte-verified copies and junctions back: `%LOCALAPPDATA%\UnrealEngine` (Zen local DDC, DDC, editor config and logs; 373 files, 464 MiB) to `D:\AppData-Moved\UnrealEngine`, `%LOCALAPPDATA%\UnrealBuildTool` to `D:\AppData-Moved\UnrealBuildTool`, and `%APPDATA%\Unreal Engine` to `D:\AppData-Moved\Roaming-Unreal Engine`. The Epic Launcher vault cache entry now points at `D:/Epic Games/VaultCache/` (its one 52 KB file was copied; the C: original is left). `UE-LocalDataCachePath` was already set to `D:\UnrealCache\DerivedDataCache`. The Epic Launcher program (about 1.2 GB in `C:\Program Files\Epic Games\Launcher`) stays on C: because it can only move by reinstalling.
- The .NET Framework 4.8 SDK is now installed, which clears the session 118 `RulesError`. `GearboundEditor Win64 Development` builds with UE 5.8.4 and MSVC 14.51 (UBT warns it is newer than the preferred 14.50).
- `UnrealEditor-Cmd` with `-nullrhi` ran the six `Gearbound.Core.*` automation tests through the junctioned Zen and DDC paths: CombatTraces, GearNetworkRules, JsonStrictness, RandomVectors, SharedWaveOne and WaveSchedules all report `Success`. The editor GUI with a real RHI, Android packaging and any device run are not verified. 6.10 and 6.11 stay open.

### 2026-12-02 session 118 (Unreal project and C++ core port)
- Created `unreal/Gearbound.uproject` (engine 5.8) with a `Gearbound` game module and a `GearboundCore` runtime module. `GearboundCore` ports the C# shared-rule core to plain C++20 with no Unreal headers: the strict shared JSON reader, xorshift32 RNG and seed derivation, gear board and power network (reciprocal ports, parity, conflicts, booster cap, merge), wave director, combat (movement, targeting, wind-ups, cleave, projectiles, criticals, area damage), gear outputs, battle session (waves, intermissions, hero special and recovery) and the combat scenario trace runner. Build output folders under `unreal/` are gitignored.
- `unreal/Tools/CoreParity/run_core_parity.ps1` compiles the core with MSVC 14.51 (`/std:c++20 /W4 /WX`) outside Unreal and replays the shared fixtures. All 181 checks pass: `random_vectors.json`, JSON strictness, the network rules from the Unity tests, `mission_001_spawns.json`, the shared wave-one defeat and victory outcomes, and all 9 `combat_traces.json` results including every 30-tick checkpoint hash. `Private/Tests/GearboundCoreParityTests.cpp` wraps the same checks as `Gearbound.Core.*` automation tests.
- The first `GearboundEditor Win64 Development` build failed before compiling (`RulesError`): UnrealBuildTool needs the .NET Framework 4.6+ SDK, which this VS 2026 Build Tools install does not have. UBT also warned that MSVC 14.51.36248 is newer than its preferred 14.50.35717. No Unreal build, automation test, Android package or device run has succeeded. Shop, workshop, wallet, ad-policy, reward and save-migration fixtures are not ported yet, so 6.10 and 6.11 stay open.

### 2026-12-02 session 117 (Unreal Engine install check)
- Unreal Engine is installed at `D:\Epic Games\UE_5.8`. `Engine\Build\Build.version` reads 5.8.4 (changelist 58902052, promoted build `++UE5+Release-5.8`). `UnrealEditor.exe`, `UnrealEditor-Cmd.exe`, `RunUAT.bat` and `Build.bat` are present, with Android, IOS, VisionOS and Windows platform folders.
- The C++ toolchain on the host is Visual Studio Build Tools 2026 (`C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools`), MSVC 14.51.36231 and Windows SDK 10.0.26100.0. For Android, `F:\Android\Sdk` has NDK 28.2.13676358. Unreal's `Android_SDK.json` names r27c as the main NDK and allows up to r29. `ANDROID_HOME`, `NDKROOT` and `JAVA_HOME` are not set.
- These are file checks only. The editor was not launched, no `.uproject` exists yet, and no Unreal build, Android package or test has run. Whether UE 5.8.4 accepts this MSVC version and NDK is unverified until the first project compiles.

### 2026-12-02 engine target switch: Unreal Engine 5.8
- The owner requested replacing Unity as the target runtime with Unreal Engine 5.8. The supplied Epic Launcher screenshot shows the engine downloading (1.38 GB of 11.54 GB at capture time) with Quixel Bridge and Fab plugin installs queued; the owner reports setup is on D:.
- Updated the contributor guide, project README, technical steering, requirements/design, phase 06, roadmap, backlog, and `docs/ENGINE_MIGRATION_UNREAL.md`. Shared JSON and deterministic fixtures stay authoritative; Flutter remains the playable prototype; Unity C# is legacy migration reference only.
- The installation path, Android components, `.uproject`, Unreal C++ core, Android package, and Unreal device run have not been verified. No UE build/test was run and no gameplay code was ported in this change.
- Phase 04 remains 11/12 and ART-B remains 0/14 accepted. ART-B must be validated in Unreal before the production-art gate passes. The prior Unity/Flutter status and the owner's uncommitted portrait fix remain uncommitted and untouched.

### 2026-12-02 session 116 (ART-B sustained Xiaomi 14 reading)
- Added `integration_test/artb_device_benchmark_test.dart` and `test_driver/artb_benchmark_driver.dart`. They drive the profile build from the campaign hub into the isolated ART-B Scrapmaw mission through the Flutter framework (MIUI still blocks ADB taps), keep combat running in portrait then landscape, and report per-phase frame timings.
- On the Xiaomi 14 the profile build ran 630 s of live combat (10 s portrait, 13 s landscape, 600 s sustained landscape): 116.7 FPS average on the 120 Hz display, every sustained minute between 116.2 and 117.5 FPS, 0.38 % of frames over 16.7 ms, and a 40.7 FPS 1 % low by vsync interval, which counts idle gaps. Android thermal status stayed 0, with skin at most 37.5 °C and CPU at most 45.7 °C, while charging at 100 %. Evidence: [reading](evidence/phase04/xiaomi14-artb-sustained-reading-2026-12-02.txt), [frames](evidence/phase04/xiaomi14-artb-sustained-frames-2026-12-02.json), [thermal log](evidence/phase04/xiaomi14-artb-sustained-thermal-2026-12-02.log) and four portrait/landscape captures (`xiaomi14-artb-sustained-*.png`).
- This is the first sustained physical-device reading for 4.12, taken on a flagship phone, not the mid-range reference class, and with no memory trend sampled. The live landscape capture shows the battlefield as a narrow centre tile. The ART-B readiness list stays 0/14 accepted. The owner decided on 2026-12-02 that ART-B approval waits for the Unreal Engine build, so this Flutter reading is reference evidence and 4.12 stays open.

### 2026-12-02 session 115 (portrait START WAVE regression fix)
- The responsive ART-B layout (`d754bf7`) stacks shop offers when the panel is under 420 px wide, which pushed START WAVE below the screen in portrait: to y≈1292 on the 432×1280 test phone and y≈1124 on a Xiaomi 14-sized 400×890 view. Fifteen Flutter widget tests failed on `main` because their START WAVE tap missed.
- `workshop_screen.dart` now pins the wave, lane, special and BACK TO ROUTE controls below the scrolling status/shop/loadout area in both portrait and landscape; the stacked offers are unchanged. A new widget test at 400×890 (3.0×) checks START WAVE is on screen and starts the wave; it fails on the previous layout.
- `flutter analyze` is clean and `flutter test` passes 200/200. Not yet checked on the physical phone; ART-B stays 0/14 and 4.12 stays open.

### 2026-12-02 session 114 (hero collection and Boss Hunt planning)
- Reconciled the submitted character collection/progression and dedicated Boss Hunt proposals with the production spec, roadmap, monetization policy, save model and deterministic combat contract. Added design records in `HERO_COLLECTION_AND_PROGRESSION.md` and `BOSS_HUNT_MODE.md`, requirements 19–20, and planned tasks GB-072–GB-084.
- This is planning only: no game code, runtime assets, shared gameplay data or save migration were implemented, and no build or test was run. The level/rank costs, thresholds, and boss timings remain unapproved tuning proposals.
- Phase 04 remains 11/12 with ART-B at 0/14; Phase 05 remains gated. Boss Hunt is scheduled after the playable vertical slice, and collection implementation/art expansion is gated on ART-B and Phase 05 exit. No Phase 04 evidence or completion status changed.
- Paid random rewards remain prohibited. Any later earned chest/recruitment system must use validated reward tables, and any paid offer must have fixed contents or explicit player choice.

## Workspace audit
- Repository started empty; no existing game code, assets, Git metadata, or project instructions were present.
- Unity Editor 6000.3.27f1 is installed.
- Flutter 3.47.7 stable and Dart 3.13.5 are installed under `E:\flutter\bin`. The Android SDK is at `F:\Android\Sdk`; set `ANDROID_HOME` to this path when building from the Flutter project.
- `dotnet` CLI is unavailable in PATH. Unity's bundled compiler is used for Unity builds.

## Current milestone

The owner approved all 15 starter gear tier variants and 11 overlays on 2026-12-01. Their reviewed SVG sources are registered as approved concepts. The Android emulator [Scrapmaw capture](evidence/phase04/scrapmaw-windup.png) shows three warning frames and clearance over the live middle lane. The renderer selects frames from the simulation wind-up counter. Dart analysis and the Android debug build passed.

The isolated Scrapmaw encounter ran on the Pixel emulator with the starter board. The [portrait sequence](evidence/phase04/combat-portrait-sequence.png) shows ticks 41, 159 and 274. Actors change position, the enemy counter advances, critical-hit labels appear and fortress health falls to 40/100. The run ended in defeat with one of four enemies cleared. A [landscape replay](evidence/phase04/combat-landscape.png) shows tick 86, all three lanes and the live HUD. ART-B now includes review-only Rivet poses, event-driven effect strips and a live layered Copperwash mission. The updated build has been exercised on an x86_64 emulator; physical-phone performance and final ART-B acceptance remain open.

The isolated ART-B mission draws the five starter gear studies at the placed tier and rotation. Network state selects the powered, unpowered, jammed or conflicted overlay. The live renderer now composites the seven Copperwash terrain layers and six props behind simulation actors in portrait and landscape. The updated Android debug APK built, installed and launched on the Android 17 x86_64 emulator; analysis passed. See the [48 dp gear catalogue](evidence/phase04/phase04-gear-review.png), [gear-state comparison](evidence/phase04/gear-states.png), [portrait layered mission](evidence/phase04/artb-layered-battlefield-portrait.png) and [landscape layered mission](evidence/phase04/artb-layered-battlefield-landscape.png). These are review-only concepts and emulator captures. A physical ARM64 phone reading and full ART-B acceptance remain open.

The current Phase 04 branch includes the Copperwash and effects sources, a 48 logical-pixel Flutter gear review, review-only Rivet poses, event-driven VFX strips and a live renderer that composites the terrain layers with props. All 26 RGBA gear review exports verified at 144 px. The owner approved the gear masters/overlays and ART-B direction. Flutter analysis and the Android debug build pass; the build installs and launches on the x86_64 emulator. Portrait and landscape live-scene captures are recorded above. A Xiaomi 14 runs the current Flutter profile build; its portrait/landscape captures and a short DevTools sample are recorded below. Review-only cutouts now cover Rivetguard, Raider, Bruiser and Scrapmaw, but a current benchmark-scene capture is still blocked by phone touch input. The ART-B readiness matrix remains 0/14 accepted, so 4.12 remains open.
- **Current checkout:** `codex/phase04-combat-feedback-capture`. Phase 04 remains 11/12; task 4.12 is not checked until its in-engine evidence and physical-phone reading are recorded. Phase 05 remains gated; no production art has started. Phase 08.4/8.5 remain partial pending runtime verification.

### 2026-12-02 session 111 (Xiaomi 14 ART-B setup)
- Detected the authorized Xiaomi 14 (`23127PN0CG`, Android 16, `arm64-v8a`, 1200×2670 at 480 dpi) over ADB and built a fresh Flutter profile APK from the current checkout. APK SHA-256: `9526E694F999A2CD523335F573A75CEE5F5334A3B4DCF04B6A6E9B22E9BEB6CC`.
- Installation was attempted three times, including non-streaming install, and each returned `INSTALL_FAILED_USER_RESTRICTED: Install canceled by user` after USB install was enabled. The app is not installed on this phone; no physical-device scene review, frame/memory measurement, or new orientation capture was made. Evidence: [Xiaomi 14 setup log](evidence/phase04/xiaomi14-artb-setup-2026-12-02.txt).
- ART-B remains unpassed: readiness is 0/14, visual integration/approval gaps remain, and the first physical-device reading has not been recorded. Phase 04 remains 11/12 and Phase 05 stays gated.

### 2026-12-02 session 112 (Xiaomi 14 profile review)
- The profile APK installed successfully on retry. `campaign_hub_screen.dart` now exposes the existing concept-only ART-B review route in profile mode as well as debug mode, so profiling can reach the isolated benchmark without enabling it in release builds. `flutter run --profile --no-pub -d 3387ed81` attached Flutter DevTools to the physical Xiaomi 14 (Impeller/Vulkan).
- Physical captures: [ART-B route and mission selector](evidence/phase04/xiaomi14-artb-mission-picker.png), [live portrait mission](evidence/phase04/xiaomi14-artb-live-portrait.png), [live portrait combat](evidence/phase04/xiaomi14-artb-live-combat-portrait.png), and [campaign home in landscape](evidence/phase04/xiaomi14-campaign-home-landscape.png). The live scene was observed in landscape, but its capture was overwritten by the campaign-home screen; a saved live-scene landscape capture remains outstanding. That live view placed the 5×5 board across the left pane, compressed the battlefield in the center, and put the HUD at right. The portrait review shows placeholder circular actors and the Wayfarer disabled after defeat. These are review findings, not visual approval.
- Short DevTools frame-chart sample: 119 FPS average; selected frame 22 had UI paint 2.1 ms and raster 14.8 ms, flagged as raster jank at the device’s 120 Hz refresh. This sample is too short for a 1% low. DevTools showed 10.7 MB Dart heap. Android `dumpsys meminfo` at the campaign screen reported 212,099 KiB total PSS and 76,656 KiB EGL mtrack; EGL mtrack is not texture-only memory. Android thermal status was 0 at the read, but no 10-minute stress interval was run. The Xiaomi 14 is a flagship device, not the defined mid-range reference class.
- The current profile APK is 76,647,670 bytes, SHA-256 `029E929D8A3DC0BEBAB3A22F9721D726889182A2B2C714F0A2E0995413AB0A88`. Full capture notes: [Xiaomi 14 profile reading](evidence/phase04/xiaomi14-artb-profile-reading-2026-12-02.txt).
- ART-B remains unpassed: the 14-item matrix is still 0/14; exact texture memory, 1% low, 10-minute thermal behavior, compact/tablet checks, and visual integration/approval gates remain open. Phase 04 remains 11/12; Phase 05 stays gated.

### 2026-12-02 session 113 (ART-B character cutouts and Xiaomi profile retry)
- Added four isolated, transparent concept cutouts for Rivetguard, Scrap Raider, Slagback Bruiser and Scrapmaw from the project’s own character concepts. Original generated files and prompt/provenance records are under `assets-source/**/review_only/` and `assets-source/**/prompts/`; 512 px trimmed preview exports are bundled only under `flutter/assets/review_only/art_benchmarks/characters/`. The asset manifest records the generation provenance; all source characters remain `concept` and unapproved.
- The review renderer now displays a character image for Rivetguard and the three enemy size classes (a visual-only max-health heuristic); Rivet remains pose-driven. Landscape workshop controls were reduced from 300 to 272 logical pixels to give the game canvas more room. No simulation rules changed.
- `flutter analyze --no-pub` passed. A fresh 50.3 MB profile APK built and installed/launched on the Xiaomi 14 (`23127PN0CG`, Android 16, ARM64); SHA-256: `7514AFD7E473638DD1C9D0ACBCFD6756024FDB1AA25A919A98EAD2BF77E9B1B5`. The [captured profile home](evidence/phase04/xiaomi14-profile-home-after-character-build-2026-12-02.png) confirms the build and profile-only ART-B entry are visible.
- ADB touch taps and swipes did not navigate from the home screen into the ART-B scene, so no character scene, landscape mission or new performance reading could be captured on the phone. No performance claim is made. The 14-item acceptance matrix remains 0/14; Phase 04 remains 11/12 and Phase 05 remains gated by 4.12.

### 2026-12-01 session 100 (Phase 02 completion and Phase 04 decisions)
- Added a partial-port Drive Coupler, clockwise quarter-turn control for selected gears, undo support, and explicit inactive-state/conflict recovery feedback. The cross-engine workshop fixture now records rotation and network state; it demonstrates the coupler changing from unpowered to powered after rotation and reverting on undo. Flutter's UI test exercises placement and rotation.
- Resolved GB-050 with an independent 500-seed audit: infantry appeared in 416 openings; an affordable second press was reachable in 499/500 after rerolls (guards 400/495). Seed 198 was the sole exception after its three affordable rerolls. Decision: do not guarantee a second press because the starter press is already available; preserve the opening shop's variety.
- Completed the available Phase 04 concept and composition checklist items (4.5, 4.6) with evidence in the manifest/review pages. Standardized the boss display name to Scrapmaw on route node `copperwash-05`, matching `boss.scrapmaw`; IDs are unchanged. These decisions do not approve concept art.
- Flutter tests: **199/199**; Dart analysis clean. Shared-data validation, Python reference fixtures, Flutter asset sync, Dart workshop fixture generation/check, combat trace check, phase-progress check (**61/126**) and `git diff --check` passed. A fresh Unity EditMode attempt stalled at Unity Licensing Client connection refusal and produced no result; the existing 72/72 result predates the updated workshop fixture.
- Phase 02.10 remains open until Unity replays the rotation fixture; Phase 02.13 and Phase 03.12 device checks also remain open because ADB could not start (`could not read ok from ADB Server`). Phase 03.11 final HUD visuals remains behind ART-B. Phase 04.3, 4.4, 4.10, 4.11 and 4.12 remain open for complete package/asset approvals and ART-B/device evidence. Phase 05 has not started because 4.12 is the production gate.

### 2026-12-01 session 101 (Phase 02.10 replay and emulator interaction)
- Installed the current Flutter debug APK on the Pixel_10_Pro_XL Android 17/API 37 x86_64 emulator and opened the isolated ART-B live-workshop review. Touch input bought and placed `drive.coupler`; selection showed the inactive/no-path explanation. The clockwise rotate control connected it to the core and changed its status to powered. Undo removed the placement and restored the prior board. Captures are local at `artifacts/gearbound-emulator-coupler-placed.png`, `artifacts/gearbound-emulator-coupler-rotated.png` and `artifacts/gearbound-emulator-coupler-undo.png`. This confirms emulator input; a physical-phone touch/feel review remains open.
- Phase 02.13 partial touch evidence: ADB taps also started the first wave and interacted with the live mission controls. `adb devices -l` showed no connected physical phone after the emulator session ended. Keep 2.13 unchecked for a physical touchscreen check.
- The first fresh Unity run exposed two stale baseline omissions: the on-device baseline parser did not handle the shared `rotate` operation and its editor test expected seven workshop cases. Added rotation replay and updated the expected fixture count. Fresh Unity EditMode passed **72/72**, including the `partial-port-rotation` fixture and device baseline.
- Shared-data validation, Python reference fixture check, Flutter shared-asset sync, Dart workshop fixture check, combat trace check and refreshed phase-progress check passed. The Dart VM and AOT baselines both passed **58 checks**, covering 9 combat traces and 8 workshop cases. Phase 02.10 is now complete. Phase 02 remains **12/13** (2.13 needs a physical phone); Phase 03 remains **10/12** (3.11 awaits ART-B visuals; 3.12 still needs telegraph/turret combat feel on a phone). Overall progress is **62/126**.
- Phase 04 remains **7/12**. Owner approval/package completion for ART-01, ART-02 and the material sheet, starter-gear masters, and the complete in-engine ART-B benchmark plus first physical-device reading remain open (4.3, 4.4, 4.10–4.12). Phase 05 is still gated by 4.12; no production art has started.
- Combat follow-up: the isolated first wave advanced on the emulator, then ended in defeat with Fortress 0/100, 1/3 raiders cleared and 2 alive. No boss telegraph or Spark Turret appeared, so Phase 03.12 remains open for those specific timing/feel checks. Capture: `artifacts/gearbound-emulator-wave1-later.png`.

### 2026-12-01 session 102 (Phase 04 review packet and exact-ramp studies)
- Added `assets-source/style-bible/phase04_owner_review_v001.html` to gather evidence and decisions for the five open art gates. It reflects the already-approved broad Style B direction while keeping per-asset approval separate.
- Added `material_library_review_v003.html`, which presents all 15 canonical material ramps using values copied from `docs/MATERIAL_LIBRARY.md`, alongside the existing v002 painting candidate. Added `assets-source/gears/gear_master_review_v001.html`, an editable SVG study for the five starter gear IDs across tiers 1–3 and selectable state overlays.
- These HTML/vector files are review aids only. Material, character and gear assets remain unapproved concepts; no manifest state or task checkbox was advanced. ART-B remains incomplete pending all 14 scene elements, portrait/landscape in-engine review, owner sign-off and a physical-device reading.
- Corrected the Phase 04 review hub links to the existing Flutter benchmark screen and validation guide. Phase 04 remains **7/12**; Phase 05 remains gated by task 4.12.

### 2026-12-01 session 104 (Phase 04 owner approvals: 4.3, 4.4, 4.10)
- The owner approved the ART-01 package, the ART-02 Rivet master and the material sheet, chose material sheet **v002** over v001, decided **Rivet is a woman** (ART-ID-06 resolved), and confirmed that the image tool's terms permit commercial use of the generated concepts.
- Moved 15 manifest records to `approved_concept` with reviewer, acceptance evidence and updated license: `style_reference_board`, `style_mood_board`, `style_portrait_composition`, `style_landscape_composition`, `style_material_library_v002` and the ten `chr_rivet_*` sheets. `style_material_library` (v001) stays `concept`. Manifest: 278 planned, 52 concept, 15 approved_concept; nothing is production-`approved`.
- Updated `ART_DIRECTION.md`, `CHARACTER_DESIGN.md`, `MATERIAL_LIBRARY.md` and `ASSET_INVENTORY.md`. Ticked 4.3, 4.4 and 4.10; Phase 04 is now 10/12.
- Not approved: 4.11 (layered starter-gear masters do not exist yet) and 4.12 (ART-B: the 14-element scene is 0/14 and no physical-device reading exists). Phase 05 stays gated by 4.12. The HTML review pages predate this decision and still show their pre-approval checklists.

### 2026-12-01 session 103 (Phase 04.12 ART-B inventory UI, partial)
- Replaced the ART-B panel's generic all-OPEN list with expandable evidence cards for the same 14 benchmark elements. Each card separates existing concept/live-prototype evidence from its ART-B exit requirement; the ART-B accepted count remains 0/14.
- This starts the Flutter benchmark assembly work but is only a traceability aid. No production art, engine validation, device reading or asset approval is implied. Phase 04 remains 7/12 and task 4.12 remains open.
- The Dart formatter stalled during startup and was stopped; no tests, analyzer, build, runtime session or device verification was run.

Historical core verification is recorded in sessions 29–30 below: Flutter 199/199 and analyze clean; session 29 also verified Unity EditMode 72/72 and 57-check VM/AOT baselines. Recent session-specific verification is recorded in the entries below.

### 2026-12-01 session 99 (Phase 08 task 8.5: achievements and weekly rule sets, partial)
- Added schema 3 achievement and weekly rule-set definitions. Campaign clears, chapter completion, three-star clears and successful gear merges progress achievements; completed milestones unlock cosmetic badge IDs without affecting combat.
- Added deterministic week-key rule selection. Supply Discipline disables the optional Vanguard Drop and pays a fixed scrap bonus for qualifying wins; Power Grid pays the same fixed bonus for qualifying wins with at least four powered gears. Bonuses are once per route per week through the wallet ledger.
- Save version 6 persists achievement counters/unlocks and the selected rule set. Mission checkpoints retain the setup and booster facts needed to evaluate weekly rules after resume.
- Shared-data validation, Flutter asset sync, phase-progress check (57/126), `git diff --check`, and Dart analysis of the seven changed Dart files passed. No tests, app build, runtime session or device verification was run.
- Phase 08.5 remains unchecked pending runtime verification. Phase 08.3 device/playtest also remains open; ADB could not start in this environment. No phase checkbox was marked complete.

### 2026-12-01 session 98 (Phase 08 task 8.4: deterministic contract selection, partial)
- Added configurable daily and weekly selection counts. Eligible contracts are sorted by stable ID, selected from a period-keyed FNV-1a hash, and persisted in save version 5 so reloads keep the same set. The hub initializes and displays the persisted selection.
- Updated migration notes for v4→v5. Task 8.4 remains unchecked because runtime verification has not been performed.
- `validate_shared.py`, Flutter shared-asset sync check, phase-progress check (57/126), `git diff --check`, and Dart analysis of the three changed Dart files passed. No tests, app build, runtime session or device verification was run.

### 2026-12-01 session 97 (Phase 08 task 8.4: contract pools, partial)
- Versioned `progression_rewards.json` to schema 2 with typed daily and weekly contract entries, unlock thresholds, and a weekly completion-chest reward. Flutter now loads these rules from shared content; contract progress is driven by validated mission-clear, powered-gear-count and lane-command events.
- Weekly contract progress and claims reset with the existing Monday period. Contract rewards and the completion chest use period-scoped wallet idempotency keys. Save version 4 reads version 3 state with safe empty defaults for the new fields; migration notes updated.
- Shared-data validation, Flutter shared-asset sync check and phase-progress check passed; Dart analysis of the five changed files reports no issues. No build, runtime or test verification was performed. Deterministic selection was added in session 98; runtime verification remains open.

### 2026-12-01 session 92 (Phase 04 material-sheet concept v002)
- Reviewed v001 against `MATERIAL_LIBRARY.md`: its dimensional glossy treatment and dense surface detail do not clearly express the specified hard-edged cel planes. Generated v002 as a flatter, inked alternative while preserving the 15-material order and card count.
- Registered `style_material_library_v002` as `concept` (1536×1024) with its executed prompt and v001 reference. Added a comparison review page; both concepts remain unapproved, and exact palette, licensing terms, layered source and in-engine checks remain open.
- Manifest now contains 342 records: 279 planned and 63 concepts. Validation pending in this session.
- Published as [PR #88](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/88) against `main`; commit `9fcc541` (`art: add flatter material library concept v002`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 96 (Phase 04 Rivetguard material-callout concept)
- Generated a 1536×1024 material-family sheet using the existing turnaround as a locked design reference. Added the executed prompt, manifest record `chr_rivetguard_material_callouts_concept`, and the image to the offline review page.
- Callouts use broad names from the written brief; they do not establish exact ramps, palette values or material IDs. The study remains `concept`; layered source, owner review and in-engine validation are open. Manifest contains 345 records: 278 planned and 67 concepts. Phase 04 remains 4/12. No build, test, runtime or device check was performed for this artwork.

### 2026-12-01 session 95 (Phase 04 Rivetguard action-pose concept)
- Generated a 1536×1024, three-pose anticipation/swing/recovery study using the existing turnaround as a locked design reference. Added the executed prompt, manifest record `chr_rivetguard_action_pose_concept`, and the image to the offline review page.
- This is pose exploration only; animation timing, rig pivots, hit timing, gameplay range and in-engine behavior were not validated. Manifest contains 344 records: 278 planned and 66 concepts. Phase 04 remains 4/12; ART-01, ART-02 and ART-B remain open. No build, test, runtime or device check was performed for this artwork.

### 2026-12-01 session 94 (Phase 04 Rivetguard limb-depth concept)
- Generated a 1536×1024 near/far limb overlap sheet using the existing turnaround as a visual reference. Added the executed prompt, manifest record `chr_rivetguard_limb_depth_concept`, and an image section with caveats to the offline review page.
- The oblique view repeats arm labels; small numbered overlap diagrams are illustrative and do not establish rig order. The sheet remains `concept`; no layered source, rig, owner review, or in-engine validation was completed.
- Manifest now contains 343 records: 278 planned and 65 concepts. Phase 04 remains 4/12; ART-01, ART-02 and ART-B remain open. No build, test, runtime or device check was performed for this artwork.

### 2026-12-01 session 93 (Phase 04 Rivetguard concept)
- Audited the P0 character inventory and found `chr_rivetguard_concept` still `planned`, with no source image. Added a first three-view concept based on the written compact Wayfarer melee-infantry brief; it shows front, side and three-quarter views plus a black silhouette.
- Updated the existing manifest record to `concept` with actual 1536×1024 dimensions, prompt provenance and an offline review page. It is not a full character master or approved art; materials, near/far limbs, attack poses, owner review and engine validation remain open.
- Manifest contains 342 records: 278 planned and 64 concepts. Shared-data validation, phase-progress refresh/check and `git diff --check` passed; no build, test, runtime or device check was performed for this concept sheet.
- Published as [PR #89](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/89), stacked on PR #88; commit `2fb7df2` (`art: add Rivetguard turnaround concept`), authored with `dhaval.rana@hotmail.com`.
- PR #89 merged into its stack branch, so [PR #90](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/90) carries the same Rivetguard change to `main`.

### 2026-12-01 session 91 (Phase 04 ART-B Android build)
- Built the debug APK successfully with `ANDROID_HOME=F:\Android\Sdk` using `flutter build apk --debug --no-pub`; output: `flutter/build/app/outputs/flutter-apk/app-debug.apk` (197,628,305 bytes).
- Started the existing `Pixel_10_Pro_XL` AVD. The ADB server started, but the emulator reported `authorizing`; no app install, launch, screenshot or performance/device reading was performed.
- Phase 04 task 4.12 remains unchecked. The APK compile does not validate ART-B or its visual gate.
- Published as [PR #87](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/87) against `main`; commit `fe466ac` (`docs: record ART-B Android build and emulator state`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 90 (Phase 04 live gameplay review route)
- Connected the debug ART-B review screen to the existing Flutter `WorkshopScreen`, loading shared mission data and using a fresh `CampaignProgress` with no-op save/checkpoint callbacks. The playable mission preview cannot write to the player's campaign save.
- The live screen adapts between its portrait and landscape layouts. Its current code-drawn/art-placeholder presentation does not cover the full 14-element benchmark, approved production artwork, or a physical-device reading; ART-B remains unchecked.
- `dart format` and direct Dart analysis of the changed screen passed. Shared-data validation, reference fixtures, Flutter asset sync, phase-progress refresh/check and `git diff --check` passed. The initial debug APK attempt stalled before the Android SDK path was configured; session 91 records the successful build. No test, app runtime or device reading is claimed for this session.
- Published as [PR #86](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/86) against `main`; commit `7640c2a` (`feat: launch isolated live mission from ART-B review`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 89 (Phase 04 ART-B review scaffold)
- Added a debug-only entry from the campaign hub to a Flutter review screen with portrait/landscape flattened concept previews, zoom, safe-area guides, an OPEN-only 14-element readiness list and the unapproved material-sheet reference.
- Added the three flattened PNGs under `flutter/assets/review_only/art_benchmarks/`. The screen explicitly identifies itself as concept-only; it does not integrate the live battlefield, validate gameplay states or constitute ART-B/device approval. All checklist entries remain OPEN; task 4.12 remains unchecked.
- `dart format` formatted the two changed Dart files. Direct Dart analysis of both changed files reported no issues. Shared-data validation, reference fixtures, Flutter asset sync, phase-progress refresh/check and `git diff --check` passed. The `flutter.bat analyze` wrapper stalled before reporting; no build, test, runtime or device check has been performed.
- Published as [PR #85](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/85) against `main`; commit `a654d4f` (`feat: add ART-B concept review scaffold`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 88 (Phase 04 Copperwash foreground debris A)
- Generated and visually inspected a sparse, low fan of corrugated-metal fragments, small concrete chips and one bent bracket, distinct from scrap-pile mounds.
- Registered `env_copperwash_prop_foreground_debris_a` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the left canvas edge; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #84](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/84) against `main`. Content commit: `33ff749` (`art: add Copperwash foreground debris A concept`), authored with `dhaval.rana@hotmail.com`. This PR also brings the generator-husk and fence-segment concepts into `main`.

### 2026-12-01 session 87 (Phase 04 Copperwash fence segment)
- Generated and visually inspected one rusted wire-mesh fence section between two uneven posts, patched with attached corrugated scrap-metal slats.
- Registered `env_copperwash_prop_fence_segment` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the left and bottom canvas edges; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #83](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/83) against `codex/phase04-copperwash-generator-husk`. Content commit: `e9edc1c` (`art: add Copperwash fence-segment concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 86 (Phase 04 Copperwash generator husk)
- Generated and visually inspected a static rusted generator husk with vented housing, exposed inactive flywheel, capped exhaust and short feet.
- Registered `env_copperwash_prop_generator_husk` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the top, left and bottom canvas edges; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #82](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/82) against `codex/phase04-copperwash-barrel-stack`. Content commit: `852495b` (`art: add Copperwash generator-husk concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 85 (Phase 04 Copperwash barrel stack)
- Generated and visually inspected a stack of exactly three closed, dented steel drums with rusted finishes and restrained teal corrosion.
- Registered `env_copperwash_prop_barrel_stack` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the left and bottom canvas edges; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #81](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/81) against `main`. Content commit: `1b1fe0b` (`art: add Copperwash barrel-stack concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 84 (Phase 04 Copperwash signpost)
- Generated and visually inspected a rusted iron roadside signpost with three blank directional plates and a cracked stone footing.
- Registered `env_copperwash_prop_signpost` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the left and bottom canvas edges; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #80](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/80) against `main`. Content commit: `30d5f70` (`art: add Copperwash signpost concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 83 (Phase 04 Copperwash Rock B)
- Generated and visually inspected an upright split-crown sandstone spire with a smaller shoulder rock, rust-red strata and restrained teal mineral staining.
- Registered `env_copperwash_prop_rock_b` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the top and bottom canvas edges; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #79](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/79) against `main`. Content commit: `8a63129` (`art: add Copperwash Rock B concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 82 (Phase 04 Copperwash Rock A)
- Generated and visually inspected a low, broad layered ochre sandstone boulder with iron-red seams and restrained teal mineral staining.
- Registered `env_copperwash_prop_rock_a` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum and nontransparent pixels touch the canvas edge; alpha cleanup, optimized dimensions, gameplay-scale readability and in-engine placement remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #78](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/78) against `main`. Content commit: `2427294` (`art: add Copperwash Rock A concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 81 (Phase 04 Copperwash water tank)
- Generated and visually inspected a squat vertical water tank with domed top, patched riveted body, ladder and capped side valve.
- Registered `env_copperwash_prop_water_tank` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #76](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/76) against `main`. Content commit: `f2c32cf` (`art: add Copperwash water tank concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 80 (Phase 04 Copperwash old crane)
- Generated and visually inspected a compact static ore-hoist crane with a rusted A-frame, short boom, pulley, slack cable, empty hook and fixed winch.
- Registered `env_copperwash_prop_old_crane` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #75](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/75) against `main`. Content commit: `8646030` (`art: add Copperwash old crane concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 79 (Phase 04 Copperwash scrap pile C)
- Generated and visually inspected a low mechanical-junk mound with a cracked unpowered gear ring, dented housings and bent rods, distinct from scrap piles A and B.
- Registered `env_copperwash_prop_scrap_pile_c` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #74](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/74) against `main`. Content commit: `8411611` (`art: add Copperwash scrap pile C concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 78 (Phase 04 Copperwash scrap pile B)
- Generated and visually inspected a squat, boxier bundled mound of corrugated steel, twisted wire mesh and a bent frame, distinct from scrap-pile A.
- Registered `env_copperwash_prop_scrap_pile_b` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #73](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/73) against `main`. Content commit: `d298455` (`art: add Copperwash scrap pile B concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 77 (Phase 04 Copperwash scrap pile A)
- Generated and visually inspected a low mound of torn sheet-metal offcuts, bent strips, riveted braces and small concrete chips.
- Registered `env_copperwash_prop_scrap_pile_a` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #72](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/72) against `main`. Content commit: `9cc2807` (`art: add Copperwash scrap pile A concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 76 (Phase 04 Copperwash cable spool)
- Generated and visually inspected one upright cable spool with neatly wound cable and a short tucked end, distinct from the static pipe cluster.
- Registered `env_copperwash_prop_cable_spool` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #71](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/71) against `main`. Content commit: `e3accb1` (`art: add Copperwash cable spool concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 75 (Phase 04 Copperwash pipe cluster)
- Generated and visually inspected a compact cluster of three oxidized copper pipes with flanges, one elbow and a fixed valve wheel.
- Registered `env_copperwash_prop_pipe_cluster` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #70](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/70) against `main`. Content commit: `d77365b` (`art: add Copperwash pipe cluster concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 74 (Phase 04 Copperwash broken concrete B)
- Generated and visually inspected one upright retaining-wall fragment with a jagged top, diagonal fracture and exposed rebar, distinct from low slab A.
- Registered `env_copperwash_prop_broken_concrete_b` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #69](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/69) against `main`. Content commit: `f26699b` (`art: add Copperwash broken concrete B concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 73 (Phase 04 Copperwash broken concrete)
- Generated and visually inspected one low reinforced-concrete slab fragment with bent rebar and a restrained contact shadow.
- Registered `env_copperwash_prop_broken_concrete_a` at `concept` with measured 1254×1254 dimensions, provenance and prompt. The source exceeds the planned 1024 px maximum; optimized source and gameplay-scale/in-engine checks remain open.
- Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #68](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/68) against `main`. Content commit: `08037cd` (`art: add Copperwash broken concrete concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 sessions 71–72 (Phase 04 Copperwash props)
- PR #66 was marked merged into the stacked foreground branch, but a fresh `main` checkout after PR #65 did not contain its tower files. This direct-mainline change restores the tower concept alongside the next prop study.
- Added measured, transparent 1254×1254 concepts for the collapsed rusted tower and abandoned static mining workshop. Both exceed the planned 1024 px prop-source maximum; they remain flattened concepts pending optimized sources and scale/contact-shadow/in-engine validation.
- Updated the manifest to 341 records (295 planned, 46 concepts) and reconciled Phase 04, environment and ART-B review documentation. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded; no game build, runtime or device validation was performed.
- Published as [PR #67](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/67) against `main`. Content commit: `57dc762` (`art: add Copperwash landmark prop concepts`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 70 (Phase 04 Copperwash foreground frame)
- Generated and visually inspected a transparent 1672×941 foreground overlay with a left support, top cable, right broken post and small lower-corner wire coil; the central battlefield stays clear.
- Registered it at `concept` with measured dimensions, provenance and prompt. The flattened PNG is exploratory, not the planned layered PSD or approved art; safe crop, parallax and projection are unvalidated.
- PR #64, containing the gameplay-ground study, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #65](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/65). Content commit: `f65f131` (`art: add Copperwash foreground concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 69 (Phase 04 Copperwash gameplay ground)
- Generated and visually inspected a transparent 1672×941 ground-plane concept with three left-to-right lanes, quieter guide stones and far/mid/near size hierarchy; left/right staging pads are left open for separate fortress and enemy-gate art.
- Registered it at `concept` with measured dimensions, provenance and prompt. Relative scales are exploratory and remain unvalidated against the projection contract; this is not the planned PSD or approved art.
- PR #63, containing the near-background concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #64](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/64). Content commit: `3bbc029` (`art: add Copperwash gameplay ground concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-12-01 session 68 (Phase 04 Copperwash near-background)
- Generated and visually inspected a transparent 1672×941 edge-frame study with ruined wall fragments and scrap piles on the margins, leaving the central and upper gameplay corridor open.
- Registered it at `concept` with measured dimensions, provenance and prompt. It is a flattened PNG, not the planned editable PSD or approved art; `region.copperwash` remains provisional.
- PR #62, containing the mid-background concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #63](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/63). Content commit: `39a481f` (`art: add Copperwash near-background concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 67 (Phase 04 Copperwash mid-background)
- Generated and visually inspected a transparent 1672×941 mid-background ruins-and-pipes study with a static pump-wheel anchor; kept the gameplay lane open and the layer subordinate to actors.
- Registered it at `concept` with measured dimensions, provenance and prompt. It is a flattened PNG, not the planned editable PSD, and the pump wheel is not animated; `region.copperwash` remains provisional.
- PR #61, containing the far-architecture study, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #62](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/62). Content commit: `0b9839d` (`art: add Copperwash mid-background concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 66 (Phase 04 Copperwash far architecture)
- Generated and visually inspected a transparent 1672×941 far-factory, conveyor-span and ore-crane study. Kept it sparse, muted and atmospherically faded so the sky and distant silhouettes remain subordinate layers.
- Registered it at `concept` with measured dimensions, provenance and prompt. It is a flattened PNG study, not the planned editable PSD or a production layer; `region.copperwash` remains provisional.
- PR #60, containing the distant-silhouette concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #61](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/61). Content commit: `617bc0a` (`art: add Copperwash far architecture concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 65 (Phase 04 Copperwash distant silhouettes)
- Generated and visually inspected a transparent 1672×941 distant-mesa/tower silhouette study over a separately painted sky. Kept the forms low contrast with atmospheric fade and no outline, matching the documented distant-layer treatment.
- Registered it at `concept` with measured dimensions, provenance and prompt. It is a flattened PNG study, not the planned editable PSD or a complete parallax layer; `region.copperwash` remains provisional.
- PR #59, containing the Copperwash sky/haze concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #60](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/60). Content commit: `4f32fea` (`art: add Copperwash distant silhouette concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 64 (Phase 04 Copperwash sky concept)
- Generated and visually inspected a wide opaque 1672×941 warm late-afternoon sky and dust-haze color study for the far Copperwash layer, following the documented palette and composition direction.
- Registered it at `concept` with measured dimensions, provenance and prompt. It is a flattened PNG exploration, not the planned editable PSD, a complete parallax layer, or production art; `region.copperwash` remains provisional.
- PR #58, containing the ART-B readiness matrix, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build, runtime or device validation was performed.
- Published as [PR #59](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/59). Content commit: `a07904c` (`art: add Copperwash sky haze concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 63 (Phase 04 ART-B readiness matrix)
- Added `assets-source/style-bible/artb_readiness_review_v001.html`, mapping all 14 benchmark elements to required records and minimum in-engine states, with links to the focused material, composition, Rivet and Scrapstorm review pages.
- The matrix makes current gates explicit; it is not a live benchmark scene, capture or approval. The Flutter ART-B scene and first physical-device reading remain unassembled; no phase approval task was completed.
- PR #57, containing the Scrapstorm art review gallery, merged to `main` before this session. `git diff --check` passed; no game build, browser/device validation or runtime integration was performed.
- Published as [PR #58](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/58). Content commit: `90bd2c9` (`docs: add ART-B readiness matrix`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 62 (Phase 04 Scrapstorm art review aid)
- Added `assets-source/ui/events/concepts/scrapstorm_event_art_review_v001.html`, an offline responsive gallery for the eight Scrapstorm concepts with checks for state distinction, mobile crops, dynamic text, product truth, technical fit and sign-off evidence.
- The page is a review aid only. All eight records remain `concept`; ART-B, owner/art approval and runtime integration remain open. The manifest count is unchanged at 341 records (304 planned, 37 concepts).
- PR #56, containing the landscape banner concept, merged to `main` before this session. `git diff --check` passed; no game build, runtime or device validation was performed.
- Published as [PR #57](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/57). Content commit: `bdab38c` (`docs: add Scrapstorm art review gallery`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 61 (Phase 04 Scrapstorm landscape banner)
- Generated and visually inspected a full-bleed 1672×941 landscape background concept: quiet left-side negative space for code-rendered title/timer, with a copper-lit dust and scrap vortex on the right.
- Registered the image at `concept` with measured dimensions, provenance and prompt. Mobile crop/responsive review, owner approval, runtime integration and ART-B remain open.
- PR #55, containing the locked/expired treatments, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as [PR #56](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/56). Content commit: `53c453c` (`art: add Scrapstorm landscape banner concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 60 (Phase 04 Scrapstorm locked/expired treatments)
- Generated and visually inspected a transparent 1989×791 paired sheet: locked shutter/padlock and expired dust-worn cracked-hourglass treatments, using the same frame footprint and no baked copy.
- Registered the sheet at `concept` with measured dimensions, provenance and prompt. Grayscale/small-size checks, owner approval, in-engine integration and ART-B remain open.
- PR #54, containing the earned event-token concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as [PR #55](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/55). Content commit: `bbf9ebe` (`art: add Scrapstorm locked expired treatments`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 59 (Phase 04 Scrapstorm event-token icon)
- Generated and visually inspected a transparent 1536×1024 event-token icon concept: storm-blue hexagonal steel token with an aged-brass rim and copper whirlwind mark, distinct from premium currency and the completion badge.
- Registered the icon at `concept` with measured dimensions, provenance and prompt. 32 dp and grayscale checks, owner approval, in-engine integration and ART-B remain open.
- PR #53, containing the completion badge concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as [PR #54](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/54). Content commit: `f789076` (`art: add Scrapstorm event token concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 58 (Phase 04 Scrapstorm completion badge)
- Generated and visually inspected a transparent 1536×1024 completion honor badge concept with an aged-brass gear ring and raised steel star, distinct from the tier markers and star chest.
- Registered the image at `concept` with measured dimensions, provenance and prompt. Small-size/grayscale review, owner approval, in-engine integration and ART-B remain open.
- PR #52, containing the milestone-marker states, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as [PR #53](https://github.com/dhavalrana-dev/GEARBOUND-WASTELAND-WARRIORS/pull/53). Content commit: `9d0f1fd` (`art: add Scrapstorm completion badge concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 57 (Phase 04 Scrapstorm milestone marker states)
- Generated and visually inspected a transparent 2172×724 sheet with locked, ready-to-claim and claimed gear markers. Shapes carry the state distinction in addition to color; the progress track and fixed rewards remain code-driven.
- Registered the sheet at `concept` with measured dimensions, provenance and prompt. Grayscale/small-size review, owner approval and ART-B integration remain open.
- PR #51, containing the progress-track concept, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as PR #52. Content commit: `245a4f9` (`art: add Scrapstorm milestone marker concepts`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 56 (Phase 04 Scrapstorm progress-track concept)
- Generated and visually inspected a 1774×887 horizontal progress-track background with three empty milestone sockets, using only project-owned material and event-card concepts as references. Dynamic score, milestone states and fixed rewards remain code-driven.
- Registered the background as `concept` with actual dimensions, provenance and prompt. It is not a live event track or production-ready UI; owner review and ART-B remain open.
- PR #50, containing the prior emblem, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as PR #51. Content commit: `d8376c3` (`art: add Scrapstorm progress track concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 55 (Phase 04 Scrapstorm emblem concept)
- Generated and visually inspected a transparent 1536×1024 Scrapstorm gear-and-dust emblem using only the project-owned material library as its style reference. The concept is intended to pair with the event-card study and remains unapproved.
- Registered the emblem at `concept` with measured canvas, provenance and prompt. Small-size validation, owner review, runtime export and ART-B integration remain open.
- PR #49, containing the prior event-card and chest concepts, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as PR #50. Content commit: `5efeb15` (`art: add Scrapstorm event emblem concept`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 54 (Phase 04 event card and reward chest concepts)
- Generated and visually inspected a 1024×1536 Scrapstorm card concept with blank dynamic-text plates and a three-step fixed-reward track, plus a 1774×887 star-chest triptych showing closed, anticipation and open states with fixed sample contents. Both use only the project-owned material sheet as a style reference and remain `concept`.
- Registered the two records with measured dimensions, provenance and prompts. They are not production UI, animation sources or runtime assets; no monetization or reward rules changed.
- PR #48, containing the composition-review packet, merged to `main` before this session. Shared-data validation, phase-progress refresh/check and `git diff --check` are recorded for this change; no game build or device validation was performed.
- Published as PR #49. Content commit: `89ea542` (`art: add Scrapstorm card and star chest concepts`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 53 (Phase 04 gameplay composition review packet)
- Added an offline review page for the provisional portrait and landscape workshop/battle composition concepts, with the documented proportions and device/responsive review checks.
- Linked the packet from `UI_UX_SPECIFICATION.md`. The images remain concepts; no composition, UI art or ART-B approval is claimed. No game build, browser render check or device validation was performed.
- PR #47, containing the prior material-library review packet, merged to `main` before this session.
- Published as PR #48. Content commit: `f8620ad` (`art: add gameplay composition review packet`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 52 (ART-01 material library review packet)
- Added an offline review page that presents the existing 15-material painted concept sheet, links its exact-ID ramp legend, and lists the visual, gameplay-scale, contrast and production-readiness checks.
- Clarified `MATERIAL_LIBRARY.md`: the owner-approved overall direction does not mean the individual painted sheet is approved. The sheet remains `concept`, and no task was completed.
- PR #46, containing the Rivet ART-02 review packet, merged to `main` before this session. No game build, browser render check, or in-engine/device validation was performed.
- Published as PR #47. Content commit: `64d9c90` (`art: add material library review packet`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 51 (ART-02 Rivet owner review packet)
- Added a responsive, offline HTML review packet that gathers the ten current Rivet concept sheets in design order and states the decisions needed for ART-02 review.
- The page is a navigation aid only. It does not alter concept status, approve the character master or resolve ART-ID-06. No game build, browser render check or runtime/device validation was performed.
- PR #45, containing the prior limb-depth study, merged to `main` before this session.
- Published as PR #46. Content commit: `cdb69ab` (`art: add Rivet ART-02 review packet`), authored with `dhaval.rana@hotmail.com`.

### 2026-11-30 session 50 (ART-02 Rivet near/far limb depth concept)
- Generated and visually inspected a 1536×1024 provisional limb-depth sheet using the existing turnaround and material library as references. It pairs a gameplay-facing pose with separate near/far arm and leg studies, preserving costume asymmetry and distinct perspective, occlusion and cel-step shading.
- Registered `chr_rivet_limb_depth_concept` as `concept` and recorded the generation prompt. It is not approved master art, rig-ready source or a runtime part; owner review and ART-ID-06 remain open. No approval task was completed.
- Verification for this session is limited to shared-data validation, phase-progress refresh/check and `git diff --check`; no game build or runtime/device validation was performed.
- Published as PR #45. Initial content commit: `838fea1` (`art: add Rivet limb depth concept`); author email is `dhaval.rana@hotmail.com`.

### Merged to `main` (PRs #1–#13)
The entries below name the branch each item was built on; all of them are merged.
- **GB-037 turret projectiles on `feature/turret-projectiles` (PR #13).** Powered turrets fire lane projectiles; the Spark Turret is sold in the shop.
- **GB-058 boss telegraphs on `feature/boss-telegraphs`.** Enemies can have a wind-up: they commit to an attack, a warning zone shows in their lane, and the hit lands when the wind-up ends on whoever is still in range. Optional **cleave** hits everyone in range in the lane. Scrapmaw now has an 18-tick wind-up with cleave, so leaving its lane in time dodges the hit.
- **GB-053 mission checkpoints on `feature/mission-checkpoint`.**
  - **When saved:** a wave-boundary checkpoint (`MissionSnapshot`, schema 1) is written when each wave starts and when each intermission begins, and cleared on victory, defeat or abandon.
  - **Resuming after the app was killed:** an intermission checkpoint resumes into the rebuild phase. A mid-wave kill **restarts that wave, paused, with the board locked as it was**, so killing the app can't be used to rebuild against a wave already seen.
  - **Route screen:** an interrupted mission shows a Resume/Abandon card. Starting another mission abandons it (the streak resets).
  - **No double payouts:** the mission wallet's claim keys and the shop's RNG state are restored, so rewards can't be paid twice and the shop continues exactly where it stopped.
- **GB-055 hero special on `feature/hero-special`.** Rivet gains SP from landed hits (10 per hit, max 100). With a full bar, **Wrench Quake** deals 25 damage, armor applying, to enemies within 1,200 mm in Rivet's lane. It's a validated command in both engines, applied after spawns and before the combat step. Tuning lives in `shared/heroes/heroes.json`, and tests in both engines keep the code equal to the file.
- **GB-052 mission lifecycle on `feature/mission-lifecycle`.** Adds a gameplay pause menu (Resume; Abandon with confirmation), auto-pause when the app is hidden during combat (it never auto-resumes), system Back routed to the pause menu once a mission has started, and a 0.25 s per-frame catch-up cap.
- **GB-025 multi-wave missions on `feature/workshop-drag-undo`** (same branch as GB-039, uncommitted). `BattleSession` supports waves with an intermission in both engines. Route node `copperwash-01` is now the 3-wave shared mission `copperwash_01`; wave 1 is identical to the old encounter. Each intermission pays the wave reward in battle scrap, rolls fresh offers and reopens the workshop.
- **GB-039 on `feature/workshop-drag-undo`.** The workshop has drag-and-drop with a ghost and a live target preview (green powered, amber unpowered, red invalid), moving placed gears, and undo for place, move, merge and sell. Undoing a sale charges the refund back through the ledger. Buys and rerolls are not undoable. The selected gear shows its status: power, lane and spawn interval.
- **Production art direction v2 and the 19-phase roadmap applied on `docs/production-art-and-roadmap`** (stacked on PR #4). Added the 316-record vertical-slice asset manifest, all `planned`; no art exists and no art gate has started. Started roadmap P0 #1: the Android toolchain is diagnosed in `docs/TOOLCHAIN_REPORT.md` (resolved in session 18: Android builds run on the emulator).
- **GB-030/GB-031 on `feature/workshop-shop-ui`.** The workshop now has a real gear shop: buy, tap-to-place, merge, sell and reroll with mission-scoped battle scrap through the ledger. `gearbound_app.dart` is split into `features/campaign`, `features/workshop` and `design_system`. The demo-only MOVE PRESS and rotate controls are removed.
- **Extension spec, Phase A (audit) and Phase B (economy foundation) done on `feature/progression-economy-foundation`.** See `docs/REPOSITORY_AUDIT.md`. This work added the ledger-backed wallet (Dart + C#), save v3 with v1/v2 migration, a two-slot store with corruption recovery, a clock-rollback guard, the ad policy engine (Dart + C#) and the mock-provider rewarded controller (Dart). The `AGENTS.md` monetization policy was revised.
- Phase 0 foundation completed for shared rules: `xorshift32-v1` RNG, seeded gear shop, data-driven wave director and enemy archetypes in both engines, all checked against independent fixtures.
- Phase 1: campaign route slice and replay layer. This session added Overclock Streak, star chests, the Supply Log and Vanguard Drop boosters (Flutter).
- Phase 1 (earlier): campaign route slice and replay layer.
- Shared rules and Unity/Dart implementations cover gear power, merge behavior, capped output clocks, combat, and battle-session outcomes.
- Flutter/Flame now has a route hub, twelve progressive nodes, health-based stars, local save data, daily contracts, a weekly best-score event, and a playable workshop/battle screen. All 12 nodes load shared missions since GB-024 (session 15); node 1 has three waves, nodes 2–12 one each until GB-051.

## Verification ledger
### 2026-11-30 session 49 (Phase 04 portrait/landscape gameplay compositions)
- Generated and visually inspected separate portrait (941×1672) and landscape (1672×941) workshop/battle composition mockups. Portrait keeps the status strip, battlefield, hero controls, 5×5 board and shop visible; landscape places board/shop at left and battlefield/controls at right.
- Registered `style_portrait_composition` and `style_landscape_composition` as `concept` with measured dimensions, provenance and executed prompts. These are proposed UI layouts only; no final UI art, implementation, device review or ART-B approval is implied.
- Committed as `723530a` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-gameplay-compositions`, and opened as PR #44 against `main`.
- Phase 04 remains in progress; task 4.6 remains unchecked pending review and ART-B evidence.
### 2026-11-30 session 48 (Phase 04 Wayfarer fortress concept)
- Generated and visually inspected a provisional 1752×897 single-view rolling workshop fortress concept. The visible right-facing side has three deploy hatches; the vehicle includes tread chassis, tool storage, teal windows, power column and an empty defensive mount.
- Registered `fortress_wayfarer_visual_concept` as `concept`, separate from the planned fortress base and state overlays. `fortress.wayfarer` remains provisional under ART-ID-02; owner review, state overlays, production validation and ART-B remain open.
- Committed as `4f153c0` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-wayfarer-fortress-concept`, and opened as PR #43 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 47 (Phase 04 Copperwash composition concept)
- Generated and visually inspected a provisional 1774×887 wide composition study for Copperwash Pass. It shows three quiet horizontal lanes, left fortress pad, right raider gate, distant mesas/crane/conveyor, midground pipes/wind pump/scrap tower and edge framing.
- Registered `env_copperwash_visual_concept` as `concept`; it is one flattened composition, not seven production layers or runtime art. `region.copperwash` remains provisional under ART-ID-02; owner review, layered environment work and ART-B remain open.
- Committed as `56f2d98` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-copperwash-environment-concept`, and opened as PR #42 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 46 (Phase 04 Scrapmaw boss concept)
- Generated and visually inspected a provisional sheet for `boss.scrapmaw` at 1774×887 with front, three-quarter, side and back neutral views plus a raised-scoop wind-up pose. Three mechanical zones read as body, scoop arm and exhaust stack; the wind-up focuses the scoop strike area and a ground warning shape.
- Registered `chr_scrapmaw_concept` as `concept` with measured dimensions, provenance and prompt. ART-ID-01 remains unresolved (route node “Scrapjaw” vs enemy “Scrapmaw”); no canonical rename, concept approval or runtime asset is implied. Owner review, in-engine validation and ART-B remain open.
- Committed as `4258676` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-scrapmaw-concept`, and opened as PR #41 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 45 (Phase 04 Spoke Dasher concept)
- Generated and visually inspected a provisional front, right-facing three-quarter and right-side view sheet for `raider.dasher` at 1752×897. It has the crouched sprint pose and paired spoked wheel-boots, distinguishing its fastest-enemy brief.
- Registered `chr_raider_dasher_concept` as `concept` with measured dimensions, provenance and prompt. Owner review, remaining Copperwash enemy/environment/fortress concepts, in-engine validation and ART-B remain open.
- Committed as `64134c5` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-spoke-dasher-concept`, and opened as PR #40 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 44 (Phase 04 Cinder Skirmisher concept)
- Generated and visually inspected a provisional front, right-facing three-quarter and right-side view sheet for `raider.skirmisher` at 1536×1024. It has compact ember-lit vents, light armor and one short blade, distinguishing it from the other Copperwash enemy silhouettes.
- Registered `chr_raider_skirmisher_concept` as `concept` with measured dimensions, provenance and prompt. Owner review, remaining Copperwash enemy/environment/fortress concepts, in-engine validation and ART-B remain open.
- Committed as `0dcccac` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-cinder-skirmisher-concept`, and opened as PR #39 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 43 (Phase 04 Slagback Bruiser concept)
- Generated and visually inspected a provisional front, right-facing three-quarter and right-side view sheet for `raider.bruiser` at 1752×897. The concept has a low, heavy stance, broad slab armor and oversized empty fists; it introduces no weapon or runtime design decision.
- Registered `chr_raider_bruiser_concept` as `concept` with measured dimensions, provenance and prompt. Owner review, remaining Copperwash enemy/environment/fortress concepts, in-engine validation and ART-B remain open.
- Committed as `dbe96bf` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-slagback-bruiser-concept`, and opened as PR #38 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 42 (Phase 04 Rustrunner concept)
- Generated and visually inspected a provisional front, right-facing three-quarter and right-side view sheet for `raider.runner` at 1536×1024. It has a forward lean, long legs and exactly one back-mounted spoked wheel; the hands are empty and no weapon or wheel-boots are proposed.
- Registered `chr_raider_runner_concept` as `concept` with measured dimensions, provenance and prompt. This is a fast-enemy exploration, not an approved master or runtime asset; remaining Copperwash enemies, environment/fortress concepts and owner review remain open.
- Committed as `3c57a11` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-rustrunner-concept`, and opened as PR #36 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 41 (Phase 04 Scrap Raider concept)
- Generated and visually inspected a provisional front, right-facing three-quarter, and right-side view sheet for `raider.basic` at 1536×1024. It follows the lean wedge role with a jagged scrap shoulder plate and Enemy Crimson rag scarf; the pose is unarmed, leaving weapon choice open.
- Registered `chr_raider_basic_concept` as `concept` with measured dimensions, provenance and prompt. This is one enemy exploration, not an approved master or runtime asset; remaining Copperwash enemy/environment/fortress concepts and owner review remain open.
- Committed as `1d93028` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-scrap-raider-concept`, and opened as PR #35 against `main`.
- Phase 04 remains in progress; no approval gate or phase-progress subtask was completed.

### 2026-11-30 session 40 (Phase 04 starter-gear icon concepts)
- Generated and visually inspected Tier 1 catalogue-icon concepts for the five stable starter gears: Wayfarer Core, Drive Coupler, Ratchet Booster, Rivetguard Press and Spark Turret. Final files are transparent 1254×1254 RGBA PNGs; corrected the plain drive silhouette and removed a baked-in tier numeral from the unit icon.
- Updated the existing five icon records to `concept` with measured dimensions and provenance. All are flattened exploratory icons; base/wheel/hub/badge layers, gameplay-scale verification, tier variants, other gear states, owner review and ART-B validation remain open.
- Shared-data validation and phase-progress checks pass. Committed as `918cb9f` using `dhaval.rana@hotmail.com`, pushed on `codex/phase04-starter-gear-icons`, and opened as PR #34. PR #34 now targets `main` after PR #33 merged. Phase progress remains 57/126 (45%); ART-04 production approval is not passed.

### 2026-11-30 session 39 (ART-02 Rivet portrait and selection concepts)
- Generated and visually inspected a square Rivet portrait study (1254×1254) and a portrait-format selection illustration (1024×1536), using only the existing project-owned concept sheets as references.
- Registered `chr_rivet_portrait` and `chr_rivet_selection_illustration` as `concept`, with actual dimensions, provenance and prompts. Both are P1 exploration art, not runtime/UI assets; identity review and ART-ID-06 remain open.
- Committed as `071843a` using `dhaval.rana@hotmail.com`, pushed on `codex/art02-rivet-portrait-selection`, and opened as PR #33. After PRs #29–#32 merged, PR #33 was retargeted to `main`.
- ART-02 remains open; phase progress remains 57/126 (45%) because no gated production task was completed.

### 2026-11-30 session 38 (ART-02 Rivet action-pose concept)
- Generated and visually inspected a five-panel action thumbnail sheet at 1774×887, covering attack wind-up, impact, Wrench Quake, hit reaction and victory. Special Violet appears only in the Wrench Quake panel.
- Registered `chr_rivet_action_pose_sheet` as `concept`, with measured dimensions, provenance and prompt. It is not an animation timing sheet; simulation-event alignment, pose accuracy and owner review remain open.
- Shared-data validation and phase-progress checks pass. Committed as `f85ecfe` using `dhaval.rana@hotmail.com`, pushed on `codex/art02-rivet-action-poses`, and opened as PR #32 stacked on PR #31. ART-02 remains open; phase progress remains 57/126 (45%) because no gated production task was completed.

### 2026-11-30 session 37 (ART-02 Rivet color/material concept)
- Generated and visually inspected a 1536×1024 seven-callout color/material concept. Added an HTML legend mapping each number to the exact material ID, base/shadow/highlight colors and provisional costume use from `docs/MATERIAL_LIBRARY.md`.
- Registered `chr_rivet_color_material_sheet` as `concept`, with dimensions, provenance and prompt. Image swatches and leader lines remain provisional pending exact color matching and owner/art review; this is not a locked palette or production asset.
- Committed as `afdc2b5` using `dhaval.rana@hotmail.com`, pushed on `codex/art02-rivet-material-callouts`, and opened as PR #31 stacked on PR #30.
- ART-02 remains open; phase progress remains 57/126 (45%) because no gated production task was completed.

### 2026-11-30 session 36 (ART-02 Rivet proportion concept)
- Generated and visually inspected a 1536×1024 proportion-study concept with a nominal five-head-height scale, body landmark guides and a front comparison silhouette, using the existing provisional Rivet identity and material references.
- Registered `chr_rivet_proportion_sheet` as `concept`, with dimensions, provenance and prompt. Guide alignment and anatomy need owner/art review; this is not a locked proportion master, rig source or runtime asset, and ART-ID-06 remains open. Committed as `6fc02ca` using `dhaval.rana@hotmail.com`, pushed on `codex/art02-rivet-proportions`, and opened as PR #30 stacked on PR #29.
- Shared data validation and phase-progress checks pass for this change. ART-02 remains open; phase progress remains 57/126 (45%) because no gated production task was completed.

### 2026-11-30 session 35 (ART-02 Rivet expression concept)
- Generated a six-state expression sheet for the same provisional Rivet face: neutral, determined, effort, hurt, triumphant and surprised. It preserves the current face, goggles, bandage, collar and palette across the grid.
- Registered `chr_rivet_expression_sheet` as `concept`, with measured dimensions and prompt/provenance. It remains unreviewed, does not resolve ART-ID-06, and is not a final identity sheet or runtime asset.
- Shared data validation passes; phase progress remains **57/126 (45%)**. ART-02 remains open.

### 2026-11-30 session 34 (ART-02 wrench-hammer concept)
- Generated a provisional three-angle study of Rivet's crescent wrench-hammer hybrid, using the neutral pose, turnaround and material sheet as references. The sheet shows the crescent jaw, opposing hammer face, pivot/socket, wrapped handle and brass grip marker.
- Registered the existing `chr_rivet_weapon_sheet` record as `concept`, with measured dimensions, provenance and prompt. Image-generation terms remain to be confirmed before `approved_concept`; the tool concept has not been owner-reviewed or integrated in an engine.
- ART-02 remains open. Shared data validation passes; phase progress remains **57/126 (45%)**.

### 2026-11-30 session 33 (ART-02 Rivet concept studies)
- Generated and inspected a neutral-pose concept and five-view turnaround using the approved direction and material sheet as style references. Corrected the first neutral-pose draft so the oversized mechanical gauntlet is on the hand holding the crescent wrench-hammer; changed the neck cloth to canvas tan. Both final sheets are 1536×1024, with prompts and provenance recorded.
- Registered `chr_rivet_neutral_pose` and `chr_rivet_turnaround_sheet` as `concept`; image-generation terms remain to be confirmed before `approved_concept`. These concepts do not settle ART-ID-06 (Rivet's gender) and are not a complete master, rig source or runtime asset.
- ART-02 task 4.4 remains open pending the full master sheets and owner review. Shared data validation passes; phase progress remains **57/126 (45%)**.

### 2026-11-30 session 32 (owner approval of visual direction; ART-01 material study)
- The owner approved the Tactile Industrial Comic 2.5D art direction. This records direction approval only; individual studies and the ART-B benchmark are not passed or marked approved.
- Generated and inspected a 1536×1024, 15-card material-library concept sheet with sphere/cube/gear-tooth examples and gameplay-scale thumbnails. Added a row-major HTML legend and saved the full prompt. Manifest record `style_material_library` is now `concept`, with measured dimensions and generation provenance; image-tool terms remain to be confirmed before `approved_concept`.
- ART-B remains open: no full Flutter benchmark scene has been assembled in portrait/landscape, and no physical-device performance reading has been taken. Phase 05 production remains gated.

### 2026-11-30 session 31 (Phase 03 task 3.12: partial emulator check)
- Built the Flutter profile APK, installed it and launched it on the `Pixel_10_Pro_XL` x86_64 Android 17/API 37 emulator. The portrait preparation screen loaded and showed the combat HUD (fortress health, wave progress, powered outputs and shop state).
- The mission was not advanced into combat. Bounded shop rolls did not offer the Spark Turret, so no projectile feel was assessed; no Scrapmaw encounter was reached, so telegraph timing was not assessed. No latency, frame-rate or device-performance measurements were made.
- Task 3.12 remains unchecked pending an actual telegraph/turret play-through and physical-phone judgment. Task 3.11 also remains open until its approved visual kit and ART-B review are complete.

### 2026-11-30 session 30 (Phase 03 task 3.11 prototype: combat HUD, GB-071)
- Added fortress health and current-wave clear meters, a powered-output count, timed `CRIT ×2` callouts and an explicit `STUN` badge. Wave counters are exposed by `BattleSession`; health and progress bars have numeric semantic values.
- Widget check verifies the HUD in portrait and landscape and confirms wave phase and output reporting. The first test pass found non-numeric semantics and a narrow-screen overflow; both were fixed. Flutter tests **199/199** and analyze clean.
- Task 3.11 remains in progress: only code-drawn prototype styling is present. Final industrial-comic visual assets/materials and device review cannot pass the ART-B approval gate yet. Phase 03 remains **10/12 (83%)**; overall **57/126 (45%)**.

### 2026-11-30 session 29 (Phase 03 task 3.10: seeded critical hits, GB-070)
- Added shared `criticalChancePercent: 10` and `criticalDamageMultiplier: 2`, with schema/validator range checks. Both engines resolve criticals from `SeededRandom` in target-ID then attacker-ID order, including projectile and fortress hits. Stable wave-ID seeding is UTF-8 FNV-1a followed by shared `mixSeed32`; each wave derives its stream from the session master seed and wave ID.
- Added one seeded critical-hit scenario and cross-engine trace. The previous eight traces remain unchanged. Focused Dart and Unity tests cover stable-ID seed parity, event ordering, damage and draw counts, disabled-roll behavior, and shared tuning parity.
- Flutter tests **198/198**; analyze clean. Unity EditMode **72/72**. Baseline checker **57 checks** passed on VM and AOT; workshop cases, shared validator, reference rules, Flutter asset sync, trace check and phase table check passed.
- Progress: Phase 03 **10/12 (83%)**; overall **57/126 (45%)**. Next: task 3.11 complete combat feedback HUD with final visuals; production art remains gated by visual benchmark ART-B approval.

### 2026-11-30 session 28 (Phase 03 task 3.9: evaluate hero actions, GB-069)
- Reviewed the implemented controls and combat rules. Lane shift already dodges lane telegraphs; basic attacks already auto-target the nearest valid enemy with an ID tie-break; Wrench Quake provides a validated, data-driven burst action.
- Decision recorded in `docs/HERO_ACTION_EVALUATION.md`: keep lane shift, assisted auto-attack and Wrench Quake for the slice; defer dash and heavy attack until an authored encounter or balance probe proves a gap. Updated the GDD so it describes current controls, not a wishlist.
- Phase 03 task 3.9 is complete as an evaluation; no combat code or art was added in this step.
- Progress: Phase 03 **9/12 (75%)**; overall **56/126 (44%)**.

### 2026-11-30 session 27 (Phase 03 task 3.7: deterministic knockback and stun)
- Wrench Quake applies shared `knockbackMm: 350` and `stunTicks: 15` to surviving enemies. Push direction is away from Rivet, field bounds clamp the result, and stun prevents movement and attacks without reducing attack cooldowns. Targets resume normal combat on the next tick after stun expires.
- Added matching Dart and Unity coverage for shared tuning parity, push distance, stun duration, and attack resumption.
- `boss-wave-hero-special` regenerated by the C# tool and matched by the Dart combat parity test. `tools/simulation/generate_combat_traces.ps1 -Check` passed.
- Flutter tests **194/194**; Flutter analyze clean. Unity EditMode **57/57**. VM and AOT baseline checks **55/55**. Shared validator, reference fixtures, Flutter asset sync, workshop cases, and phase tracker all passed.
- At the end of session 27, Phase 03 was **8/12 (66%)**; overall **55/126 (43%)**. Task 3.7 is checked. Device feedback and additional effect types remain future work.

### 2026-11-28 session 26 (Phase 03 task 3.7, initial status-effect support)
- Shared Wrench Quake tuning adds 350 mm knockback and 15 stun ticks; Dart and C# combat apply it after damage to surviving targets. A stunned unit does not move or attack during its stun ticks, and its attack cooldown does not advance. Knockback is clamped to battlefield bounds.
- Regenerated `combat_traces.json` with the Unity-bundled C# generator; `boss-wave-hero-special` now resolves at tick 385 with 11 friendly units produced.
- **Not complete:** no test suites or Dart trace parity run this session. Only Wrench Quake currently produces these effects; broader sources and combat feedback remain open. Phase 03 task 3.7 stays unchecked.

### 2026-11-28 session 25 (Phase 03 task 3.8: hero recovery, GB-067)
- **Rule (both engines):**
  - `shared/heroes/heroes.json` gains `recovery` (`ticks` 300, `healthPercent` 50); the hero schema requires it.
  - A knockout starts the timer. It counts down after spawns and before the special and combat, then revives the hero at x = 0 in the same lane with 50 health, a ready attack and no wind-up.
  - SP is kept, but the special is unavailable while the hero is down.
  - A hero who is down at a wave's end recovers at the intermission. A checkpoint restored with 0 health restarts the timer.
- **Traces:**
  - New scenario `hero-knockout-recovery`: wave 3, world length 6000 mm, presses in lanes 0 and 2, hero starting at 20 health. The hero goes down at tick 248, returns at tick 548, and the mission is won at tick 656 with the fortress at 70.
  - Generated by the C# generator and matched by Dart.
  - The runners gain optional `heroStartHealth` and `heroRecovers` fields. The older 7 scenarios run without recovery, and their hashes are unchanged.
- **HUD:** while the hero is down, a countdown line reads "Rivet is down: back at the fortress in Ns" (icon + text). A widget test caught a narrow-phone overflow, which is fixed.
- **Probe finding:** with current content the hero is never knocked out. Every route mission's waves were probed with the hero alone in a lane at world length 10000, and the hero's 900 mm range outreaches every enemy. Recovery is a safety net; this belongs to the balance work in GB-051.
- **Test results:**
  - Flutter analyze: clean. Flutter tests: **193/193** (5 recovery unit tests, 1 HUD test).
  - Unity EditMode: **67/67** (4 recovery tests). The editor device baseline replays 8 traces.
  - `baseline_check`: 55 checks on the VM and as an AOT binary.
  - Combat traces, workshop cases, validator, reference fixtures and asset sync: all up to date.
- **Tooling note:** a Unity run hung for 10 minutes because the shell's working directory had moved to `flutter/`, so the relative `-projectPath unity` pointed nowhere. Re-run with absolute paths; no stray process was left.
- **Not done:** device check; the Android baselines were not rebuilt.

### 2026-11-28 session 24 (Phase 02 task 2.11: Unity workshop checkpoints, GB-066)
- **C# save and restore:**
  - `WorkshopController.ToJson()` and `WorkshopController.Restore(...)` use the same fields as Flutter `toJson`/`restore`: seed, RNG state and draws, wallet, offers, holds, reroll count, lock, hand and the ID counters.
  - `Wallet.ToJson()` and `Wallet.FromJson(...)` use the Dart wallet format (balances, sorted processed keys, ledger), so restored wave-reward keys still block double payment.
  - `SharedJson.Write` is a small writer that keeps Core dependency-free; it still compiles under Mono `mcs`, and the combat traces are up to date.
  - A checkpoint without `held` restores with no holds.
- **Dart:** `WorkshopController` takes an optional clock for ledger timestamps (default: now), so fixture checkpoints are deterministic.
- **Cross-engine proof:** the new `checkpoint-resume` case (17 steps, 3 checkpoints: with a gear in hand, while locked, and after an intermission).
  - At each checkpoint, Unity's JSON must equal Dart's after a text round trip, and Unity then continues from **Dart's** JSON.
  - Paying the wave-1 reward again after a restore is refused.
- **Test results:**
  - Unity EditMode **63/63**, including a checkpoint without holds and a writer escape round trip. The editor device baseline reads 38 checks and 7 workshop cases.
  - Flutter analyze: clean. Flutter tests: **187/187**.
  - `baseline_check`: 53 checks on the VM and as an AOT binary.
  - Workshop cases, validator, reference fixtures, asset sync and combat traces: all up to date.
- **Not done:**
  - The board and battle-session parts of `MissionSnapshot` stay Flutter-only until a Unity client needs them (GB-046).
  - The Android baselines were not rebuilt for this change.

### 2026-11-28 session 23 (Phase 02 task 2.9: offer holds, GB-065)
- **Rule (both engines):**
  - `toggleHold(slot)` / `ToggleHold` holds or releases an offer for free.
  - Held offers pass to the shop roll as locked slots, so they survive rerolls and the shop rolled at each wave intermission.
  - Buying an offer clears its hold. Holding a sold slot returns `noOffer`, and holding during combat returns `locked`.
  - A reroll with every slot held returns the new `allHeld` result and charges nothing.
  - The transmission guarantee only uses unheld slots, an existing `rollShop` rule.
- **Checkpoints:** the workshop JSON now carries `held`. A checkpoint written before this restores with no holds (tested).
- **UI:**
  - Each offer card has a 40 × 58 dp hold toggle: a lock icon, the HOLD/HELD label and a tooltip, so the state is not shown by color alone.
  - A held card gets a teal 2 px border. Reroll is disabled when every offer is held, with a hint explaining why.
- **Shared fixture:** the new `offer-holds` case (17 steps), plus a `held` list in every step. The existing five cases are unchanged apart from that field.
- **Test results:**
  - Flutter analyze: clean. Flutter tests: **187/187**, with 3 new controller tests and 1 new widget test.
  - Unity EditMode: **61/61**, with 2 new hold tests. The device-baseline test now expects 6 workshop cases; the editor baseline reads 37 checks.
  - `baseline_check`: 52 checks on the VM and as a Windows AOT binary.
  - Workshop cases, validator, reference fixtures, asset sync and combat traces: all up to date.
- **Not done:** the touch check on a device (2.13); the Android baselines were not re-run on the emulator for this change.

### 2026-11-28 session 22 (ART-01 illustrated mood-board study)
- Generated `assets-source/style-bible/industrial-comic-style-study_v001.png` with the built-in image generation tool from an original prompt; no reference images were supplied. The full prompt and generation ID are recorded beside the source image.
- Embedded the study into the working HTML reference board and updated the asset manifest to **337 records: 335 planned and 2 concept**. The image and both board records remain at `concept`; owner review and commercial-use terms confirmation are required before `approved_concept`.
- No production art, Rivet master, benchmark scene, engine integration or device visual/performance validation was completed. ART-01 and ART-B remain open.

### 2026-11-28 session 21 (visual direction v3: Tactile Industrial Comic 2.5D, GB-062)
- **Direction adopted as the official proposal.** `ART_DIRECTION.md` v3 holds the identity, references (Gear Fight!, The Last Friend, SteamWorld Build/Dig, Clash Royale, Hades, Candy Crush Saga; principles only), non-negotiables, the ART-B visual benchmark, the gates and the 19-step execution order with status.
- **New specifications:** `VISUAL_STYLE_BIBLE`, `MATERIAL_LIBRARY` (15 materials with ramps), `CHARACTER_DESIGN`, `CHARACTER_RIGGING_GUIDE`, `ANIMATION_SPECIFICATION`, `ENVIRONMENT_PRODUCTION`, `ASSET_GENERATION_PROMPTS`, `ASSET_VALIDATION_GUIDE`, `RENDERING_ARCHITECTURE`, `VISUAL_PERFORMANCE_BUDGET`.
- **Reconciled:**
  - `UI_UX_SPECIFICATION` v2 (component kit, monetization visual states, gamification templates, accessibility);
  - `REFERENCE_GAME_ANALYSIS` (v3 references and originality markers);
  - roadmap Phases 04/05 and gate G2;
  - backlog GB-040 and GB-045, new GB-062/063/064;
  - risks R-02, R-04 and R-12, new R-17 to R-21;
  - the parity visual contract;
  - the Kiro requirements, design and checklist;
  - `AGENTS.md` (the execution-order rule).
- **v2 rules kept:** every v2 rule is kept or moved; the document map is in `ART_DIRECTION.md` §4. `PRODUCTION_ASSET_INVENTORY.md` is renamed `ASSET_INVENTORY.md` and now lists the 14-element benchmark set.
- **Manifest:** 7 records added (reference board, material library sheet, two benchmark captures, HUD, gear shop and victory screen compositions), so 337 records: 336 `planned` and 1 `concept`. The validator passes.
- **Working reference board:** `assets-source/style-bible/reference_board_v001.html`, original diagrams from repository tokens only. Rendered in the desktop browser pane with no console errors. Publishing it as a shareable artifact was blocked by the session's permission check, so it is a repository file only.
- **Execution order at session 21:** steps 1–2 done; steps 3–5 proposed and awaiting the owner's review; steps 6 onward not started. No art had been generated in that session, and no asset or gate was approved. Session 22 adds one concept study; nothing is approved.
- **Checklist:** Phase 04 at 4/12, Phase 05 at 0/9, overall 51/126.
- **Mood board pre-review (PR #15 follow-up):**
  - The agent checked `industrial-comic-style-study_v001.png` against the specs. It departs in seven ways: the weapon, Rivet drawn as a woman (gender is unspecified, ART-ID-06), ranged units and a field turret that the data doesn't have (ART-ID-07), the fortress, the gear view, the lane depth and the line weight. The findings are recorded in its prompt record and manifest notes. This is not the owner's review.
  - Fixed: `hero.rivet` is a real data ID (the validator now reads hero IDs from `heroes.json`), and the hyphenated file name is recorded as a naming exception. Validator and phase-progress checks pass.

### 2026-11-28 session 20 (Phase 01 item 1.7: Unity Android build, GB-012)
- **New engine-free `Gearbound.Baseline` assembly:** `DeviceBaseline.Run` replays random vectors, shop rolls, the mission_001 schedule, all 7 combat traces (every field and checkpoint) and all 5 workshop cases through the C# rules. It counts 36 checks; the Dart baseline counts 51 because it splits the same fixtures differently.
- **Editor:** new `DeviceBaselineTests` (passes from `shared/`, and a corrupted trace hash is reported as a failure, not thrown). Unity EditMode: **59/59** (`unity/artifacts/unity-editmode.xml`, fresh run; the relative results path resolves inside `unity/`, which is why session 19 saw an old report).
- **Android build:** `AndroidBaselineBuild.Build` bundles the shared fixtures as TextAssets, generates a one-object scene and builds an **IL2CPP APK for ARM64 + x86_64** with Unity's bundled SDK, NDK and JDK (no download). Batch build succeeded in about 6 minutes; the APK is 184 MB (two architectures, unstripped baseline build, not a size measurement).
- **On the Pixel 10 Pro XL emulator (x86_64):** installed and launched; logcat: `UNITY DEVICE BASELINE OK: 36 checks, 7 combat traces, 5 workshop cases` (1.18 s on the emulator, not a measurement). Screenshot `artifacts/unity-baseline-emulator.png` (not committed).
- **Project settings changed on purpose:** Android scripting backend IL2CPP, target architectures ARM64 + x86_64, application ID `com.gearbound.unitybaseline`.
- **Not verified:** the ARM64 slice on a physical phone (Phase 15.4); any Unity gameplay scene (GB-046).
- **Phase 01: 7/9.** Left: 1.9 `cmdline-tools` for a green `flutter doctor` (owner, Android Studio SDK Manager) and 1.8 iOS (needs macOS).

### 2026-11-28 session 19 (GB-056 output gear labels)
- Output gears now show their numeric tier, effective spawn rate per second, and target lane badge on the board. Selected-gear detail distinguishes infantry spawns from turret shots.
- Flutter analyze: no issues. Flutter tests: **183/183**; the workshop UI suite covers both portrait and landscape label data and existing phone/tablet overflow cases.
- Shared validation, reference rules, Flutter asset sync, combat traces, workshop cases and phase progress checks: all clean.
- Unity code was unchanged for GB-056. The existing EditMode report shows **57/57**; a fresh rerun stalled during Unity license initialization and produced no new report.
- Device legibility was not checked.

### 2026-11-28 session 18 (Android build and on-device baseline; Phase 00 complete)
- **Android SDK found:** the owner's Android Studio SDK is at `F:\Android\Sdk`, outside the default folder, which is why `flutter doctor` reported none. `flutter config --android-sdk F:\Android\Sdk`. The license was already accepted by the owner. `flutter doctor` still warns that `cmdline-tools` is missing and the license status is unknown.
- **Downloads (owner approved):** Gradle 9.3.1, AGP 9.1.0, Kotlin 2.4.0 and libraries, NDK 28.2.13676358, Android SDK Platform 35.
- **Build bug found and fixed:** the first build failed in `:shared_preferences_android:compileDebugKotlin` with "Could not close incremental caches". The plugin sources are in the pub cache on C: and the project builds on F:, and Kotlin's incremental caches cannot span drive roots. `android/gradle.properties` now sets `kotlin.incremental=false`.
- **`flutter build apk --debug`: succeeded.** Installed on the Pixel 10 Pro XL emulator (Android 17, API 37, x86_64); the app launched to the campaign route with no errors in logcat (screenshot `artifacts/emulator-launch.png`, not committed).
- **On-device baseline:** `integration_test/baseline_device_test.dart` replays the same 51 checks as `tool/baseline_check.dart` from fixtures bundled into the test (`shared_fixtures.g.dart`, generated, not committed), and boots the app. **Passed in debug** (`flutter test -d emulator-5554`) **and in profile/AOT** (`flutter drive --profile`, 29.1 MB APK).
- New dev dependencies, both from the Flutter SDK (no download): `integration_test` and `flutter_driver`. `flutter analyze`: no issues.
- **Phase 00: 10/10, complete.** The baseline is identical on the Dart VM, Windows AOT, and the Android emulator in debug and AOT.
- **Boot test strengthened after review:** the first version only checked that a `MaterialApp` existed. It now waits for the hub and asserts `CampaignHubScreen`, the "THE WASTELAND ROUTE" header, node 1 "The First Link" and its PLAY button. It passes in debug and profile.
- **Skipped frames:** Android's Choreographer logged "Skipped 87 frames" (first profile run) and "Skipped 79 frames" (second) during cold start, before any Dart test code runs. That points at app start-up on the emulator rather than the fixture replay, but it is not a measurement; real numbers need a phone (Phase 15.2).
- **Not verified:** a physical ARM64 phone (moved to Phase 15, item 15.4), performance on any device, and the Unity Android build.

### 2026-11-28 session 17 (Phase 00 re-verification, GB-061)
- **Toolchain:** Flutter 3.47.7 stable (framework `abaf9c5237`), Dart 3.13.5, Unity 6000.3.27f1, Python 3.14.6. `main` at `a34f9ed`. Android: `flutter doctor` still reports no Android SDK, no `adb` and no emulator images.
- **Baseline re-run:** Flutter analyze clean, Flutter tests **182/182**, Unity EditMode **57/57**. Validator, reference fixtures, asset sync, combat traces, workshop cases and phase progress: all clean.
- **Schemas enforced:** added `hero`, `campaign-route`, `currencies`, `ad-policy` and `progression-rewards` schemas, so all 11 schemas now cover 23 data files (13 of them `waves/*.json`). The validator checks each file against its schema with a built-in subset checker (no packages, so it still runs with `python -I`), and fails on any schema that describes no file. Proven by 7 deliberate corruptions, each rejected with a precise path: hero health 0, an unknown enemy field, lane 3, `adFreeFirstMissions` 2 (policy needs at least 3), a string `premium`, a route node without `waveIds`, and a boolean tier. All current data passed unchanged.
- **AOT determinism:** `flutter/tool/baseline_check.dart` replays 51 checks: random vectors, shop rolls, the mission_001 schedule, all 7 combat traces with every checkpoint, and all 5 workshop cases. It passes on the Dart VM and as an **AOT-compiled Windows x64 binary** (`dart compile exe`), the same compilation mode release and phone builds use.
- **Phase 00:** 9 of 10 checklist items done. **Not verified:** the baseline on an ARM64 Android device. That needs the owner to install a user-profile Android SDK and accept its licenses (Phase 01).

### 2026-11-28 session 16 (phase checklist, GB-060)
- Added the Kiro spec under `.kiro/`: steering (`product.md`, `tech.md`, `structure.md`), and in `specs/gearbound-production/` the `requirements.md` (one EARS requirement per phase), `design.md` and `tasks.md`.
- `tasks.md` has **116 sub-tasks across 19 phases; 43 are ticked (37%)**. Every tick is backed by a test, fixture or document already recorded in this ledger; device, art-approval and account-dependent items stay open and say what blocks them.
- `tools/build/phase_progress.py --check` passes. It fails when the table is stale, a phase box disagrees with its sub-tasks, or numbering drifts.
- Roadmap gates updated: **G1 met in Flutter** with the Android blocker documented; G5 partial with specifics.
- No code or game data changed in this session; the last test results (Flutter 182/182, Unity 57/57) stand.

### 2026-11-28 session 15 (campaign route migration, GB-024)
- Flutter analyze: no issues. Flutter tests: **182/182** (4 new in `route_migration_test.dart`). Unity EditMode: **57/57** (2 new `RouteMissionTests`: every route node builds through `WaveDirector`, and the two late archetypes keep their stats).
- **Data:** `shared/waves/` gains `copperwash_02`-`05`, `ironwood_01`-`05`, `sunken_01`-`02` (one wave each), and `campaign_route.json` lists all 12 nodes. New archetypes in `enemies.json`: `raider.skirmisher`, `raider.dasher`, `ironwood.raider`, `ironwood.lancer`, `ironwood.warden`, `sunken.reaver`, `sunken.tidebreaker`.
- **Balance review** (headless, 10 000 mm field, starter core and press plus: nothing / one side press / both side presses / both plus a booster):

  | Node | Spawns vs old script | Outcome and fortress, all 4 builds |
  |---|---|---|
  | copperwash-02, -03, -04 | identical | identical |
  | copperwash-05 | basic raiders 34→32 HP and 58→60 speed; the late runner is a standard Rustrunner; **Scrapmaw now telegraphs and cleaves** | identical (clear times within 6 ticks) |
  | ironwood-01 to -04 | region archetypes instead of per-level formula stats; ironwood-02 adds 2 runners, -04 a bruiser | identical (side-lane clears 22-405 ticks slower) |
  | ironwood-05, sunken-01, sunken-02 | identical | identical |

  The test pins all 44 node/build outcomes. The probe also showed that **extra enemies in the middle lane change nothing** for these builds, because the starter press and the hero hold it; side lanes carry all the pressure. GB-051 should use that when it designs multi-wave missions.
- Validator: now reads every `waves/*.json`, requires 12 unique route nodes and flags mission files no node uses. Asset sync copies the new files; drift check clean. Reference fixtures, combat traces and workshop cases: unchanged and clean.
- The scripted encounters stay in `encounters.dart` only as the test baseline; the game always passes shared content.
- **Not done:** nodes 2-12 are still single-wave (GB-051), and the 7 new archetypes have no art records in the asset manifest yet.

### 2026-11-27 session 14 (Unity workshop rules, GB-036 and GB-049)
- Flutter analyze: no issues. Flutter tests: **178/178** (3 new fixture tests). Unity EditMode: **55/55** (5 new `WorkshopFixtureTests`).
- **New shared fixture** `workshop_cases.json`, written by `flutter/tool/workshop_cases.dart`: six `mixSeed32` vectors and five scripted sessions (place/merge/sell/undo, drag move and merge, reroll escalation and running out of scrap, lock and intermission with a duplicate wave reward, turret lanes and sale). **The C# port reproduces every step**: results, scrap, offers, hand, selection, rerolls, lock state and every board gear's ID, tier, lane and interval.
- The expected values come from the Dart controller, so this proves the two engines agree, not that the rules are right; the rules themselves stay covered by the existing Dart workshop tests.
- **Bug found while porting:** Dart pushed an undo entry before a merge and kept it when `GearBoard.merge` refused, so a later undo would have been a no-op step. Both engines now drop the entry.
- The C# workshop compiles under Mono `mcs` too (nullable tuples and tuple `==` were rewritten for it).
- Validator, reference fixtures, asset sync, combat traces and the new workshop check: clean.
- **Not ported:** checkpoint save/restore (`toJson`/`restore`) and any Unity UI (GB-046).

### 2026-11-27 session 13 (turret projectiles, GB-037)
- Flutter analyze: no issues. Flutter tests: **175/175**. Unity EditMode: **50/50** (6 new `ProjectileTests`).
- Both engines get rule tests: a hit on the nearest enemy in the lane with armor, other lanes ignored, removal at the field end, the cap refusing shots, powered and unpowered turrets, a capped turret holding, and the Spark Turret loading its projectile and keeping it through merges. Flutter also checks that the workshop shop offers and places a turret and that checkpoints keep projectile fields.
- **Cross-engine parity:** new scenario `turret-side-lanes` (victory at tick 288, fortress 78) matches tick by tick in Dart and the C# generator. **The 6 existing hashes are unchanged.**
- **Opening balance re-measured** with turrets in the shop (500 seeds): a second press is offered in 416 openings and reachable within rerolls in 499 (guards: 400 and 495). A turret is offered in 33 openings.
- **Not verified:** turret strength feel on a device, and projectile rendering beyond the widget smoke tests.

### 2026-11-27 session 12 (boss telegraphs)
- Flutter analyze: no issues. Flutter tests: **169/169**. Unity EditMode: **44/44**. Both engines get rule tests: timing, dodge, cleave, a winding-up attacker holding position, validation, and Scrapmaw loading its new fields. Flutter adds a telegraph render test.
- **Intentional trace change, re-proven:**
  - The three scenarios without Scrapmaw kept identical hashes.
  - The two boss scenarios changed because Scrapmaw now telegraphs and cleaves. They were regenerated from the C# reference, and **Dart reproduces them independently, tick for tick**.
  - New scenario `boss-cleave-crowded-lane` (6 total): a defeat, because one lane is over-stacked and the side lanes are open.
- **The asset drift test caught** that the Flutter copy of `enemies.json` was stale after the edit; it was re-synced.
- `COMBAT_ENGINE.md` was rewritten to match the code. The old version claimed a hero recovery timer and critical rolls that don't exist.
- **Not verified:** whether the 18-tick (0.6 s) warning feels fair on a real device.

### 2026-11-27 session 11 (mission checkpoints)
- Flutter analyze: no issues. Flutter tests: **162/162**. `mission_checkpoint_test.dart` adds 9 tests:
  - snapshot round trip and rejection of corrupt input;
  - the restored shop continuing its exact RNG and keeping its claim keys;
  - `restoreCheckpoint` rejecting impossible values;
  - a mid-wave resume (paused, locked board, opening soldiers redeployed);
  - an intermission resume with no double reward;
  - victory clearing the checkpoint;
  - an invalid checkpoint being discarded;
  - the route card's Abandon.
- Validator, reference fixtures, asset sync and combat traces: clean. Unity EditMode: **not re-run** (no C# or shared data changed; last result 39/39).
- **Hardening:** a failed checkpoint read can no longer block the route screen. Checkpoints that no longer fit the game data are discarded rather than crashing.
- **Not verified:** an actual OS process kill on a device (the Android build is blocked, GB-038). The checkpoint is local only; there's no cloud save yet (Phase 12).

### 2026-11-27 session 10 (hero special)
- Flutter analyze: no issues. Flutter tests: **153/153**. Unity EditMode: **39/39** (4 new hero-special tests).
- **Cross-engine parity:** new combat scenario `boss-wave-hero-special` (the hero uses the special whenever ready; SP is part of that trace's hash) matches tick by tick in Dart and in the C# generator. **The 4 existing trace hashes are unchanged.** The special clears the boss wave at tick 385 versus 416 without it.
- Validator (now checks `heroes.json`), reference fixtures, asset sync and combat traces: clean.
- **Bug found:** the first SP bar used a text accessibility value ("0 of 100"). Flutter requires progress-bar semantics values to be numeric, so it would throw whenever accessibility semantics are active. The widget tests caught it; the bar now reports a percentage.
- **Not verified:** device feel and special balance in real play.

### 2026-11-27 session 9 (mission lifecycle)
- Flutter analyze: no issues. Flutter tests: **147/147**. `mission_lifecycle_test.dart` adds 9 tests: pause and resume, background during combat versus preparation, the stall cap (a 10 s stall becomes at most 8 ticks), Back before and during a mission, abandon with confirmation, rotation mid-combat, and victory recorded once.
- Validator, reference fixtures, asset sync and combat traces: clean. Unity EditMode: **not re-run** (no C# or shared data changed; last result 35/35).
- **Bugs found:**
  1. **Streak exploit:** system Back mid-battle left the screen without recording anything, so a losing player could keep their Overclock Streak. Back now opens the pause menu, and abandoning resets the streak.
  2. **Rotation paused the game and crashed in a widget test:** switching layouts disposed and rebuilt the Flame `GameWidget`, and Flame reports disposal as an app pause (`lifecycleStateChange(paused)`), which triggered `setState` while the tree was locked. Fixed with a `GlobalKey` on the game widget, so it moves instead of rebuilding, and by pausing on Flutter's `AppLifecycleListener.onHide` instead of Flame's hook.
  3. **No cap on catch-up:** after a stall, the loop fast-forwarded every missed tick in one frame. It is now capped at 0.25 s per frame.
- **Not done:** restoring a mission after the OS kills the app (GB-053), and device verification.

### 2026-11-27 session 8 (multi-wave missions)
- Flutter analyze: no issues. Flutter tests: **138/138**. Unity EditMode: **35/35** (adds 5 multi-wave tests). Validator, reference fixtures, asset sync and combat traces: clean, so the traces are unchanged and single-wave sessions behave exactly as before.
- **Design decisions made from measurements** (headless balance probes, later turned into tests):
  1. **Soldiers withdraw at each intermission**, while the hero and fortress damage stay. When soldiers carried over, every later wave was trivial (full fortress at any tuning).
  2. **The hero returns to the fortress line** at intermission, keeping health and lane, so each wave starts from the same position.
- **Bug found: shop RNG bias for small seeds.** Across seeds 1–500 there were only 5 distinct openings, and slot 0 was always the Ratchet Booster: xorshift32's first output for a small seed is tiny, and multiply-shift maps it to index 0. Fixed by deriving the workshop seed with murmur3 `fmix32` (`mixSeed32`). The shared `xorshift32-v1` contract and its fixtures are unchanged. Openings now offer a press 420/500 times, and a press is reachable within rerolls 499/500 times.
- **Balance of node 1** (`mission_balance_test.dart`):
  - The starter board with an idle hero loses wave 1.
  - One bought press plus moving the hero to the open lane wins wave 1 at 100.
  - Covering both side lanes clears all three waves at 100. Node 1 is gentle on purpose; a wave-3 sweep showed pressure is bursty (lanes hold or collapse) and was recorded for GB-051.
- **Test gap found:** the Flutter asset drift test listed files explicitly and missed the new mission, so a stale bundled copy passed. Fixed by adding it to the list (verified to fail on the stale copy first).
- **Not verified:** device play, and multi-wave feel or pacing with real players.

### 2026-11-27 session 7 (workshop drag and undo)
- Flutter analyze: no issues. Flutter tests: **120/120**. Adds 12 controller tests (move, merge-by-drag, core refusal, undo order, undo merge and sell, refund-spent refusal, no undo for reroll, hand-full refusal, lock, previews) and 2 widget tests, including a **real pointer drag through Flame's gesture system**.
- **Bugs found by the new tests:**
  1. Dropping a gear on the power core reported success and did nothing; it is now refused.
  2. The drag position ran ahead of the finger by the full delta, because Flame 1.38's `DragUpdateEvent.localEndPosition` double-counts the move. The view now accumulates `localDelta`. Only the pointer-level test caught this.
- Validator, reference fixtures, asset sync and combat traces: clean. Unity EditMode: **not re-run** (no C# or shared data changed; last result 30/30).
- **Not verified:** touch feel on a real device; the Android build is still blocked (GB-038).

### 2026-11-27 session 6 (art direction, roadmap, toolchain)
- `flutter doctor -v`: **Android toolchain not usable: "Unable to locate Android SDK".** The only SDK is Unity's bundled one, which has no `licenses/` folder and NDK 27.2 instead of the 28.2.13676358 that Flutter 3.47.7 requests (confirmed in the Flutter Gradle plugin source). No build was attempted and no license was accepted. See `TOOLCHAIN_REPORT.md`.
- Shared data validator: passes with the new asset manifest. It was also run against a scratch copy holding an "approved" asset with no evidence and an unknown owner: it **failed as intended** with 4 errors.
- Flutter analyze: no issues. Flutter tests: **106/106**. Reference fixtures, asset sync and combat traces: clean. Unity EditMode: **not re-run**, because no C# and no Unity-read data changed (last result 30/30, session 5).

### 2026-11-27 session 5 (workshop shop UI)
- Flutter analyze: no issues. Flutter tests: **106/106**. That adds 12 controller tests and 6 shop UI tests: the buy/place/sell/lock flow, fallback without shared content, tap-to-cell mapping, and overflow checks at three screen sizes. The 88 earlier tests pass unchanged after the module split.
- **The overflow tests found real layout bugs.** The workshop overflowed by 284 px in phone landscape and by 88 px on a small portrait phone. It is fixed with scrollable control areas.
- Unity EditMode: **30/30** (re-run because `gear_rules.json` changed). Shared data validator, reference fixtures, asset sync and combat traces: clean.
- **Not verified:** the shop has not been played on a real device or emulator, and drag-and-drop is not implemented (taps only).

### 2026-11-27 session 4 (audit + economy foundation)
- **Baseline at `931f875` before changes:** Unity 28/28. Flutter analyze clean. Flutter tests **1 failure**: assets differed from `shared/` only in line endings, caused by `core.autocrlf` with no `.gitattributes`. Fixed by adding `.gitattributes`; Flutter returned to 44/44.
- **After this session's work:** Unity EditMode **30/30** (adds ledger and ad-policy parity). Flutter analyze clean. Flutter tests **88/88** (44 before this session, plus wallet, migration, store, clock-guard and ad-policy tests). Validator, reference fixtures, asset sync and combat traces all clean.
- All 44 pre-existing Flutter tests still pass unchanged after `CampaignProgress` moved onto the ledger.
- **Not done:** no real ad or purchase SDK and no consent flow. `ad_policy.json` `enabled` is false. Mock providers report `isLive == false`.

### 2026-11-27 session 3 (combat parity, widget tests, shared assets)
- **Cross-engine combat parity (spec scenario 4): verified for 4 scenarios.** `tools/simulation/generate_combat_traces.ps1` compiles the Unity Core sources with Unity's bundled Mono and writes `combat_traces.json`. The Dart runner reproduces every per-tick FNV-1a trace hash, checkpoint and outcome exactly, covering 2 victories, 2 defeats, a boss wave, boosters, an unpowered gear and hero lane commands. Unity replays the same file in-editor.
- Unity EditMode: **passed, 28/28**. Flutter analyze: no issues. Flutter tests: **passed, 44/44** (adds 3 widget tests, 3 shared-content tests and 1 combat-parity test).
- The widget tests exercise the hub rewards card (Supply Log claim, star chest) and the workshop Vanguard toggle. That is test-harness rendering only; the UI is still not checked on a real device or emulator.
- Validator, `reference_rules.py --check`, `sync_flutter_shared.py --check` and `generate_combat_traces.ps1 -Check`: all pass.
- Unity Core no longer uses C# 8 switch expressions, so it compiles with both Unity's compiler and Mono `mcs`.

### 2026-11-27 session 2 (shared rules + gamification)
- Unity Test Framework EditMode: **passed, 27/27** (`artifacts/unity-editmode.xml`, Unity 6000.3.27f1 batchmode, ~26 s warm). It includes 7 shared-rule tests that replay the Python-generated fixtures. The first cold run passed 20/20 in 78 s; the earlier 120 s timeout was a tool limit, not a hang.
- One new Unity test initially failed in a useful way. On shared mission wave 1, a single press feeding lane 1 with an idle hero **loses**, because raiders in lanes 0 and 2 go unopposed. This is kept as an intended-pressure test, and covering lanes 0 and 2 wins.
- Flutter analyze: no issues. Flutter tests: **passed, 37/37** (adds 3 shared-rule parity tests and 9 gamification tests).
- `python -I tools/data-validation/validate_shared.py`: passed. `python -I tools/simulation/reference_rules.py --check`: fixtures up to date.
- **Not verified:** the new hub rewards card and workshop loadout bar have not been rendered on a device or emulator, and there are no widget tests for them yet.

### 2026-11-27 session 1
- Unity `projects verify`: passed, 48 files scanned, zero errors/warnings.
- Standalone C# runtime smoke checks: passed, 16 checks compiled and run using Unity's bundled Mono compiler/runtime.
- Unity Test Framework EditMode run: timed out after 120 seconds (superseded by session 2 above).
- Unity player build: not attempted.
- Flutter analysis: passed with no issues.
- Flutter tests: passed, 25 tests across gear network, gear output, combat simulation, battle-session outcomes, campaign unlocks, daily task resets, weekly score caps, save serialization, and authored encounter data.
- Flutter web build: not configured for this project.
- Android APK build: blocked by unaccepted NDK 28.2.13676358 SDK license in the only installed Android SDK; no license was accepted.
- iOS build: unavailable on this Windows host.
- Device performance: not measured.

## Decisions
- Initial production project uses Unity 6.3 LTS as the reference engine.
- Cross-engine determinism will be defined in shared fixtures after the core simulation contract stabilizes.
- Reference study currently relies on official store descriptions and linked public gameplay pages; no screenshot capture or hands-on install was available during this workspace audit.
- The Unity CLI 1.0.1 self-update check could not reach Unity's public CDN. The CLI reports 1.1.0 is available, but its notification explicitly requires user approval before updating.
- Flame 1.38.2 is resolved in the Flutter app and its current `FlameGame`, `World`, `CameraComponent`, and `GameWidget` APIs compile under Flutter analysis.
- Flutter UI wiring now starts the first wave, shows current phase/enemy count, locks workshop edits during combat, and allows the hero to change lanes.
- Flutter Android packaging works since session 18 with the owner's Android Studio SDK (`F:\Android\Sdk`, licenses accepted by the owner, never by the agent); debug and profile APKs run on the Pixel 10 Pro XL emulator. iOS packaging requires a macOS host. A Windows desktop debug runner (`flutter/windows/`, GB-059) is used for local review; it needs Windows Developer Mode, which the owner enabled on 2026-11-28.
- Work is merged through PRs; `main` is at `a34f9ed` after PR #13. Uncommitted work is listed under Current milestone.
- Shared JSON is loaded in Unity through a small dependency-free reader (`SharedJson.cs`), not a package, which keeps `Gearbound.Core` engine-independent.
- Flutter now bundles runtime shared JSON under `flutter/assets/shared` (synced by `tools/build/sync_flutter_shared.py`; a test fails on drift). Route node `copperwash-01` loads its wave from `shared/missions/campaign_route.json` → `mission_001.json` `wave.1`, with a test showing the spawns are identical to the old script. Since GB-024 (session 15) all 12 nodes load shared missions; the old scripts in `encounters.dart` remain only as a test baseline.
- Gamification is earn-only and offline: see `docs/GAMIFICATION_AND_EVENTS.md`.
- Campaign and Scrapstorm state save locally through `shared_preferences`; balance playtests, widget-level interaction tests, and mobile-device validation are still outstanding.
Phase 04 source art update (2026-12-01): assets-source/phase04_gallery.html indexes the concept sources. Five ImageGen PNG studies cover map, HUD/shop, victory, materials and combat effects. The gear review source supplied 15 editable SVG tier studies and 11 overlay exports. Asset approval and runtime validation remain open.
Phase 04 art revision: victory v002 follows the selected Rivet mood-board reference. Material sheet v004 depicts gold mechanical energy. Five isolated VFX strips have editable SVG and transparent PNG sources. Each strip has three 128 px frames ordered onset, peak, release. Dimensions and per-frame alpha checked. Live timing and phone review remain open.

### 2026-12-01 Phase 4 combat effect follow-up
- The isolated ART-B renderer now recognizes projectile removals caused by a hit and plays the matching three-frame impact strip at the projectile lane and hit position. The effect remains inside the rendering layer and does not change simulation rules.
- Dart analysis passed for flutter/lib/game/gearbound_game.dart. The Android build did not finish within the available run and was stopped. No updated emulator capture was recorded.

### 2026-12-01 ART-B character and combat effect integration
- Added review-only Rivet idle, run and attack renders, selected from the hero's simulation state, plus deployment, melee-hit, projectile-impact and enemy-defeat strips selected from combat events. These assets remain review concepts; they are not production-approved art.
- Added the four source PNG strips to the Flutter ART-B review bundle. The ADB daemon failed to start (`could not read ok from ADB Server`), so no physical-phone reading or new runtime capture was possible. Latest analyzer/build validation is still pending.
- Owner approval to proceed with ART-B does not substitute for the recorded device measurement. Phase 04 remains 11/12 and task 4.12 stays open until the latest build is exercised in-engine and the phone reading is recorded.

### 2026-12-01 ART-B emulator validation
- Fixed the VFX asset-name interpolation caught by direct Dart analysis. `dart format` and full Flutter analysis pass. The Android debug APK builds successfully, installs on `sdk_gphone16k_x86_64`, and runs the isolated live Copperwash mission without a captured Flutter asset-load error.
- Portrait capture at tick 76 and a landscape live capture at tick 29 show the Rivet sprite over the Copperwash battlefield with the adaptive HUD. The emulator's native profile is 1344×2992 at 480 dpi; landscape used a 2992×1344 display override. The brief VFX events have not yet been individually caught in a frame capture.
- The connected device is an x86_64 emulator, not a physical ARM64 phone. No phone performance measurement was taken; task 4.12 remains open and Phase 04 remains 11/12 (66/126 overall).

### 2026-12-01 ART-B combat feedback capture
- Captured `docs/evidence/phase04/artb-combat-crit-feedback-emulator.png` from the live Copperwash mission on the Android 17 x86_64 emulator (Wave 1, tick 62). It visibly records the transient `CRIT ×2` combat-feedback callout alongside active actors and the live HUD. This is emulator review evidence only; it is not a physical-device performance reading or ART-B approval.
- A physical ARM64 handset remains unavailable. Task 4.12 remains open; Phase 04 remains 11/12.

### 2026-12-01 ART-B layered Copperwash runtime integration
- Replaced the review mission's flattened Copperwash backdrop with the seven review-only terrain layers and six positioned props used by the terrain study. The simulation, actor rendering and combat rules are unchanged.
- Dart analysis passed and the Android debug APK built, installed and launched on the Android 17/API 37 x86_64 emulator. `artb-layered-battlefield-portrait.png` captures the live portrait mission at Wave 1, tick 81. `artb-layered-battlefield-landscape.png` captures the mission in landscape after that run reached defeat. Both show the layered environment integrated with the mission HUD and actors.
- These concept-art emulator captures do not establish phone performance, production asset approval or ART-B sign-off. The readiness matrix remains 0/14 accepted; task 4.12 remains open pending the complete review and a physical ARM64 phone reading. Phase 04 remains 11/12.

### 2026-12-02 Phase 04 concept gap fill
- Generated three review-only concept boards: Wayfarer operational/producing/damaged state comparisons, Copperwash route map v002 with five empty node sockets, and paired workshop/shop plus battle HUD mockups. Full prompts and reference provenance are saved beside the images; all three records are `concept` in `shared/art/asset_manifest.json`.
- No production assets were generated. Phase 05 remains gated by ART-B. Rigged character parts and animation sources, production gear and fortress layers, final screen UI, runtime state overlays and mobile performance evidence remain unproduced or unvalidated. Phase 04 stays 11/12 and ART-B readiness remains 0/14 accepted.

### 2026-12-02 ART-B device compatibility check
- Reached the ART-B review screen and opened its isolated live-mission route on the existing Android 17 x86_64 emulator. The earlier install was from Dec 1; its unprepared Scrapmaw run ended in defeat, so it is not evidence for the latest character/VFX integration or a benchmark pass.
- The available Dec 2 profile APK contains `lib/arm64-v8a/libflutter.so` only. Installing it on the x86_64 emulator failed at launch with `UnsatisfiedLinkError` (`EM_AARCH64` vs `EM_X86_64`). The x86_64-capable debug APK was restored and the app activity launched again. `adb devices -l` lists only `emulator-5554`; the Xiaomi 14 is not currently attached.
- Flutter CLI startup produced no output and was stopped, so no fresh APK build or new source validation was completed. No physical-phone performance reading or accepted 14-element ART-B review was made. Task 4.12 remains unchecked, Phase 04 stays 11/12, ART-B readiness stays 0/14, and Phase 05 remains gated.

### 2026-12-02 Xiaomi 14 profile launch
- The Xiaomi 14 (`23127PN0CG`, Android 16, ARM64, 1200×2670 at 480 dpi) reconnected. The existing 52.7 MB profile APK installed successfully and launched the campaign hub. The home-screen capture is `docs/evidence/phase04/xiaomi14-artb-profile-home-2026-12-02.png`.
- A short home-screen-only sample reported 221,616 KiB total PSS and 360,472 KiB RSS, battery 97% and charging, thermal status 0. CPU sensor values ranged 68.6–89.9 °C in that snapshot. Raw details: `docs/evidence/phase04/xiaomi14-artb-profile-home-reading-2026-12-02.txt`. This is not a gameplay frame-rate or sustained thermal reading.
- The ART-B review entry is visible in `docs/evidence/phase04/xiaomi14-artb-review-entry-home-2026-12-02.png`, but ADB tap and swipe injections did not open it. No live benchmark scene or gameplay performance sample was captured. Phase 04 stays 11/12; ART-B remains 0/14 accepted, task 4.12 remains unchecked and Phase 05 remains gated. Continue after the review entry is opened on the phone or touch injection works.

### 2026-12-02 Xiaomi 14 ART-B responsive layout pass
- Built a fresh Flutter profile APK, installed and launched it on the Xiaomi 14, then opened the ART-B review and isolated Scrapmaw preparation route with hardware keyboard navigation. Fresh physical captures record the review page, mission picker, and Scrapmaw prep in portrait and landscape under `docs/evidence/phase04/`.
- The device review exposed crowded tier/rate labels on the 5×5 gear board, a clipped Raider counter, and compressed shop offers in the narrow landscape rail. Updated the workshop to size the landscape controls rail to the available width, stack narrow shop offers into readable rows, shorten the Raider label, and separate lane, tier and output rate chips. `dart format`, targeted `dart analyze` on both changed files, and `flutter build apk --profile --no-pub` completed successfully; the profile build was installed and launched on the phone.
- The fresh portrait and landscape prep screenshots show the updated labels and readable offers. The short landscape viewport exposes two full offers and part of the third until the controls rail is scrolled; the controls remain in a scroll view. Evidence is prep-screen UI review, not live combat or performance validation. ADB subsequently failed to start, so this pass has no new memory, frame-time, or thermal sample. The prior home-only snapshot remains the only Xiaomi reading.
- ART-B review text explicitly labels the image preview as flattened concepts and keeps artwork, layer integration, technical review and device reading open. No element was accepted: ART-B remains 0/14, Phase 04 remains 11/12 and Phase 05 remains gated.

### 2026-12-02 Xiaomi 14 prep-screen device snapshot
- Restarted the local ADB server and reconnected to the authorized Xiaomi 14. The app remained on the isolated Scrapmaw preparation screen; a fresh capture is `docs/evidence/phase04/xiaomi14-artb-current-screen-2026-12-02.png` and the raw snapshot is `docs/evidence/phase04/xiaomi14-artb-prep-device-reading-2026-12-02.txt`.
- A short, idle preparation-screen snapshot measured 246,965 KiB PSS, 348,240 KiB RSS and 89,432 KiB EGL mtrack; thermal status was 0, battery was 100%/charging at 37.9 °C and skin temperature was 40.92 °C. After clearing graphics stats, the idle screen rendered zero additional frames over the 20-second interval. This is not active-game FPS or a sustained thermal measurement.
- ADB touch/key events and both UIAutomator accessibility-node and coordinate clicks did not activate the visible shop button. The accessibility hierarchy exposes it as clickable/focusable, but the mission remains unstarted. No gameplay frame-time result, active-combat screenshot, or 10-minute device run was collected. ART-B remains 0/14 accepted; 4.12 remains unchecked, Phase 04 stays 11/12 and Phase 05 remains gated.

### 2026-12-02 Xiaomi security-input retry
- The owner enabled Developer options → USB debugging (Security settings); the toggle was visibly on. After restarting ADB, keyboard navigation successfully reopened the ART-B review and isolated Scrapmaw prep route. The re-entry capture is `docs/evidence/phase04/xiaomi14-artb-scrapmaw-after-security-2026-12-02.png`.
- Touch injection on the ART-B home entry and Rivetguard offer still did not change screens or battle scrap; UIAutomator located the offer but its click action failed. The scene remains at prep with 12 battle scrap and no placed unit. No combat FPS, active-combat capture or new performance sample was produced; ART-B remains 0/14 and task 4.12 remains open.

### 2026-12-02 ART-B readiness matrix refresh
- Added `assets-source/style-bible/artb_readiness_review_v002.html` to replace the stale “benchmark scene not assembled” message with current Flutter prototype evidence, Xiaomi portrait/landscape prep captures, the prep-only device reading and the unresolved input limitation. Kept all 14 acceptance rows open and linked the new page from the asset inventory, phase roadmap and Phase 04 review hub.
- This documentation refresh does not validate or approve an asset, produce live-combat phone evidence, or advance Phase 04. Task 4.12 remains unchecked, Phase 04 stays 11/12 and Phase 05 stays gated.
### 2026-12-03 Session 124 — Phase 05.1 Rivet rig and animation metadata
- Added provisional engine-neutral Rivet rig metadata: a near/far bone hierarchy, part-to-bone and atlas-cell assignments, draw ordering, sockets, attachment rules and extreme-pose validation checklist. Added a P0 clip catalog for idle, walk, lane transition, light attack, hit, Wrench Quake, death and victory using the fixed 30 Hz clock and existing combat state/command APIs.
- Added schemas for both shared files and registered them in `tools/data-validation/validate_shared.py`. Updated the rigging and animation guides with first-pass assumptions and limitations.
- This is metadata/preproduction only. The generated PNGs are concept atlases rather than registered transparent part exports; pivots are null, all parts are unfitted, and the pose rotations are rough rest-relative guides without interpolation curves or runtime playback. There is no Unreal articulated preview or event-time synchronization. Wrench Quake damage resolves one tick after command acceptance; a longer pre-impact wind-up would change simulation timing and needs a parity decision. No validation command or build was run in this session. Phase 05.1 stays unchecked; 5.2–5.9 are not started.
- Phase gate context: Phase 04.12 is checked in the task tracker following the owner's 2026-12-03 approval of the Unreal portrait ART-B and Xiaomi 14 reading (session 123). The ART-B limitations recorded under task 4.12 carry forward.

### 2026-12-03 Session 125 — Phase 05.1 pose guides
- Expanded `shared/art/animation_catalog.json` with rough rest-relative rotation and offset guides for every named Rivet P0 pose. Added schema coverage for the pose library and documented that Wrench Quake resolves damage on the tick after command acceptance, leaving no meaningful gameplay wind-up.
- JSON files and schemas parse, and `git diff --check` passes. The shared-data validator, Unreal build, and device review were not run. Pose values and pivots are still unvalidated; Phase 05.1 remains open.

### 2026-12-03 Session 126 — Phase 05.1 simulation presentation events
- Added `BattlePresentationEvent` records to the engine-independent core and a drain API. The core emits tick-stamped wave start/spawn/clear, attack start, hit, defeat, hero lane-change, special queue/impact, victory and defeat events. `CombatSimulation` supplies stable attack-start and area-damage target lists; events are output-only and do not feed back into combat decisions.
- Updated the animation specification and catalog bindings to name these events. Runtime animation playback is not connected. The Unreal Editor build is pending; no test or parity suite was run for this change. Phase 05.1 remains open.

### 2026-12-03 Session 127 — Unreal build mutex
- Tried the documented Unreal Editor build. `Build.bat` reported that another script was already running and waited at `-WaitMutex`; no local UnrealBuildTool, MSBuild or dotnet process was visible. Stopped this waiting invocation without terminating another process. The C++ change is therefore uncompiled; retry after the existing Unreal build releases the mutex. No tests were run.

### 2026-12-03 Session 128 — Phase 05.2 gear and board source pack
- Added a repeatable source packager at `tools/art/build_phase05_gear_sources.py`. It packages 15 reviewed gear variants as editable SVG masters with explicit layer IDs and code-driven tier slots, exports 120 isolated SVG component layers, and packages all 11 reviewed state overlays. The review records remain `approved_concept`; no production-approved status was assigned.
- Authored 9 board SVG components (including a recessed cell, port and selection cues, drag ghost, shop card, cost badge, reroll/sell/undo controls) and added the offline gallery `assets-source/gears/gear_source_pack_review_v001.html`. Updated manifest source paths and added component/board records.
- Parsed all 155 generated SVG sources as XML, confirmed all 155 gear/board manifest source paths exist, found no baked tier text in the 15 masters, and `git diff --check` passes. The gear readability, board layout, runtime export and Unreal integration have not been reviewed; GB-043 and Phase 05.2 remain open. No tests or build were run for this art task.

### 2026-12-03 Session 129 — Phase 05.8 projection metadata (partial)
- Added the shared integer projection contract and schema, Flutter and Unreal C++ projectors, and a generator plus shared golden fixture for projected points, scales and draw sorting. Registered the C++ fixture replay as `ProjectionCases` and corrected the Flutter source note to describe the unrun parity check accurately.
- GB-064 remains open: neither the Dart fixture check nor Unreal C++ parity check was run; screen integration and `ui_tokens.json` are not done. The new Unreal source remains uncompiled because the editor build was blocked on the build mutex.

### 2026-12-03 Session 130 — Unreal battlefield projection integration (partial)
- Unreal battle state now loads the shared projection JSON, validates that all three combat lanes are present, and derives lane position, ground scale, and card order from the shared projection contract. The Unreal runtime staging script now includes `art/projection.json`.
- `git diff --check` passed. The Unreal runtime staging check, Unreal build, and projection parity suites were not run. GB-064 remains open; UI integration and `ui_tokens.json` remain.

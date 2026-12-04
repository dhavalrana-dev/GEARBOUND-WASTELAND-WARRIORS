# Implementation Plan

Phase-wise checklist for GEARBOUND: Wasteland Warriors. Each phase task maps to `docs/PHASE_ROADMAP.md`, each sub-task names its backlog ID (`docs/TASK_BACKLOG.md`), and `_Requirements_` points to `requirements.md`.

**Tick a box only when its evidence exists:** a passing test, a fixture, a recorded build or an owner approval, written down in `docs/DEVELOPMENT_STATUS.md`. A phase box is ticked only when every sub-task under it is ticked. Blocked items say who or what they wait on.

After changing any box, update the progress table and run `python -I tools/build/phase_progress.py --check`.

## Progress

<!-- progress:start -->
| Phase | Name | Done | Progress |
|---|---|---|---|
| 00 | Repository and simulation foundation | 10/10 | 100% |
| 01 | Toolchain and build readiness | 7/9 | 77% |
| 02 | Complete mechanical workshop | 12/13 | 92% |
| 03 | Combat and multi-wave mission flow | 10/12 | 83% |
| 04 | Visual preproduction | 12/12 | 100% |
| 05 | Production vertical slice | 1/9 | 11% |
| 06 | Unreal target and Flutter prototype parity | 7/11 | 63% |
| 07 | Campaign content | 4/13 | 30% |
| 08 | Expanded gamification | 2/15 | 13% |
| 09 | LiveOps and rotating events | 1/3 | 33% |
| 10 | Economy and persistence hardening | 3/5 | 60% |
| 11 | Advertising integration | 2/6 | 33% |
| 12 | Backend and cloud services | 0/3 | 0% |
| 13 | In-app purchases | 0/4 | 0% |
| 14 | Audio, onboarding and accessibility | 1/4 | 25% |
| 15 | Performance and QA | 0/4 | 0% |
| 16 | Closed testing and soft launch | 0/3 | 0% |
| 17 | Commercial release | 0/3 | 0% |
| 18 | Post-launch operations | 0/2 | 0% |
| **All** | | **72/141** | **51%** |
<!-- progress:end -->

Historical verification (session 101): Unity EditMode 72/72; Dart workshop fixtures pass; VM/AOT baselines 58/58; shared-data, reference-rule, asset-sync, combat-trace and phase-progress checks pass. Flutter 199/199 and analysis clean were recorded in session 100. These Unity results are legacy migration evidence, not Unreal acceptance. Engine switch recorded 2026-12-02; UE 5.8.4 is installed at `D:\Epic Games\UE_5.8`, the editor target builds with `Gearbound.Core.*` automation passing (session 119), and the Android ASTC Development APK built successfully using standalone JDK 21 (session 123). The Xiaomi 14 launch is recorded in session 121b; no performance metrics were taken. Current checklist count is recalculated below.

## Tasks

- [x] 0. Phase 00 — Repository and simulation foundation
  - [x] 0.1 Fixed 30 Hz ticks, stable IDs and seeded `xorshift32-v1` randomness in both engines (GB-016)
    - Evidence: `random_vectors.json` replayed by `SharedRulesTests` and `shared_rules_test.dart`
  - [x] 0.2 5×5 board with reciprocal ports, graph power, rotation parity, jam and conflict rules, booster cap (GB-004)
  - [x] 0.3 Merge and capped output clocks with a pending spawn (GB-004, GB-005)
  - [x] 0.4 Three-lane combat and `BattleSession` connected to gear outputs (GB-006, GB-007)
  - [x] 0.5 Versioned schemas for every runtime data file, enforced by the validator, plus Python reference fixtures (GB-003, GB-019, GB-061)
    - Evidence: `validate_shared.py` checks 23 files against 11 schemas; 7 deliberate corruptions rejected (session 17)
  - [x] 0.6 Cross-engine combat traces, 7 scenarios matching tick for tick (GB-022)
  - [x] 0.7 Repository audit and LF pinning in `.gitattributes` (GB-026)
  - [x] 0.8 Flutter parity runtime reproducing every shared fixture (GB-010)
  - [x] 0.9 Baseline replayed in ahead-of-time compiled Dart, as release builds run it (GB-061)
    - Evidence: `tool/baseline_check.dart` gives the same 51 results on the VM and as an AOT Windows x64 binary (session 17)
  - [x] 0.10 Baseline re-verified on Android, in debug and AOT (profile) builds (GB-061)
    - Evidence: `integration_test/baseline_device_test.dart` on the Pixel 10 Pro XL emulator (Android 17, API 37, x86_64): 51/51 checks and the app boots, in `flutter test` (debug) and `flutter drive --profile` (AOT). Logs: `artifacts/device-baseline-*.log` (session 18)
    - A physical ARM64 phone is tracked in Phase 15 (item 15.4)
  - _Requirements: 0_

- [ ] 1. Phase 01 — Toolchain and build readiness
  - [x] 1.1 Android toolchain diagnosed and options written up in `docs/TOOLCHAIN_REPORT.md` (GB-038)
  - [x] 1.2 Unity EditMode tests run in batch mode
  - [x] 1.3 Flutter `pub get`, `analyze` and `test` run clean
  - [x] 1.4 Windows desktop debug runner for local review (GB-059)
  - [x] 1.5 User-profile Android SDK installed and its licenses accepted
    - Evidence: the owner's Android Studio SDK at `F:\Android\Sdk` with `licenses/android-sdk-license`; Flutter pointed at it with `flutter config --android-sdk` (session 18)
  - [x] 1.6 Debug APK built and installed on a device or emulator (GB-038)
    - Evidence: `flutter build apk --debug` succeeded; installed and launched on the Pixel 10 Pro XL emulator to the campaign route, no errors in logcat (session 18)
  - [ ] 1.9 `flutter doctor` fully green for Android
    - Remaining warnings: `cmdline-tools` missing and license status unknown; install the command-line tools from Android Studio's SDK Manager (owner)
  - [x] 1.7 Unity Android build target set and a test scene running on a device (GB-012)
    - Evidence: `AndroidBaselineBuild.Build` builds an IL2CPP APK (ARM64 + x86_64) from a generated baseline scene; on the Pixel 10 Pro XL emulator (x86_64) it logs "UNITY DEVICE BASELINE OK: 36 checks, 7 combat traces, 5 workshop cases" (session 20). A physical ARM64 phone stays with 15.4
  - [ ] 1.8 iOS build on a macOS host with signing
    - Needs macOS and Xcode; Windows cannot build iOS
  - _Requirements: 1_

- [ ] 2. Phase 02 — Complete mechanical workshop
  - [x] 2.1 Shop with three offers, buy, reroll, and insufficient-funds and sold-out states (GB-030)
  - [x] 2.2 Tap and drag placement with a ghost and a powered/unpowered/invalid preview (GB-039)
  - [x] 2.3 Merge, sell, cancel, move and undo for place, move, merge and sell (GB-030, GB-039)
  - [x] 2.4 Mission-scoped battle scrap through the ledger (GB-030)
  - [x] 2.5 Feature modules: `features/campaign`, `features/workshop`, `design_system` (GB-031)
  - [x] 2.6 Unity workshop rules matching Flutter through `workshop_cases.json` (GB-036, GB-049)
  - [x] 2.7 Spark Turret sold and placeable (GB-037)
  - [x] 2.8 Numeric tier, spawn rate and lane marker on output gears (GB-056)
    - Evidence: Flutter workshop UI tests verify tier/rate and lane labels in portrait and landscape board layouts; full suite 183/183 (session 19)
  - [x] 2.9 Offer locking UI (GB-065)
    - Evidence: hold/release toggle on each shop card (lock icon + HOLD/HELD label, tooltip); held offers survive rerolls and the next wave's shop, clear when bought, and a reroll with every slot held is refused without charge (`allHeld`). Same rule in Dart and C#; new `offer-holds` case in `workshop_cases.json` replayed by both; checkpoints carry `held` and older ones restore with none. Flutter 187/187, Unity EditMode 61/61, baseline 52 checks on VM and AOT (session 23). Not checked on a device
  - [x] 2.10 Rotation and a conflict explanation
    - Evidence (session 101): `drive.coupler` has north/south-only ports; Flutter provides selected-gear clockwise rotation and undo, while selection feedback explains inactive unpowered, jammed and multi-core-conflicted components. The shared `partial-port-rotation` fixture records board/network state before rotation, after rotation and after undo. Fresh Unity EditMode replay passed 72/72, including all 8 workshop cases and the device baseline; Flutter fixture/UI verification is recorded in session 100. Pixel_10_Pro_XL emulator touch exercise placed the coupler, rotated it to powered, and undid the placement; captures are local under `artifacts/`.
  - [x] 2.11 Port workshop checkpoint save and restore to Unity (GB-066)
    - Evidence: C# `WorkshopController.ToJson`/`Restore` and `Wallet.ToJson`/`FromJson` use the Flutter JSON format; new `checkpoint-resume` case in `workshop_cases.json` stores Dart's checkpoint JSON at 3 steps, C# must produce structurally equal JSON and then resume from Dart's copy for the rest of the script. Unity EditMode 63/63, Flutter 187/187, baseline 53 checks on VM and AOT (session 24). The board and battle-session parts of `MissionSnapshot` stay Flutter-only until the Unity client (GB-046)
  - [x] 2.12 Opening-shop edge case decision: 1 of 500 seeds (GB-050)
    - Decision (session 100): do not add a second-press guarantee. The independent reference-rule audit found infantry in 416/500 openings and an affordable second press in 499/500 after rerolls (above the 400/495 guards). Seed 198 is the single exception: its three affordable rerolls show no infantry; the starter press remains available, so keep the shop's existing offer variety rather than force another press.
  - [ ] 2.13 Touch check on a device
    - Partial emulator evidence (session 101): on the Pixel_10_Pro_XL Android 17/API 37 AVD, direct taps bought an offer, placed and selected the coupler, rotated it, exercised undo, and started a wave; the app visibly responded to each action. No physical Android device was connected. Keep this unchecked until the workshop touch flow is checked on a physical phone.
  - _Requirements: 2_

- [ ] 3. Phase 03 — Combat and multi-wave mission flow
  - [x] 3.1 Battle states with multi-wave intermission, wave rewards and rebuild (GB-025)
  - [x] 3.2 Hero lane commands and the Wrench Quake SP special as a validated command (GB-055)
  - [x] 3.3 Boss wind-up and cleave telegraphs, dodgeable by leaving the lane (GB-058)
  - [x] 3.4 Turret projectiles with a 24-shot cap (GB-037)
  - [x] 3.5 Pause, background auto-pause, Back to the pause menu, rotation and a catch-up cap (GB-052)
  - [x] 3.6 Wave-boundary mission checkpoints that survive an app kill (GB-053)
  - [x] 3.7 Status effects, knockback and stun
    - Evidence: shared Wrench Quake values (350 mm knockback, 15-tick stun); both engines push living targets away from Rivet, clamp to the field, suppress movement/attacks while stunned, and preserve attack cooldown; tests cover shared-data parity, displacement, exact stun duration and resumed attacks. `boss-wave-hero-special` regenerated and matched by Dart. Flutter tests 194/194, analyze clean; Unity EditMode 57/57; VM and AOT baseline 55/55; validator, reference fixtures, asset sync, trace check and workshop cases pass (session 27). Broader effect types can be authored in later combat content.
  - [x] 3.8 Hero recovery after a knockout (GB-067)
    - Evidence: `heroes.json` `recovery` (300 ticks, 50% health) in schema and both engines with parity tests; revive after exactly `ticks`, intermission revive, checkpoint restart; new trace `hero-knockout-recovery` (down at 248, back at 548, victory at 656) matches in C# and Dart, older 7 hashes unchanged; HUD countdown. Flutter 193/193, Unity EditMode 67/67, baseline 55 checks on VM and AOT (session 25). Current content never knocks the hero out (probe noted in COMBAT_ENGINE.md)
  - [x] 3.9 Evaluate further hero actions: dash, heavy attack, auto-attack (GB-069)
    - Evidence: `docs/HERO_ACTION_EVALUATION.md` compares player value, overlap, input/balance cost and records the slice decision. Keep lane shift + assisted auto-attack + Wrench Quake; defer dash/heavy attack until authored encounter evidence justifies them (session 28).
  - [x] 3.10 Critical hits and other random rolls through `SeededRandom`, with new traces (GB-070)
    - Evidence: critical chance (10%) and damage multiplier (2×) are shared/schema-validated; each scheduled attack and projectile hit rolls once in target-ID then attacker-ID order, and fortress hits use the same rule. Wave RNG seed derives from the persistent wave ID using UTF-8 FNV-1a + shared `mixSeed32`, then `mixSeed32(masterSeed XOR waveSeed)`. Added seeded critical trace; older traces remain byte-for-byte unchanged. Flutter 198/198, analyze clean, Unity EditMode 72/72, VM/AOT baseline 57 checks, validator/reference/asset sync/trace/workshop/phase checks all pass (session 29).
  - [ ] 3.11 Complete combat feedback HUD (03.4) with final visuals (GB-071)
    - Current prototype evidence (session 30): HUD reports fortress health, wave clear progress, powered output count and phase; combat view shows short-lived critical callouts and an explicit STUN badge. Widget check covers portrait and landscape; Flutter tests 199/199 and analyze clean. Final visual kit/in-engine art and device review remain open behind ART-B; do not tick this task yet.
  - [ ] 3.12 Device check of telegraph timing and turret feel
    - Partial emulator evidence (session 31): profile APK built, installed and launched on the Pixel_10_Pro_XL x86_64/API 37 emulator. The portrait preparation screen and combat HUD were visible. No wave was started, so boss telegraph timing and Spark Turret projectile feel were not assessed; the bounded shop attempts did not offer a Spark Turret. Final timing/feel judgment still needs a physical phone. Keep this task unchecked.
    - Session 101: started the isolated mission's first wave on the Android 17 emulator. Combat advanced to a Wave 1 defeat: the HUD reported Fortress 0/100 and 1/3 raiders cleared, 2 alive. This first wave showed no boss telegraph, and no Spark Turret was available, so neither target feel was assessed. The combat capture is `artifacts/gearbound-emulator-wave1-later.png`; physical-phone timing/feel review remains open.
  - _Requirements: 3_

- [x] 4. Phase 04 — Visual preproduction
  - [x] 4.1 Art direction v2 style bible (`docs/ART_DIRECTION.md`)
  - [x] 4.2 Asset manifest, schema and validator rules: 371 records: 278 `planned`, 52 `concept`, 41 `approved_concept`
    - Session 69: Copperwash gameplay-ground concept added at `concept` with measured 1672×941 canvas and prompt/provenance; no phase approval task completed.
    - Session 70: Copperwash foreground edge-frame concept added at `concept` with measured 1672×941 canvas and prompt/provenance; no phase approval task completed.
    - Session 71: restored the rusted-tower prop concept in a direct-mainline change after its stacked PR merge did not reach `main`. Its 1254×1254 canvas exceeds the planned prop-source maximum.
    - Session 72: added the abandoned-workshop prop concept at `concept` with measured 1254×1254 canvas and prompt/provenance; its source also exceeds the planned 1024 px maximum. No phase approval task completed.
    - Session 73: added a broken-concrete slab prop concept with measured 1254×1254 canvas and prompt/provenance. Its source exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 74: added the taller, vertical broken-concrete B variant at `concept`, with measured 1254×1254 canvas and prompt/provenance. Its source exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 75: added the static Copperwash pipe-cluster prop concept at `concept` with measured 1254×1254 canvas and prompt/provenance. Its source exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 76: added a static cable-spool prop concept with measured 1254×1254 canvas and prompt/provenance. Its source exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 77: added a low sheet-metal scrap-pile A concept with measured 1254×1254 canvas and prompt/provenance. Its source exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 78: added scrap-pile B as a squat, boxier mound of corrugated panels and mesh, distinct from A. Measured canvas is 1254×1254 and exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 79: added scrap-pile C as mechanical junk with a cracked gear ring and dented housings, distinct from A/B. The 1254×1254 canvas exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 80: added a static Copperwash ore-hoist crane concept with a compact A-frame, pulley, slack cable, empty hook and fixed winch. Its 1254×1254 canvas exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 81: added a squat domed Copperwash water-tank concept with ladder and capped side valve. Its 1254×1254 canvas exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 82: added a low layered Copperwash sandstone boulder concept (Rock A) with iron-red seams and teal mineral stains. Its 1254×1254 canvas exceeds the planned 1024 px maximum; no phase approval task completed.
    - Session 83: added an upright split-crown sandstone spire concept (Rock B), distinct from low broad Rock A. Its 1254×1254 canvas reaches the top and bottom edges; no phase approval task completed.
    - Session 84: added a rusted iron signpost with three blank directional plates and a cracked stone footing. Its 1254×1254 canvas reaches the left and bottom edges; no phase approval task completed.
    - Session 85: added exactly three closed, dented steel barrels in a stack. Its 1254×1254 canvas reaches the left and bottom edges; no phase approval task completed.
    - Session 86: added an inactive generator husk with vented housing and an exposed flywheel. Its 1254×1254 canvas reaches the top, left and bottom edges; no phase approval task completed.
    - Session 87: added one rusted wire-mesh fence segment between two posts, patched with corrugated scrap. Its 1254×1254 canvas reaches the left and bottom edges; no phase approval task completed.
    - Session 88: added a sparse foreground-debris fan of corrugated fragments, concrete chips and a bent bracket. Its 1254×1254 canvas touches the left edge; no phase approval task completed.
    - Session 92: added `style_material_library_v002` at `concept`, with a separately logged prompt and 1536×1024 source. The review page compares v001/v002; palette accuracy, owner review, source layering, tool terms and in-engine checks remain open.
    - Session 93: changed the existing P0 `chr_rivetguard_concept` manifest record from `planned` to `concept` after adding a first 1536×1024 three-view study. It remains unapproved; material callouts, attack poses, corrected limb labels/layer order, layered source and in-engine validation remain open.
    - Session 94: added `chr_rivetguard_limb_depth_concept` as a 1536×1024 near/far overlap discussion aid. The oblique-view arm labels repeat and numbered panels are illustrative; rigging order remains unvalidated. Both Rivetguard studies stay at `concept`.
    - Session 95: added a three-pose Rivetguard melee action study (`chr_rivetguard_action_pose_concept`) at 1536×1024. It has no timing, hit-frame, pivot or runtime validation; all three Rivetguard studies remain concepts.
    - Session 96: added `chr_rivetguard_material_callouts_concept` at 1536×1024 to map broad material families from the written brief. Exact ramps, color values, material IDs, layered source and in-engine validation remain open. All four Rivetguard studies remain concepts.
  - [x] 4.8 Visual direction v3, Tactile Industrial Comic 2.5D: docs reconciled and the supporting specifications written (GB-062)
    - Evidence: `ART_DIRECTION.md` v3 (decisions, 19-step execution order, gates incl. ART-B) plus `VISUAL_STYLE_BIBLE`, `MATERIAL_LIBRARY`, `CHARACTER_DESIGN`, `CHARACTER_RIGGING_GUIDE`, `ANIMATION_SPECIFICATION`, `ENVIRONMENT_PRODUCTION`, `ASSET_GENERATION_PROMPTS`, `ASSET_VALIDATION_GUIDE`, `RENDERING_ARCHITECTURE`, `VISUAL_PERFORMANCE_BUDGET`, `UI_UX_SPECIFICATION` v2; inventory renamed `ASSET_INVENTORY.md` with the benchmark set; manifest 337 records, validator clean (session 21). Documentation only: nothing is approved
  - [x] 4.9 Working visual reference board (GB-040)
    - Evidence: `assets-source/style-bible/reference_board_v001.html` plus `industrial-comic-style-study_v001.png`; manifest records `style_reference_board` and `style_mood_board` at `concept`. The image is an unapproved ART-01 study; it does not complete approval or production gates (sessions 21–22)
  - [x] 4.10 Painted material library sheet approved (`style_material_library`, `MATERIAL_LIBRARY.md`)
    - Evidence (session 104): on 2026-12-01 the owner approved the material sheet, selecting v002; `style_material_library_v002` is `approved_concept` with reviewer, acceptance evidence and owner-confirmed tool terms. v001 stays `concept` (not selected). A layered source and in-engine review remain part of ART-B (4.12).
    - Session 32: generated `style_material_library_v001.png` as a 15-material concept sheet and added a row-major legend. Session 52 adds `assets-source/style-bible/material_library_review_v001.html` with palette guardrails and review checks. It is not the layered source or an approved asset; visual/ramp review, tool terms, in-engine benchmark integration and owner approval remain open.
    - Session 92: generated the flatter comic-treatment alternative `style_material_library_v002.png` and added `material_library_review_v002.html` for a side-by-side decision. Both candidates remain `concept`; neither is approved.
    - Session 102: added `material_library_review_v003.html`, a 15-material exact-ramp companion using the canonical values from `MATERIAL_LIBRARY.md`, and `phase04_owner_review_v001.html` as the consolidated decision packet. These are review aids; the layered production source, tool-term check, in-engine review and owner sign-off remain open.
  - [x] 4.3 ART-01 visual direction approved (GB-040)
    - Evidence (session 104): on 2026-12-01 the owner approved the ART-01 package. `style_reference_board`, `style_mood_board`, `style_portrait_composition`, `style_landscape_composition` and `style_material_library_v002` are `approved_concept`; the owner confirmed the image tool terms permit commercial use. A font license record is still needed before any display font ships.
    - Owner approved the Tactile Industrial Comic 2.5D direction on 2026-11-30. The ART-01 package remains incomplete: board and material studies are still concepts, and the portrait/landscape gameplay compositions are unapproved concepts.
    - Session 102: consolidated the reference board, approved broad Style B direction, compositions, palette review and open package requirements in `phase04_owner_review_v001.html`. Asset-specific reviews, font license record and owner approval remain open.
  - [x] 4.4 ART-02 Rivet master approved (GB-041)
    - Evidence (session 104): on 2026-12-01 the owner approved the ten-sheet Rivet master (`chr_rivet_*` records now `approved_concept`) and resolved ART-ID-06: Rivet is a woman (`CHARACTER_DESIGN.md` §3). Later masters must carry that presentation; the weapon sheet still lacks a marked grip/pivot, to be fixed at rigging.
    - Sessions 33–51: neutral-pose, five-view turnaround, wrench-hammer, six-expression, proportion, color/material, action-pose, portrait, selection-illustration and near/far limb depth studies are recorded at `concept`; `assets-source/characters/rivet/concepts/chr_rivet_art02_review_v001.html` gathers them for review. The complete master and owner review remain; ART-ID-06 gender decision stays open.
    - Session 102: linked the existing Rivet packet into the consolidated Phase 04 review hub. No identity choice or master approval was inferred.
  - [x] 4.5 Concepts for enemies, starter gears, the Copperwash environment and the fortress
    - Evidence (session 100): the manifest contains concepts for the five starter gear IDs, Scrap Raider/Rustrunner/Slagback Bruiser/Cinder Skirmisher/Spoke Dasher/Scrapmaw, Copperwash battlefield/background/ground/foreground and prop studies, plus the Wayfarer fortress. These are exploratory concepts only; no owner approval or production readiness is implied.
    - Session 40: created Tier 1 icon concepts for all five shared starter gear IDs (`core.wayfarer`, `drive.coupler`, `boost.ratchet`, `unit.rivetguard`, `turret.spark`). Flattened icons only; enemy/environment/fortress concepts, layer masters, tier variants, owner review and ART-B validation remain open.
    - Session 93: added the first Rivetguard character turnaround study for the P0 friendly melee infantry (`unit.rivetguard`). It clarifies the round riveted helmet, back-mounted shield pack and teal lamp; the concept is not approved and does not complete the character master.
    - Session 41: added a provisional three-view Scrap Raider concept for `raider.basic`; other enemy concepts and the Copperwash/fortress studies remain.
    - Session 42: added a provisional three-view Rustrunner concept for `raider.runner`, emphasizing its forward lean, long legs and one back-mounted wheel; remaining enemy, Copperwash and fortress concepts remain.
    - Session 43: added a provisional three-view Slagback Bruiser concept for `raider.bruiser`, emphasizing its broad low stance, slab back armor and oversized empty fists; other enemy, Copperwash and fortress concepts remain.
    - Session 44: added a provisional three-view Cinder Skirmisher concept for `raider.skirmisher`, emphasizing compact ember-lit vents, light armor and one short blade; other enemy, Copperwash and fortress concepts remain.
    - Session 45: added a provisional three-view Spoke Dasher concept for `raider.dasher`, emphasizing the crouched sprint and paired spoked wheel-boots; remaining enemy, Copperwash and fortress concepts remain.
    - Session 46: added a provisional Scrapmaw sheet for `boss.scrapmaw` with four neutral views and a raised-scoop wind-up pose. ART-ID-01 remains open because the enemy and route-node names differ; this is not an approval.
    - Session 47: added one provisional flattened Copperwash composition study (`env_copperwash_visual_concept`) to explore the lane layout, landmarks and edge framing. It is not a parallax layer set; seven production layers, owner review and ART-B remain open.
    - Session 48: added one provisional Wayfarer fortress concept (`fortress_wayfarer_visual_concept`) exploring the rolling workshop silhouette and three deploy hatches. State overlays, owner review and ART-B remain open; `fortress.wayfarer` stays provisional under ART-ID-02.
    - Session 64: added one far-sky/haze color-study concept for `env_copperwash_sky`. It is a flattened PNG concept, not the planned layered PSD source or a production-ready environment layer; the remaining parallax stack, owner review and ART-B remain open.
    - Session 65: added one transparent distant-mesa/tower silhouette study for `env_copperwash_distant_silhouettes`. It is flattened concept art only; no editable PSD or complete parallax stack exists yet.
    - Session 66: added one transparent far-factory/conveyor/crane study for `env_copperwash_far_architecture`. It is flattened concept art only; no editable PSD or complete parallax stack exists yet.
    - Session 67: added one transparent ruin/pipe-cluster and static pump-wheel study for `env_copperwash_mid_background`. It is flattened concept art only; no editable PSD or pump animation exists yet.
    - Session 68: added a transparent near-background edge-frame study for `env_copperwash_near_background`, leaving a broad playfield corridor open. It is flattened concept art only; the layered source and ART-B review remain open.
    - Session 69: added a transparent concept for three left-to-right gameplay-lane strips and subtle guide stones. Relative lane scale and projection remain unvalidated; the study does not complete an approved battlefield.
    - Session 70: added a transparent edge-only foreground frame with cable and posts. Safe crop, parallax and projection remain unvalidated; the flattened study is not an approved layer.
    - Sessions 71–72: added collapsed rusted-tower and abandoned-workshop prop concepts. Both exceed the planned 1024 px source maximum; optimized dimensions, contact shadow, scale and gameplay placement remain unvalidated.
    - Session 73: added one broken-concrete slab prop concept; optimize its source dimensions and validate gameplay-scale readability and placement before production.
    - Session 74: added a taller broken-concrete wall fragment as variant B, distinct from the flat slab A. Source optimization, scale and in-engine checks remain open.
    - Session 75: added a static three-pipe cluster prop with a fixed valve wheel. Source optimization, gameplay-scale readability and placement remain unvalidated.
    - Session 76: added an upright cable spool with neatly wound cable and a tucked end. Source optimization, scale and in-engine placement remain open.
    - Session 77: added scrap-pile A as loose layered sheet-metal offcuts, distinct from structural props. Source optimization, scale and gameplay placement remain open.
    - Session 78: added the boxier scrap-pile B variant with a bent frame and wire mesh. Source optimization, gameplay-scale readability and placement remain open.
    - Session 79: added a mechanical-junk scrap-pile C with broken gear hardware, distinct from sheet-metal piles A and B. Source optimization, scale and in-engine validation remain open.
    - Session 80: added a compact static ore-hoist crane prop distinct from the distant architecture layer. Source optimization, scale, contact shadow and gameplay placement remain unvalidated.
    - Session 81: added a standalone vertical water tank, distinct from barrel props. Source optimization, scale and in-engine placement remain open.
    - Session 82: added a low, broad layered sandstone boulder as Copperwash Rock A. Source optimization, scale and in-engine placement remain open.
    - Session 83: added an upright, split-crown sandstone spire as Copperwash Rock B, distinct from Rock A. Source alpha padding, optimization, scale and in-engine placement remain open.
    - Session 84: added a freestanding Copperwash signpost with three blank arrow plates and a stone footing. Alpha padding, source optimization, scale and in-engine placement remain open.
    - Session 85: added a stack of three closed industrial barrels, distinct from the single water tank. Alpha padding, source optimization, scale and in-engine placement remain open.
    - Session 86: added a static Copperwash generator husk, distinct from the water tank and barrel stack. Alpha padding, source optimization, scale and in-engine placement remain open.
    - Session 87: added a single Copperwash fence segment with torn mesh and attached corrugated patches. Alpha padding, source optimization, scale and in-engine placement remain open.
    - Session 88: added a flat foreground-debris cluster, distinct from piled scrap assets. Alpha padding, source optimization, scale and in-engine placement remain open.
  - [x] 4.6 Portrait and landscape compositions
    - Evidence: separate 9:16 and 16:9 composition studies and the orientation-specific review page exist under `assets-source/style-bible/`. They remain unapproved concepts; final art, device checks and ART-B are separate gates.
    - Session 49: created separate provisional portrait (9:16) and landscape (16:9) workshop/battle composition mockups following `UI_UX_SPECIFICATION.md` §2; both keep the battlefield, hero controls, board and shop visible. Session 53 adds `assets-source/style-bible/composition_review_v001.html` with orientation-specific review criteria. Owner review, responsive/device checks, final UI art and ART-B remain open.
  - [x] 4.7 Scrapjaw/Scrapmaw boss name decided (GB-047)
    - Decision (session 100): standardize the boss display name as **Scrapmaw**, matching stable enemy ID `boss.scrapmaw`; the campaign node label is updated to the same name. Stable IDs are unchanged.
  - [x] 4.11 Gear masters for the 5 starter gears, tiers 1–3 and state layers approved
    - All five gear families and three tiers are visible at 48 dp in docs/evidence/phase04/phase04-gear-review.png. Owner approved all 15 gear variants and 11 overlays on 2026-12-01.
    - Session 40: the five Tier 1 catalogue-icon records are at `concept`; this does not create the separate rotating wheel, stationary base, hub, badges, tier variants, state overlays or an approved in-engine master.
    - Session 102: added `assets-source/gears/gear_master_review_v001.html`, an editable SVG review study for the five shared starter gear IDs at tiers 1–3, with layer labels and selectable gameplay states. It is not a set of accepted source masters; icon distinctness, state behavior, gameplay-scale readability, engine integration and owner approval remain open.
  - [x] 4.12 Visual benchmark ART-B approved in Unreal Engine in portrait, with a first device reading (GB-063)
    - Approved: the owner approved the Unreal portrait ART-B scene on 2026-12-03, as captured in session 123 (owner's words: "Approve, close 4.12"). The approval covers the scene as it stands and its first device reading. These items carry forward and are not approved: the shop, board drag/merge, the victory screen, the campaign map, the event card, the reward chest, effects beyond the 3-frame strips, full-resolution rendering (the 3D view is 576 x 1280 on the Xiaomi 14), compressed textures, and a reading on a mid-range reference phone. Asset manifest states are unchanged: each asset still reaches `approved` only through its own validation.
    - 2026-12-03: the owner made the game portrait only on every device, so ART-B is reviewed in portrait only. Earlier landscape captures below are historical.
    - Session 123 (Unreal, 3D cards + UMG): the portrait ART-B scene runs in UE 5.8 with live `GearboundCore::BattleSession` state at 30 Hz. It shows the Copperwash layers, props, Rivet poses, Rivetguards, raiders, Scrapmaw, projectiles, health bars, three-frame effects, a UMG HUD with lane and special commands, and the live gear board. First device reading on the Xiaomi 14 (Android development build, Vulkan, device profile `Android_Adreno7xx_Vulkan`): 210 s of unattended play with the game on screen the whole time. Average frame time was 16.60–16.67 ms in each of 21 ten-second windows (60 fps, at the display's vsync cap). The worst single frame was 41.08 ms, and at most 4 frames per window went over 20 ms. Battery went from 35.3 °C to 35.8 °C. Captures: `docs/evidence/phase04/xiaomi14-unreal-artb-portrait-2026-12-03.png` and `-210s-2026-12-03.png`; Windows: `unreal-artb-windows-portrait-2026-12-03.png`. Limits: the 3D view renders at 576 × 1280 and is scaled to the 1200 × 2670 screen; the review art is uncompressed; the Xiaomi 14 is a flagship, not the mid-range reference phone; the shop, drag/merge, victory screen, campaign map, event card and reward chest are not in the Unreal scene yet. These limitations remain carry-forward work; owner approval is recorded above.
    - Emulator combat evidence in docs/evidence/phase04: combat-portrait-sequence.png (ticks 41, 159, 274) and combat-landscape.png (tick 86). Actor movement and live HUD observed. Boss wind-up, final effects and physical-device review remain open.
    - The updated Android build displays the isolated Scrapmaw preparation board in portrait and landscape. Both captures are in docs/evidence/phase04/. Full benchmark approval and physical-phone measurement remain open.
    - The live emulator capture in docs/evidence/phase04/scrapmaw-windup.png shows onset, peak, release and clearance of the boss warning.
    - Gates Phase 05: no full-scale production before this box is ticked
    - Flutter terrain review assembles seven Copperwash layers and six props. Actor integration, orientation captures and physical-device evidence remain open.
    - The isolated Flutter launcher offers Copperwash missions including Scrapmaw with shop seed 42. Boss telegraph capture and orientation review remain open.
    - The style-direction approval does not pass ART-B. The complete 14-element benchmark and first physical-device reading have not been assembled or captured. Session 63 adds `assets-source/style-bible/artb_readiness_review_v001.html`, an offline 14-element readiness matrix; it is planning evidence only and does not pass the gate. Sessions 64–88 add Copperwash sky/haze, distant-silhouette, far-architecture, mid-background, near-background, gameplay-ground, foreground, collapsed rusted-tower, abandoned-workshop, broken-concrete, pipe-cluster, cable-spool, scrap-pile, old-crane, water-tank, Rock A, Rock B, signpost, barrel-stack, generator-husk, fence-segment and foreground-debris concepts; projection validation, the layered battlefield and ART-B remain open. Session 89 adds a debug-only Flutter concept review scaffold with portrait/landscape previews, safe-area guides and the 14-item list held OPEN; these are flattened concepts, not device-validation evidence. Session 90 connects the review route to the existing live Flutter `WorkshopScreen` with shared mission data and isolated in-memory progression/checkpoints. This is a playable simulation preview, not the complete 14-element benchmark or art approval; no device reading was made. Session 91 successfully builds the Flutter debug APK; the Pixel_10_Pro_XL AVD is present but ADB remains `authorizing`, with no install, runtime capture or device reading.
    - Sessions 54–61: added concept-only Scrapstorm portrait card, emblem, landscape banner, progress-track background, locked/ready/claimed milestone markers, completion badge, earned token and locked/expired treatments, alongside the fixed-content star-chest state sheet. Session 62 adds `assets-source/ui/events/concepts/scrapstorm_event_art_review_v001.html` as an offline review aid. Owner/art review, runtime event wiring, chest animation, full benchmark integration and physical-device reading remain open.
    - Session 102: consolidated the readiness matrix, existing Flutter review route and validation guide in `assets-source/style-bible/phase04_owner_review_v001.html`. The full 14-element scene is not assembled and no physical-device reading or owner approval is recorded.
    - Session 103: the Flutter ART-B review now expands each of the 14 elements to show current concept/prototype/gap evidence and its specific exit criterion. The accepted readiness count remains 0/14; this inventory UI does not validate the art or scene.
    - Session 106: added review-only Rivet idle/run/attack rendering and four combat-event VFX strips (deployment, melee hit, projectile impact, enemy defeat) to the live ART-B renderer. Shared-data validation and combat-trace checks pass. Dart formatting/analysis did not return in this environment, the updated APK was not built, and ADB failed to start; no physical-phone reading or new runtime capture exists. Owner approval to proceed is recorded, but 4.12 stays open until the latest build runs in-engine and the required physical-device reading is logged.
    - Session 107: direct Dart formatting and full Flutter analysis pass. Android debug APK builds and installs on the available x86_64 emulator. Portrait and landscape live-combat captures show the Rivet sprite and adaptive HUD (`docs/evidence/phase04/artb-combat-portrait-rivet.png`, `artb-combat-landscape-rivet.png`). VFX assets are bundled and the app loads; the short event effects were not individually captured. No physical ARM64 phone is attached, so the required phone performance reading is outstanding and 4.12 remains unchecked.
    - Session 108: captured `docs/evidence/phase04/artb-combat-crit-feedback-emulator.png` in live Wave 1 combat (tick 62), showing the transient CRIT ×2 feedback callout, actors and live HUD on the Android 17 x86_64 emulator. This records combat-feedback visibility only; no physical ARM64 phone/performance reading is available, so 4.12 remains unchecked.
    - Session 109: the isolated live mission now composites the seven Copperwash terrain layers and six positioned props behind active simulation actors. Dart analysis and the Android debug build passed; portrait live combat at tick 81 and a landscape mission capture after defeat are recorded in `docs/evidence/phase04/artb-layered-battlefield-portrait.png` and `artb-layered-battlefield-landscape.png`. These are review-only emulator captures; the ART-B readiness matrix remains 0/14 accepted and the physical ARM64 phone performance reading is outstanding, so 4.12 remains unchecked.
    - Session 116: first sustained physical-device reading. The Xiaomi 14 profile build ran 630 s of live Scrapmaw combat in portrait then landscape at 116.7 FPS average (every sustained minute 116.2–117.5 FPS), 0.38 % of frames over 16.7 ms, and thermal status 0 throughout. Portrait and landscape live captures are in `docs/evidence/phase04/xiaomi14-artb-sustained-*`. It was taken on a flagship phone, with no memory trend. The readiness list is still 0/14 accepted, and the owner decided that ART-B approval waits for Unreal, so 4.12 stays unchecked.
    - Session 110: generated concept-only Wayfarer base/producing/damaged state sheet, five-node Copperwash campaign map v002 and paired workshop/shop plus battle-HUD screen board. Prompts and provenance are archived under `assets-source/**/prompts/`, and the three records remain `concept` in the asset manifest. Full-scale layered states, runtime UI art, asset-specific review and ART-B acceptance remain open; no task checkbox advanced.
    - Session 111: the authorized Xiaomi 14 (`23127PN0CG`, Android 16, ARM64, 1200×2670) was detected and a current Flutter profile APK built successfully (SHA-256 and device setup record: `docs/evidence/phase04/xiaomi14-artb-setup-2026-12-02.txt`). Three installation attempts were rejected with `INSTALL_FAILED_USER_RESTRICTED`, including after USB install was enabled; therefore no phone run, performance reading or new orientation capture exists. ART-B remains 0/14 accepted and 4.12 remains unchecked.
    - Session 112: the profile APK installed successfully on retry; the concept-only review entry is now exposed in profile builds and Flutter DevTools attached to the Xiaomi 14. Portrait mission and active-combat captures are recorded in `docs/evidence/phase04/xiaomi14-artb-live-portrait.png` and `xiaomi14-artb-live-combat-portrait.png`; the saved landscape capture is the campaign home, so an ART-B live-scene landscape capture remains open. DevTools briefly showed 119 FPS average and a raster-jank frame (14.8 ms raster, 2.1 ms UI paint); this is too short to report 1% low. Android process PSS was 212,099 KiB at the campaign screen, with 76,656 KiB EGL mtrack; thermal status was 0, without a 10-minute run. The physical portrait capture shows placeholder actors and a disabled Wayfarer after defeat. ART-B remains 0/14 accepted; remaining performance, orientation, compact/tablet and art integration gates keep 4.12 unchecked. Details: `docs/evidence/phase04/xiaomi14-artb-profile-reading-2026-12-02.txt`.
    - Session 113: added review-only cutouts for Rivetguard, Raider, Bruiser and Scrapmaw, with prompts/provenance and 512 px Flutter preview exports. The renderer maps those concepts to live actors; the landscape control column is 28 dp narrower. Flutter analysis passed and a fresh profile APK built, installed and launched on the Xiaomi 14; the home capture is `docs/evidence/phase04/xiaomi14-profile-home-after-character-build-2026-12-02.png`. ADB taps/swipes did not enter the ART-B scene, so there is no updated character-scene capture or performance reading. Keep 4.12 unchecked; the ART-B matrix remains 0/14 and Phase 05 stays gated.
    - Session 114: the existing ARM64 profile APK installed and launched on the reconnected Xiaomi 14. The campaign-home capture and a short home-only memory/thermal snapshot are recorded under `docs/evidence/phase04/`; total PSS was 221,616 KiB and RSS 360,472 KiB. ADB tap/swipe attempts still did not open the ART-B review entry. This is not gameplay performance evidence; keep 4.12 unchecked and Phase 05 gated until the phone review opens and the benchmark is measured/accepted.
    - Session 115: built and installed a fresh Flutter profile APK on the Xiaomi 14. Hardware keyboard navigation opened the ART-B review, mission picker and isolated Scrapmaw prep route. Portrait/landscape captures show the responsive layout fixes: stacked narrow shop offers, a compact Raider meter, and separate lane/tier/rate labels. Dart formatting, targeted analysis and profile APK build passed. The landscape rail scrolls to reach all offers; the capture shows only the top portion at rest. ADB then failed to start, so no live-combat or fresh performance sample was gathered. The 14-item matrix remains 0/14 accepted; 4.12 stays unchecked and Phase 05 remains gated.
    - Session 116: restarted ADB and confirmed the Xiaomi 14 remains on the isolated Scrapmaw preparation screen. The 20-second idle snapshot recorded 246,965 KiB PSS, 348,240 KiB RSS, 89,432 KiB EGL mtrack, thermal status 0, 37.9 °C battery, and zero additional frames after graphics-stat reset. ADB touch/key events and UIAutomator accessibility-node/coordinate clicks did not activate the shop; this is not live-combat or FPS evidence. Keep the 14-item matrix at 0/14, 4.12 unchecked and Phase 05 gated.
    - Session 117: owner enabled USB debugging (Security settings), confirmed visually. After ADB restart, keyboard navigation reopened the ART-B review and Scrapmaw prep. Touch injection still did not activate the home entry or Rivetguard offer; UIAutomator located the offer but its click failed. No unit was placed and no combat/device benchmark was captured. Keep 4.12 unchecked, ART-B 0/14, Phase 04 11/12 and Phase 05 gated.
    - Session 118: added readiness matrix v002, correcting the stale scene-not-assembled message and linking current prototype/prep/device evidence while preserving all 14 acceptance items as OPEN. Updated inventory, roadmap and review-hub links. Documentation only; no task checkbox advanced and Phase 05 remains gated.
  - _Requirements: 4_

- [ ] 5. Phase 05 — Production vertical slice
  - [ ] 5.1 Rivet skeletal parts, rig and P0 animations (GB-042)
    - Session 124: generated concept atlases are recorded in the asset manifest. Added first-pass shared rig hierarchy/part-cell assignments (`shared/art/character_rigs.json`) and 30 Hz P0 clip timing, state-binding and rough rest-relative pose guides (`shared/art/animation_catalog.json`), with schemas registered in the shared-data validator. Atlas cells remain unregistered, pivots and interpolation curves are unvalidated, and no Unreal articulated preview or event synchronization exists; GB-042 remains open.
    - Session 125: expanded the animation catalog with rough rest-relative rotation/offset guidance for the named P0 poses, and tightened the Wrench Quake note: core damage resolves on the tick after accepted command, so the current simulation provides no meaningful pre-impact wind-up. JSON syntax and whitespace checks pass; shared-data validation and Unreal build remain unrun. GB-042 remains open.
    - Session 126: added deterministic presentation-event records to the shared C++ battle core for attack commits, hits, defeats, hero lane commands, queued specials and impacts, wave starts/spawns/clears, victory and defeat. The consumer drains records without affecting simulation; animation playback is not wired yet. Unreal Editor build is the next check; Phase 05.1 stays open.
    - Session 127: the Unreal Editor build did not start compiling; Build.bat reported an existing script and waited on `-WaitMutex` with no visible local UnrealBuildTool/MSBuild process. Stopped only this waiting invocation. No build result is claimed; retry after the other build releases the Unreal mutex.
    - Session 135 (review aid): added `tools/art/build_rivet_rig_review.py` and `assets-source/characters/rivet/rig_fit_review_v001.html`, an offline atlas-cell and clip-timing review generated from the shared rig, animation and asset metadata. It validates unique/linked bones, manifest parts, pose limits and clip timing. The page covers 24 bones, 19 parts and 8 clips; all 19 pivots are still unset. It does not validate an articulated rig or animation playback, so GB-042 remains open.
  - [ ] 5.2 Starter gear and board art (GB-043)
    - Session 128: packaged the owner-approved gear geometry as 15 editable layered SVG masters, 120 isolated component layers and 11 separate state overlays; added 9 original board UI source pieces. The generator updates the asset manifest, keeps reviewed gear at `approved_concept`, and records new board/layer sources at `concept`. XML and source-path checks pass; runtime export, layout integration, gameplay-scale review and Unreal validation remain, so GB-043 stays open.
  - [ ] 5.3 Copperwash environment, fortress, units, enemies and Scrapmaw (GB-044)
  - [ ] 5.4 Flame sprite rendering pipeline with depth sort and VFX pooling (GB-045)
  - [ ] 5.5 Combat visuals: animation playback, shadows, projectiles, hits, defeat
  - [ ] 5.6 Final workshop, HUD, result and reward screens
  - [ ] 5.7 Review captures: portrait on a standard phone, a compact phone and a tablet (portrait only since 2026-12-03)
  - [x] 5.8 Shared art metadata: `projection.json` with cross-engine golden cases, then `ui_tokens.json` (GB-064)
    - Sessions 129–130: added `shared/art/projection.json`, its schema, Flutter and Unreal C++ integer projectors, and a golden-case generator/fixture registered in Unreal parity checks. Unreal battle loading now reads the shared projection and the battlefield orders lane cards by the shared sort contract; the staging script includes the projection JSON. Verified 2026-12-03: `dart run tool/projection_cases.dart --check` and `dart analyze lib tool` are clean; `run_core_parity.ps1` passes all 13 checks, with ProjectionCases at 116 (a mutated fixture copy fails it, on both a position and the draw order); the editor build succeeds; all 13 `Gearbound.Core.*` automation tests report Success (`unreal/Saved/Logs/AutomationRun-projection.log`); and a Windows portrait game run shows actors on their lane strips, far lanes smaller and behind near ones. Not yet done: the Flutter renderer still uses its own lane layout, Unreal draws no ground shadows yet, and `ui_tokens.json` is not started, so GB-064 stays open.
    - Session 131: added `shared/art/ui_tokens.json` (status `benchmark`) with `ui-tokens.schema.json` and validator checks: the ART-B HUD, board and battle-bar colors, the specification's production palette, the type scale, spacing, touch targets, provisional chamfers and button states. Unreal reads it at run time through the core `GearboundCore::UiTokens` (a `UiTokens` parity check, 34 checks) and `GearboundUi::Color`; the HUD and battlefield no longer hold hex literals. Flutter generates `lib/design_system/ui_tokens.g.dart` with `dart run tool/ui_tokens.dart` (`--check` passes), and `GbColors`' production palette now points at it. Verified 2026-12-03: `run_core_parity.ps1` passes all 14 checks; the editor build succeeds; 14/14 `Gearbound.Core.*` automation tests report Success (`unreal/Saved/Logs/AutomationRun-uitokens.log`); `dart analyze lib tool` is clean. A Windows portrait capture at the same moment as the projection capture is pixel-identical outside the battlefield. Inside it, the only differences are frame timing of moving actors. Carried forward, not part of this box: the Flutter battlefield still uses its own lane layout and the Material scaffold (GB-045, 6.6), Unreal draws no ground shadows yet (5.5), and the chamfers wait for the ART-05 painted kit.
  - [ ] 5.9 Slice performance measured on representative devices against `VISUAL_PERFORMANCE_BUDGET.md`
  - _Requirements: 5_

- [ ] 6. Phase 06 — Unreal target and Flutter prototype parity
  - [x] 6.1 Simulation and combat trace parity (GB-010, GB-022)
  - [x] 6.2 Wallet and ad policy parity (GB-027, GB-029)
  - [x] 6.3 Workshop rules parity (GB-036)
  - [x] 6.4 Every route mission loads from shared data; legacy C# probe/build evidence is retained (GB-024)
  - [ ] 6.5 Unreal playable client: boot, campaign, workshop, battle (GB-087; supersedes Unity client target GB-046)
    - Session 132 (first slice, not complete): the loop runs in portrait on Windows: campaign route → workshop (shop, hold, reroll, tap to place, select, merge, sell, undo) → three waves → result → campaign unlock. `BattleSession::ReplaceBoard` hands the board over, with parity checks. A `-GearboundAutoplay` run through the viewport tap path cleared Copperwash 01 with 3 stars and unlocked node 2 (`unreal/Saved/Screenshots/autoplay-*.png`). Open:
      - Saves: local slots since session 136, mission checkpoints since session 137, and the claim UI since session 142 (6.9).
      - Session 138 added a pause menu: MENU during a mission, after a mid-wave resume, and on Android backgrounding. It was verified on Windows, except the background pause, which needs a device.
      - Drag and drag-merge: verified on Windows through Slate-driven autoplay in session 144 (move, move back, drag-merge); a real OS drag and Android touch drags are not checked.
      - Opening soldiers and the Vanguard booster: wired in session 141 (streak soldiers verified on Windows). Session 148: `Gearbound.Client.Vanguard` covers the Vanguard path through the client (refused without a Drop and under `no_vanguard`; otherwise one Drop spent at wave 1, three soldiers, locked after the start).
      - Real-click and Android touch checks, with device captures.
    - Session 134 (partial): added press/release routing for workshop board cells. Releasing on a different cell calls the existing `WorkshopController::Drop`, which moves a gear or merges a matching gear; a same-cell release retains tap-to-select/place. The editor build remained blocked at the existing Build.bat mutex, and no mouse or device interaction was verified, so 6.5 stays open.
  - [ ] 6.6 Unreal responsive presentation and input (GB-008)
    - Session 149 (open): the HUD layout is a pure `FGearboundHudLayout`, measured by `Gearbound.Client.Layout` on 8 screens (centred portrait column, containment, no overlaps, 48 dp / 8 dp targets). The first measurement found most phone targets at 22–46 dp with gaps of about 4 dp. After the owner-approved resize (taller strips, 2-column route list), every phone and tablet profile passes (smallest 48 dp on a 360 dp phone); a 16:9 phone (295 dp column, 39 dp) is reported only. Open: a device touch check of the new sizes.
  - [ ] 6.7 Replace prototype canvas primitives with reviewed runtime art after ART-B
  - [x] 6.8 The same mission completed in Unreal and Flutter with equivalent outcomes (GB-088)
    - Session 145 (partial): `mission_replay_cases.json` (4 whole missions, generated by `flutter/tool/mission_replay_cases.dart`) replays identically in Dart and in the Unreal core with the client's glue (parity group `MissionReplay`, 17/17 automation tests). It exposed and fixed a divergence: Unreal route waves used authored wave IDs, which seed combat randomness; both engines now use `routeWaveId`. Session 146: that glue now lives in the core `mission_flow` (board hand-over, opening soldiers, intermission reward, stars), and the client and the replay both call it. Session 147 (closed): `Gearbound.Client.MissionReplay` plays the same four missions through `FGearboundBattleState` (HUD command methods, `StartWave`, the `Advance` frame loop, hero commands at the fixture's ticks), and every wave end, result and campaign record matches Flutter. A client-only mutation fails it. Not covered: HUD hit-testing (autoplay only) and Android.
  - [ ] 6.9 Unreal campaign progress, rewards and saves (GB-089)
    - Session 136 (partial): new core `CampaignStore` (two slots, highest valid sequence wins, corrupt-slot fallback, newer-version write block), with parity (8 checks) and `Gearbound.Core.CampaignStore` (15/15 automation tests pass). The client loads at boot and saves at setup, result and abandon. Windows autoplay showed progress surviving a restart and a truncated primary recovering from the backup. Open:
      - Claim UI: added in session 142 (Supply Log, star chest, Scrapstorm tier, weekly chest; claims saved and not repeatable after a restart, verified on Windows). Session 148: `Gearbound.Client.CampaignClaims` opens a star chest through the client (locked at 0 stars, paid once at 6, refused during a mission).
      - A blocked-save notice: added and verified on Windows in session 143.
      - An Android restart check.
    - Session 137 (partial): mission checkpoint and resume. Core `MissionCheckpoint` in the Flutter format and `BattleSession::RestoreCheckpoint`, checked against the shared `mission_checkpoint_cases.json` in Dart and C++ (parity 33 checks; 16/16 automation tests). The client checkpoints at wave start and intermission and clears at result or abandon; the campaign offers RESUME and ABANDON. A Windows autoplay quit mid-wave 2 and the next launch resumed it on the same board, then won. Open: an intermission resume checked in the running client, and opening soldiers and Vanguard in checkpoints. (Session 138 added the pause after a mid-wave resume.)
    - Session 141: checkpoints carry the opening soldier lanes and `usedVanguard`, a wave-1 resume redeploys them, and the victory record receives the real Vanguard flag. A resume with opening soldiers is not checked in the running client.
    - Session 143: an intermission resume and a wave-1 resume with three opening soldiers were each verified across two Windows launches (`-GearboundAutoplayInterrupt=intermission|wave1`).
    - Session 139: the end-of-mission grants (first clear, contracts, weekly bonus) were already paid by the core through the ledger. The Unreal result screen now lists exactly those grants instead of the unspent battle-scrap total, and a replay shows NO NEW REWARDS (verified on Windows; the 42 granted equals the saved balance).
    - Session 122: the campaign progress rules are ported to the engine-independent C++ core (`GearboundCore/Progression`): Supply Log, star chests, first clears, Overclock Streak, daily and weekly contracts, the Scrapstorm event, weekly rule sets, achievements, booster use and the rollback-safe clock, on top of the session 120 save format. New fixture `shared/test-fixtures/progression_cases.json` (generated by `flutter/tool/progression_cases.dart`, 3 cases, 76 steps, 3 save round trips, contract and weekly-rule selection vectors) passes all 121 checks standalone and as `Gearbound.Core.ProgressionCases` in `UnrealEditor-Cmd`. Still open: an Unreal save store that survives an app restart, and wiring progress into the Unreal client (GB-087).
  - [x] 6.10 Unreal Engine 5.8 project and Android development build verified from D: (GB-085)
    - Session 122: the first package attempt after enabling the target platform compiled and cooked successfully but Gradle 8.13 failed under JDK 25 with `Unsupported class file major version 69`; this blocker was resolved with standalone JDK 21 in session 123.
    - Session 118: UE 5.8.4 is at `D:\Epic Games\UE_5.8`. `unreal/Gearbound.uproject` (modules `Gearbound` and `GearboundCore`) exists, but the first editor build stopped before compiling because UnrealBuildTool needs the .NET Framework 4.6+ SDK, which the VS 2026 Build Tools install lacks. No Unreal or Android build has succeeded.
    - Session 119: with the .NET Framework 4.8 SDK now installed, `GearboundEditor Win64 Development` builds with UE 5.8.4 (MSVC 14.51, a non-preferred version that UBT warns about). The Android development build is not attempted yet, so 6.10 stays open.
    - Session 121: the first `BuildCookRun -platform=Android -clientconfig=Development` stopped before compiling with "Missing files required to build Android targets": the engine's optional Android target-platform component is not installed in the Epic Games Launcher. The host toolchain is in place (SDK `F:\Android\Sdk` with platform android-36, build-tools 36.0.0, CMake 3.22.1 and a license file; NDK r28c, inside Unreal's r27c–r29 range; JDK 25 from Android Studio's JBR at `E:\Android\Android Studio\jbr`). No Android build has succeeded, so 6.10 stays open.
    - Session 121 (continued): after the Android target platform was installed through the Epic Games Launcher (2.037 GB download), `BuildCookRun` compiled 25 arm64 actions with NDK r28c, cooked and staged. Gradle 8.13 rejected JDK 25 ("Unsupported class file major version 69"); with JDK 17.0.18 the package step passed and produced `Gearbound-arm64.apk` (116.6 MB) plus a 67.5 MB OBB (`unreal/Saved/Logs/AndroidPackage-session121b.log`, `-session121c.log`). On the Xiaomi 14 the APK installed, Unreal initialized on Vulkan (`VULKAN_ES3_1_ANDROID`) in 2.41 s and loaded the engine's OpenWorld template map, because the project has no map yet. Evidence: [first launch](../../../docs/evidence/phase04/xiaomi14-unreal-first-launch-2026-12-02.png). The build uses the default package name `com.YourCompany.Gearbound`. No performance was measured.
    - Session 123: installed standalone Temurin JDK 21.0.13.1+2 at `D:\Java\jdk-21` (archive SHA-256 verified; process-local `JAVA_HOME`). Full Android ASTC cook completed (585 packages, 6,318 shader jobs); Gradle 8.13 assembled the APK, package/archive succeeded, and AutomationTool exited 0. APK `unreal/Saved/Packages/Android_ASTC/Gearbound-arm64.apk` (116,615,802 bytes; SHA-256 `3F78FE042465BA9C5045BF3EDFBD6A7E343F27DA5FAC2366F0E4978B1635FEDD`), OBB 67,471,620 bytes. See `docs/DEVELOPMENT_STATUS.md`; 6.10 is complete.
  - [x] 6.11 Unreal C++ core replays deterministic shared fixtures (GB-086)
    - Session 118: `GearboundCore` ports the shared JSON reader, xorshift32 RNG, gear network, wave director, combat, gear outputs, battle session and combat scenario runner to plain C++20. Built standalone with MSVC 14.51 (`/W4 /WX`), `unreal/Tools/CoreParity/run_core_parity.ps1` passes 181 checks: random vectors, JSON strictness, network rules, mission_001 spawn schedules, the two shared wave-one outcomes, and all 9 combat traces with every checkpoint. The same checks are wrapped as `Gearbound.Core.*` automation tests, which have not run because the editor build is blocked. Shop, workshop, wallet, ad-policy, reward and save-migration fixtures are not ported yet.
    - Session 119: the six `Gearbound.Core.*` automation tests (CombatTraces, GearNetworkRules, JsonStrictness, RandomVectors, SharedWaveOne, WaveSchedules) pass in `UnrealEditor-Cmd` with `-nullrhi`. The remaining fixtures above are still unported, so 6.11 stays open.
    - Session 120: the shop, workshop (mixSeed32, every step and both Dart checkpoints), reward-transaction, ad-policy and save-migration fixtures are ported. `run_core_parity.ps1` passes 441 checks in 11 groups, and all 11 `Gearbound.Core.*` automation tests report `Success` in `UnrealEditor-Cmd` with `-nullrhi` (`unreal/Saved/Logs/AutomationRun-session120.log`). Save migration checks the format, the migrated values and the guard state that refuses replayed claims; the claim flows themselves belong to 6.9.
  - _Requirements: 6_

- [ ] 7. Phase 07 — Campaign content
  - [x] 7.1 12-node route with ordered unlocks and best stars (GB-013)
  - [x] 7.2 All 12 nodes on shared mission data, with equivalence pinned by `route_migration_test.dart` (GB-021, GB-024)
  - [x] 7.3 Node 1 as the 3-wave `copperwash_01` mission (GB-025)
  - [x] 7.4 Nodes 2–12 as multi-wave missions with measured pressure (GB-051)
    - The GB-024 probe found side lanes carry all the pressure; use that in the design
    - Session 150: nodes 2–12 are three-wave missions. `flutter/tool/route_pressure.dart` writes `docs/ROUTE_PRESSURE.md`; `route_balance_test.dart` pins the starter losing everywhere, the invested build beating the minimum build after node 1, and the minimum losing the Sunken nodes. Scripted probe only; per-node strategies stay with 7.5
  - [ ] 7.5 Copperwash nodes each teaching one concept, with playtest notes (GB-015)
  - [ ] 7.6 Mission objectives beyond survival (GB-057)
  - [ ] 7.7 Illustrated campaign map
  - [ ] 7.8 Ironwood and Sunken art records in the manifest
  - [ ] 7.9 Offline Boss Hunt lifecycle and shared Scrapmaw encounter configuration (GB-072)
    - Gate: start after Phase 05's playable vertical slice. Preserve the campaign Scrapmaw mission.
  - [ ] 7.10 Deterministic Scrapmaw phases, attack scheduling and readable telegraphs (GB-073)
    - Use fixed ticks, stable ordering and cross-engine fixtures; animation never resolves damage.
  - [ ] 7.11 Bounded boss support groups and validated difficulty profiles (GB-074)
  - [ ] 7.12 Idempotent boss rewards, mastery and safe encounter recovery (GB-075)
  - [ ] 7.13 Boss Hunt hub, intelligence, preparation, combat and results UI (GB-076)
    - Only list implemented bosses/rewards; portrait and landscape review required.
  - _Requirements: 7_

- [ ] 8. Phase 08 — Expanded gamification
  - [x] 8.1 Daily contracts and the weekly event with once-only claims (GB-014)
  - [x] 8.2 Overclock Streak, star chests, Supply Log and Vanguard Drop (GB-020)
  - [ ] 8.3 Device check and playtest of the rewards (GB-020)
  - [ ] 8.4 Data-driven daily and weekly pools with a completion chest (GB-032)
    - Session 97–98: shared contract definitions include event type, unlock threshold and selection counts; Flutter deterministically selects and persists daily/weekly IDs, tracks weekly contracts and ledger-claims one completion chest. Kept unchecked pending runtime verification.
  - [ ] 8.5 Achievements and rotating weekly rule sets (GB-023)
    - Session 99: versioned achievement definitions, cosmetic badge progress, and deterministic weekly rule sets added to Flutter. Kept unchecked pending runtime verification.
  - [ ] 8.6 Loadout selection before a mission (GB-054)
  - [ ] 8.7 XP, levels, hero mastery and gear collection
    - Session 114 design scope: preserve Rivet as the free starter and baseline; rarity is independent from rank; permanent gear levels do not change in-match tier or network rules. No implementation starts before ART-B and Phase 05 exit.
  - [ ] 8.8 Hero catalogue, ownership and save migration with starter Rivet grant (GB-077)
  - [ ] 8.9 Recruitment, hero fragments and duplicate conversion (GB-078)
  - [ ] 8.10 Training, rank progression and deterministic effective stats (GB-079)
  - [ ] 8.11 Talents, equipment and immutable mission loadout snapshots (GB-080)
  - [ ] 8.12 Gear ownership and permanent upgrades, separate from board tier (GB-081)
  - [ ] 8.13 Interruption-safe chest inventory and earned reward tables (GB-082)
    - Paid chests use fixed contents or player choice; no paid randomness.
  - [ ] 8.14 Free Forge Pass track and claim history (GB-083)
    - Elite entitlement waits for verified purchase services in Phase 13; no client-side entitlement grants.
  - [ ] 8.15 Cross-engine progression, save and reward parity (GB-084)
  - _Requirements: 8_

- [ ] 9. Phase 09 — LiveOps and rotating events
  - [x] 9.1 Scrapstorm offline weekly best-score event
  - [ ] 9.2 Event engine with lifecycle states and claim windows (GB-033)
  - [ ] 9.3 Scrapstorm v2, Gear Frenzy and Engineering Trials (GB-033)
  - _Requirements: 9_

- [ ] 10. Phase 10 — Economy and persistence hardening
  - [x] 10.1 Idempotent ledger with separated currencies in both engines (GB-027)
  - [x] 10.2 Save v3 with v1/v2 migration, two-slot recovery and a clock guard (GB-028)
  - [x] 10.3 Checkpoints restore mission claim keys, so nothing pays twice (GB-053)
  - [ ] 10.4 Transaction tests for ad rewards, purchase delivery, refunds and interrupted transactions
  - [ ] 10.5 Account-linked wallet reconciliation design
  - _Requirements: 10_

- [ ] 11. Phase 11 — Advertising integration
  - [x] 11.1 Shared ad policy in both engines with fixtures (GB-029)
  - [x] 11.2 Mock rewarded provider that grants exactly once (GB-029)
  - [ ] 11.3 Google Mobile Ads with test units only (GB-034)
    - Blocked on an AdMob account and a device build
  - [ ] 11.4 UMP consent and privacy options
  - [ ] 11.5 Rewarded placements and interstitials wired through the policy
  - [ ] 11.6 Ad failure and lifecycle handling verified on a device
  - _Requirements: 11_

- [ ] 12. Phase 12 — Backend and cloud services
  - [ ] 12.1 Backend evaluation (Firebase services, only what is needed)
    - Blocked on account decisions
  - [ ] 12.2 Identity, account linking and cloud save reconciliation
  - [ ] 12.3 Server-verified rewards, trusted time and validated remote config
  - _Requirements: 12_

- [ ] 13. Phase 13 — In-app purchases
  - [ ] 13.1 Store products with fixed contents and localized prices
    - Blocked on store accounts and Phase 12
  - [ ] 13.2 Purchase flow with server verification, granted once (GB-035)
  - [ ] 13.3 Restore, refund and revoke reconciliation
  - [ ] 13.4 Supply Depot UI
  - _Requirements: 13_

- [ ] 14. Phase 14 — Audio, onboarding and accessibility
  - [x] 14.1 Prototype accessibility basics: telegraphs use shape and "!" rather than color alone; the SP bar reports numeric semantics
  - [ ] 14.2 Audio: gears, combat, UI and music, with lifecycle handling
  - [ ] 14.3 Playable onboarding tutorial
  - [ ] 14.4 Accessibility settings: volume, haptics, reduced motion, readable type, large targets
  - _Requirements: 14_

- [ ] 15. Phase 15 — Performance and QA
  - [ ] 15.1 Device matrix and aspect ratios from 4:3 to 21:9
    - Needs physical phones and tablets; only the Pixel 10 Pro XL emulator exists today
  - [ ] 15.2 Profiling with measured FPS, memory and draw calls
  - [ ] 15.3 Full regression including device integration
  - [ ] 15.4 Baseline and app smoke test on a physical ARM64 Android phone
    - `flutter test integration_test/baseline_device_test.dart -d <phone>` and the `flutter drive --profile` run; the emulator run in session 18 was x86_64
    - On the emulator, Android logs "Skipped 79–87 frames" during cold start, before any Dart test code runs. That is an emulator start-up figure, not a measurement; measure on a phone in 15.2
  - _Requirements: 15_

- [ ] 16. Phase 16 — Closed testing and soft launch
  - [ ] 16.1 Closed test build distributed
  - [ ] 16.2 Privacy-conscious metrics and observation plan
  - [ ] 16.3 Tuning from test evidence
  - _Requirements: 16_

- [ ] 17. Phase 17 — Commercial release
  - [ ] 17.1 Store listing, privacy policy and data-safety forms
  - [ ] 17.2 Signed release builds with production configuration
  - [ ] 17.3 Monetization review and release approval
  - _Requirements: 17_

- [ ] 18. Phase 18 — Post-launch operations
  - [ ] 18.1 Monitoring for stability, economy and events
  - [ ] 18.2 Gradual content expansion
  - _Requirements: 18_

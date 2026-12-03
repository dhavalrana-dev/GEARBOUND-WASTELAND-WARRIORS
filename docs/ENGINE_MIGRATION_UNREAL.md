# Unreal Engine migration decision

**Decision date:** 2026-12-02  
**Decision:** Replace Unity as the target runtime with **Unreal Engine 5.8**.

The owner’s Epic Games Launcher screenshot shows Unreal Engine 5.8 downloading and Quixel Bridge/Fab plugin installs queued. The owner says setup is on D:. This records the requested target; it does not verify the completed installation, its exact path, Android support components, or a project build.

## What remains authoritative

- `shared/` versioned JSON remains the source of tunable rules and content.
- Stable IDs, fixed 30 Hz integer ticks, deterministic event order, seeded randomness, offline campaign behavior, and wallet idempotency remain required.
- Python reference rules and the existing fixture files remain independent behavioral checks.
- The Flutter/Flame application remains a working prototype and comparison client during migration.
- `unity/` and its C# tests remain historical/legacy comparison material. Unity is no longer the shipping target or the runtime that satisfies new engine acceptance criteria.

## Migration order

1. After the owner’s install finishes, record the installed UE version and exact D: path. Verify the Android toolchain/components without changing SDK licenses on the owner’s behalf.
2. Create the `unreal/` project and confirm that an empty Android development build opens on the Xiaomi 14. Record actual build output and limitations.
3. Port deterministic gameplay and economy rules to presentation-free Unreal C++. Replay the existing network, workshop, reward, and combat fixtures. Keep frame rate, UObject lifecycle, rendering and UI out of simulation decisions.
4. Build one portrait playable mission (the game is portrait only since 2026-12-03) with campaign entry, workshop, deterministic combat, results, and local save/recovery.
5. Re-run the ART-B benchmark in Unreal. Flutter captures and the recent Xiaomi defeat screen are useful prototype/layout references, but they do not constitute Unreal visual approval or Unreal performance evidence.
6. Only after the Unreal vertical slice and ART-B gate are accepted, expand production art, campaign content, Boss Hunt, collection progression, and monetization integrations.

## Current gates

- Verified (2026-12-02/03): UE 5.8.4 at `D:\Epic Games\UE_5.8`; `unreal/Gearbound.uproject` builds; the `GearboundCore` C++ port passes every shared fixture (standalone runner and `Gearbound.Core.*` automation tests); an Android development APK installs and launches on the Xiaomi 14 (steps 1–3).
- ART-B passed in Unreal (portrait) on 2026-12-03 with a first Xiaomi 14 reading, so Phase 04 is 12/12. The items not yet in the Unreal scene carry forward (`tasks.md` 4.12).
- The owner asked for the ART-B benchmark scene in Unreal next (2026-12-03) and chose 3D cards + UMG (`RENDERING_ARCHITECTURE.md` §5a). Its battlefield and HUD are built ahead of the full step 4 mission, which still needs campaign entry, the workshop and save/recovery.
- Existing Unity and Flutter test results are legacy evidence. They are not evidence that the Unreal project builds or matches fixtures.

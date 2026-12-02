# Boss Hunt Mode

**Status:** proposed Phase 07 content, not implemented. This document translates the 2026-12-02 Boss Fight proposal into a scope that preserves the current deterministic campaign and the ART-B/vertical-slice gate.

## Current implementation

- Scrapmaw exists as boss.scrapmaw in shared enemy data and appears in the Copperwash campaign.
- Existing combat supports a configured wind-up and lane cleave. It has no standalone boss catalogue, attack phase machine, boss difficulty, boss mastery or Boss Hunt UI.
- Flutter and Unity share the 30 Hz battle rules and deterministic combat fixtures. Boss behavior must use that contract.
- The Scrapmaw concept and recent isolated cutout remain concept art. They are not approved runtime production art.

## Mode boundary

Boss Hunt is a permanent offline mode, separate from the campaign route, using a boss-specific encounter definition and reward namespace. It reuses the current workshop, gear network, combat simulation, hero command, wallet ledger and art pipeline. It does not fork a second combat engine.

Unlock the first Scrapmaw challenge after clearing the existing Copperwash boss node, copperwash-05. The current campaign mission and its rewards remain unchanged. Future bosses stay locked until their definitions, encounters and acquisition rewards exist.

## Encounter flow

1. Open the Boss Hunt hub and select an unlocked boss.
2. Read its attacks, threats and fixed reward preview.
3. Select a supported hero/loadout and difficulty.
4. Build the 5×5 factory in preparation.
5. Fight configured support waves and the boss through bounded intermissions.
6. Read the result and claim first-clear, repeatable and mastery rewards through the ledger.

The proposal's five-stage structure (support waves, mixed pressure, elite or mini-boss, boss arrival, final phase) is a configuration hypothesis. Scrapmaw's first encounter may use fewer stages if playtesting shows that this gives a clearer, shorter first challenge.

## Scrapmaw behavior

Implement Scrapmaw first. Its attack scheduler is a deterministic state machine inside the simulation, with explicit Idle, Wind-up, Active and Recovery states. Attack eligibility, target/lane selection, phase changes, reinforcements and damage resolve in fixed tick order. Presentation subscribes to simulation events; animation never determines damage.

The proposed three phases use configurable health thresholds and attack sets:

- **Armored Assault:** readable cleave and reinforced plating.
- **Scrapstorm:** wider lane pressure and bounded raider reinforcements.
- **Reactor Break:** a faster final pattern with a clear recovery window.

These names and the example attack patterns are design proposals. Exact thresholds, timings, damage, cooldowns and simultaneous-threshold behavior remain shared tuning data and require balance evidence. At least one warning interval must be actionable; a boss cannot attack without its configured telegraph.

Only one boss scheduler may run per encounter. Reinforcements obey existing unit/projectile caps and use stable spawn order and the encounter seed. Any temporary gear disruption must be explicit, bounded and removable; the initial Scrapmaw implementation should not disable the whole factory.

## Difficulty and progression

Offer Normal first. Hard and Expert unlock from validated clears and use versioned encounter profiles, not ad hoc multipliers in UI. Difficulty may change enemy groups, attack timing or health only after each profile has a strategy and is playtested against a minimum and invested factory.

Persist per-boss unlock, attempts, victories, best result, first-clear claim, mastery points and idempotent reward keys. First-clear, repeatable, mastery, optional-objective and event rewards are separate. A practice run can suppress repeatable rewards. Weekly Titan and Boss Rush are later features, after multiple boss encounters and the offline mode have been validated.

The initial Scrapmaw reward table must use implemented items only. Do not award Torque fragments, boss chests or gear cards until those definitions and inventory transactions exist. No paid random reward is permitted. Ads never interrupt combat, warnings, placement or reward settlement.

## Save and recovery

Persist the boss ID and definition version, difficulty, encounter seed, stage/wave, simulation state, loadout snapshot, reward settlement and progression claims. Start with the existing safe wave-boundary checkpoint policy unless full mid-wave serialization is implemented and parity-tested. Restarting cannot reroll attacks, duplicate summons or grant a first-clear reward twice.

## Art and UI

The first UI includes Boss Hunt hub, boss card/locked preview, intelligence, difficulty/reward preview, preparation, combat HUD, victory and defeat states, and mastery. Support portrait and landscape. Keep phase thresholds and attack warnings readable without hiding hero commands, the board or lane state.

Boss art follows Tactile Industrial Comic 2.5D and the existing asset lifecycle. ART-B and Phase 05 production approval remain prerequisites for production-scale Scrapmaw rigging, attacks, damage states, effects and reward art. Concept cutouts may only appear in review-only builds until approved.

## Delivery order

1. Finish ART-B and the validated vertical slice; preserve the campaign's existing Scrapmaw behavior.
2. Audit wave ordering, current boss fixture, status caps, checkpoint semantics and reward transactions.
3. Add versioned Boss Hunt and boss-attack schemas plus shared Scrapmaw encounter configuration.
4. Implement the deterministic attack/phase state machine in Dart and C#, with cross-engine fixtures and unchanged old traces.
5. Add support-wave/difficulty profiles and fixed, idempotent rewards/mastery.
6. Add the Boss Hunt screens and loadout integration.
7. Integrate approved art, then complete physical-device gameplay and performance review.
8. Add other bosses, Weekly Titan and Boss Rush only after Scrapmaw passes the mode gate.

## Acceptance evidence

- Shared configuration and validators reject illegal attacks, invalid thresholds, over-cap spawns and unknown reward IDs.
- C# and Dart produce identical phase, attack, spawn, damage, victory and reward traces for fixed seeds.
- Wind-up warnings are visible before damage, including after save/restore; no visual animation changes simulation timing.
- Repeated or interrupted reward settlement never double pays; no reward can refer to unavailable content.
- The original campaign Scrapmaw fixtures and combat traces remain unchanged.
- Portrait/landscape, reduced-motion and device performance evidence is recorded before the mode is approved.

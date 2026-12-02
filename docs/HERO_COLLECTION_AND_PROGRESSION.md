# Hero Collection and Progression

**Status:** proposed system design; implementation is gated behind the ART-B benchmark and the production vertical slice. This document consolidates the character-collection and upgrade proposals from 2026-12-02. Values shown in the pasted proposals are starting hypotheses, not approved balance.

## Current implementation

- shared/heroes/heroes.json defines only hero.rivet.
- Rivet's current combat baseline is 100 health, 2 armor, 12 damage, an 18-tick attack interval, Wrench Quake, and the existing recovery rule.
- BattleSession accepts a hero ID, special and recovery, but there is no player-owned hero collection, recruitment, training, rank, equipment or talent model.
- Flutter save data is version 6. The wallet ledger owns currency changes; typed item inventory does not exist.
- Gear tier during a mission is a board-state property. Permanent gear collection and account upgrades do not exist.

## Product rules

1. **Preserve the starter.** Migration grants ownership of Rivet for free. A fresh or migrated account at initial rank and level must reproduce every existing Rivet combat trace exactly.
2. **Keep rarity separate from power.** Common heroes remain viable at later campaign levels; rarity describes acquisition and kit complexity, not an automatic combat multiplier.
3. **Only defined heroes are playable or rewardable.** The proposal names Rivet, Torque, Scout, Patch, Ember and Volt as the initial roster. A hero stays unavailable until its shared definition, acquisition route, ability and approved production assets exist.
4. **Keep progression offline and earned-first.** Campaign, achievements and events can award fragments, training materials and gear cards. Paid items, if added in a later approved phase, must have fixed visible contents and verified delivery.
5. **Keep paid randomness forbidden.** Earned chests may use a versioned, seeded reward table with disclosed contents and guaranteed minimums. A real-money or Alloy purchase must grant fixed contents or a player-selected reward.
6. **Route currency through the ledger.** Currency spend and typed inventory grant must be one idempotent transaction. UI code never mutates balances or grants items.
7. **Separate collection progress from board rules.** Permanent gear level never changes an in-match gear's tier, ports, clocks, caps or deterministic network result.

## Proposed model

### Hero catalogue and ownership

Shared, versioned definitions describe stable ID, display name, rarity, combat role, base stats, special, recovery, level curve, rank caps, talent slots and valid equipment slots. Player saves separately store owned heroes, level, rank, XP, fragments, mastery, selected talents and assigned equipment.

Proposed rarity labels are Common, Uncommon, Rare, Epic, Legendary and Mythic. The rank ladder is independent of rarity. The proposed six-rank cap and level caps (10, 20, 30, 40, 50, 60) remain tunable data until a balance probe approves them.

### Recruitment and fragments

- Campaign and validated event rewards can grant a hero directly, a choice reward or hero-specific fragments.
- Duplicate hero cards convert to that hero's fragments; they never create duplicate playable entities.
- Fragment thresholds and recruitment prices are versioned shared data. The sample prices in the pasted proposal are not locked.
- A hero is not advertised as a chest outcome until that hero is implemented and available.

### Training, ranks and combat stats

- Training XP advances a hero only up to its current rank cap.
- Rank-up requires the configured level threshold, fragments and Workshop Scrap. The transaction consumes and grants atomically.
- Rank, talents and equipment feed a single effective-stat resolver. The resolver uses integer arithmetic, explicit rounding, caps and a stable modifier order.
- Resolve effective stats once when building the mission loadout snapshot. Changes made in a collection screen cannot alter an active encounter.
- Existing starter Rivet data remains the exact level-1/rank-1 baseline. New combat traces cover each new modifier path; existing traces stay byte-for-byte stable.

### Talents, equipment and mastery

- Talents are defined by hero ID and unlock rules; selected talents are saved as IDs and validated when a mission begins.
- Equipment has stable item IDs, slot compatibility, level/rank caps and explicit stat modifiers. One item cannot occupy incompatible slots or be duplicated where the design forbids it.
- Mastery records validated combat and campaign events, not repeated UI actions. Rewards are fixed, idempotent ledger transactions.
- Equipment, talents and mastery may not raise stats beyond shared caps or make the gear factory irrelevant.

### Gear collection

Permanent ownership, card count and account upgrade level are separate from a gear instance placed on the 5×5 board. Unlocks should broaden choices first. Any permanent stat benefit must be configured, capped and evaluated against deterministic fixtures.

### Chests and Forge Pass

Chest inventory persists before its reveal animation. The reward outcome is written before animation begins and uses an idempotency key, so interruption or replay cannot reroll or double grant. Reward tables are versioned; paid chests use fixed contents or choice rewards.

Forge Pass has free and Elite tracks. Free rewards work offline. Elite rewards require a verified entitlement; the client never grants the entitlement itself. Do not wire pass purchases or ads before the project's backend, consent, store and monetization gates are met.

## Save migration

The first implementation requires save version 7 or later. Migration preserves campaign stars, mission checkpoints, wallet balances, boosters, contracts, achievements, weekly progress and reward keys. It grants hero.rivet ownership without charge and initializes its level/rank to the values that preserve current combat. Migration is forward-compatible; a newer save is never overwritten.

## Screens

Implement incrementally after the vertical slice: Heroes collection and locked preview; hero detail; training and rank-up; talents and equipment; gear collection and detail; chest inventory/reveal; recruitment; loadout; free/Elite season track. Portrait and landscape layouts share the same data and accessible state names.

## Delivery order and gates

1. ART-B and the Phase 05 vertical slice remain the current production gate. Do not expand the art roster or ship a recruitment economy before those gates.
2. Phase 08 foundation: catalog, ownership, Rivet migration, typed inventory and shared fixtures.
3. Phase 08 recruitment, fragments and training/rank-up; verify transaction recovery and balance.
4. Phase 08 talents, equipment, mission loadout snapshots and permanent gear collection.
5. Phase 08 chest inventory/reward reveal; add earned-random tables only after seeded, disclosed, interruption-safe behavior is proven.
6. Phase 09 Forge Pass/event progression; Phase 12/13 verified services are prerequisites for paid Elite entitlements.
7. Both engines must agree on shared rules and effective stats before new heroes or upgraded combat are enabled.

## Acceptance evidence

- Versioned schemas validate all definitions and reject unknown IDs, invalid ranks, incompatible equipment and out-of-range modifiers.
- Save migration tests cover old versions, Rivet ownership, corruption recovery and interrupted writes.
- Ledger tests cover insufficient resources, duplicate calls, interruption and rollback of combined currency/item transactions.
- Shared fixtures prove the same hero loadout, effective stats and combat outcome in Dart and C#.
- Existing starter Rivet combat traces remain unchanged.
- No paid randomized reward, UI balance mutation, unsupported hero grant or unverified entitlement exists.
- New art does not enter production status until it passes the existing ART gates.

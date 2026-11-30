# Hero action evaluation

**Updated:** 2026-11-30
**Scope:** Phase 03 task 3.9. This records a vertical-slice decision; it does not authorize new animation or production art.

## Current player actions

- **Lane shift:** the player moves Rivet between the three lanes. It is immediate, has no cooldown, and is the counter to lane telegraphs such as Scrapmaw's cleave.
- **Basic melee:** Rivet automatically attacks the nearest valid enemy in the same lane. Distance ties resolve by stable entity ID; the authored attack interval controls cadence. The player steers targeting by changing lanes.
- **Wrench Quake:** a validated, queued special spends the full SP bar and applies its shared, deterministic damage, knockback and stun values at the next tick.

## Candidates

| Candidate | Player value | Cost or risk | Decision |
|---|---|---|---|
| Dash | Could add an emergency reposition during a committed attack. | Lane shift already dodges lane telegraphs. A useful dash needs a direction, bounds, cooldown, interruption rules, clear input and animation; current encounters do not demonstrate a gap it would fill. | Defer until an authored encounter proves lane shift is insufficient. |
| Heavy attack | Could add a deliberate burst between basic attacks. | Rivet already has an active burst special. Another attack command needs a distinct resource or timing rule and damage/balance evidence, or it risks duplicating Wrench Quake and displacing gear strategy. | Defer pending a balance probe and a defined distinction from the special. |
| Auto-attack | Keeps the hero useful while players operate the workshop-driven army. | Needs clear target feedback, but no extra button or resource. | Keep as the basic attack model. Current nearest-target selection and stable tie-break are sufficient for this slice. |

## Decision

For the Phase 03 vertical slice, keep **lane shift + assisted auto-attack + Wrench Quake**. Do not add dash or heavy attack yet. This preserves the active-play pillar without adding redundant controls or unmeasured hero damage. Reopen the decision only when a mission demonstrates a counterplay gap or balance data shows the hero needs another action.

## Follow-up gates

- Use authored encounter probes (GB-051) to show where lane shift and Wrench Quake fail to provide enough counterplay.
- If a new action is justified, define its shared data, fixed-tick ordering, UI control, tutorial affordance and cross-engine trace before producing its animation.
- Keep all art under the ART-B production gate in `docs/ART_DIRECTION.md`.

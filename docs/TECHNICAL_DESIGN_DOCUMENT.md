# Technical design document

## Runtime boundaries
Shared JSON defines tunable content. Engine-independent simulation owns board occupancy, connectivity, output clocks, combat state, wave progression, IDs, and seeded randomness. Unreal Engine 5.8 is the target runtime; its C++ core and presentation are pending. Flutter/Flame is the current prototype and comparison client. Unity C# is legacy migration reference only. See `ENGINE_MIGRATION_UNREAL.md`.

## Time and ordering
- Target simulation: 30 integer ticks per second; rendering is independent.
- Each tick processes, in order: scheduled spawns → player commands → movement → target selection → attacks/projectiles → damage/status → deaths/rewards → gear outputs → mission conditions.
- Use integer health and damage; round modifiers once, downward, after multiplication. Stable entity IDs break ties.
- RNG uses a versioned shared xorshift32 contract. Do not consume random values for presentation.

## Coordinate model
- Board cells use integer `(x,y)` with origin at upper left; orthogonal cardinal adjacency only.
- Battlefield uses `lane ∈ {0,1,2}` and integer horizontal position in millimeters relative to the fortress. Right is positive toward enemies. Screen projection is presentation-only; lane changes preserve horizontal position.

## Power network
See `MECHANICAL_ENGINE.md`. Recompute the whole small 5×5 graph after each edit; correctness is preferred to premature incremental caching. Outputs take effect on the next simulation tick.

## Persistence and data
Shared data schemas are versioned. Save only stable IDs, board layout, mission state, resource totals, RNG state, and tick number. Migrations are pure functions and save writes use temporary-file replacement.

## Engine decision
Unreal Engine 5.8 is the selected target. The owner reports that installation is in progress on D:, but the editor path, Android components, Unreal project, and build are not yet verified. Do not make Unity the target for new client work. Keep existing C# and Flutter implementations as references while the Unreal C++ core is ported and checked against shared fixtures.

// Fixed-tick lane combat, ported from unity/Assets/Game/Core/CombatSimulation.cs.
// Each tick: move in entity ID order, then pick targets, then resolve hits by target ID and attacker ID.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/SeededRandom.h"
#include "GearboundCore/SharedData.h"

#include <functional>
#include <string_view>
#include <utility>
#include <vector>

namespace gearbound::core
{
	enum class CombatFaction { Friendly, Enemy };
	enum class CombatState { Idle, Moving, AcquiringTarget, Attacking, Recovering, Stunned, KnockedBack, Dying, Dead };

	/// Lowercase state name, as written into combat traces ("knockedback", "attacking", ...).
	GEARBOUNDCORE_API std::string_view CombatStateName(CombatState state);

	struct GEARBOUNDCORE_API CombatantStats
	{
		int health = 1;
		int armor = 0;
		int damage = 1;
		int attackRangeMm = 0;
		int movementMmPerTick = 0;
		int attackIntervalTicks = 1;
		int shield = 0;
		int damageReductionPercent = 0;
		/// Ticks between committing to an attack and the hit landing (0 = instant hit). Must be shorter than the interval.
		int windupTicks = 0;
		/// When true, a wind-up hit lands on every opponent in range in the lane.
		bool cleave = false;
	};

	struct GEARBOUNDCORE_API Combatant
	{
		Combatant(int inId, CombatFaction inFaction, int inLane, int inPositionMm, const CombatantStats& stats)
			: id(inId), faction(inFaction), lane(inLane), positionMm(inPositionMm), health(stats.health), maxHealth(stats.health),
			  armor(stats.armor), damage(stats.damage), damageReductionPercent(stats.damageReductionPercent), shield(stats.shield),
			  attackRangeMm(stats.attackRangeMm), movementMmPerTick(stats.movementMmPerTick), attackIntervalTicks(stats.attackIntervalTicks),
			  windupTicks(stats.windupTicks), cleave(stats.cleave) {}

		/// True when the stats are inside the ranges the C# constructor enforces.
		static bool ValidStats(int id, int lane, const CombatantStats& stats);

		int id;
		CombatFaction faction;
		int lane;
		int positionMm;
		int health;
		int maxHealth;
		int armor;
		int damage;
		int damageReductionPercent;
		int shield;
		int attackRangeMm;
		int movementMmPerTick;
		int attackIntervalTicks;
		int windupTicks;
		bool cleave;
		int attackCooldownTicks = 0;
		int stunRemaining = 0;
		/// Ticks until a committed attack lands; the telegraph is visible while this is above 0.
		int windupRemaining = 0;
		CombatState state = CombatState::Idle;

		bool IsAlive() const { return health > 0; }
	};

	/// A friendly projectile travelling down a lane from the fortress line.
	struct GEARBOUNDCORE_API Projectile
	{
		int id;
		int lane;
		int positionMm;
		int speedMmPerTick;
		int damage;
	};

	class GEARBOUNDCORE_API CombatSimulation
	{
	public:
		explicit CombatSimulation(int fortressHealth = 100, int worldLengthMm = 20000,
			CombatRules rules = CombatRules::Disabled(), uint32_t randomSeed = 1u);

		/// Living and dead combatants, always in entity ID order.
		const std::vector<Combatant>& Combatants() const { return combatants; }
		Combatant* Find(int combatantId);
		const Combatant* Find(int combatantId) const;

		int TickIndex() const { return tickIndex; }
		int FortressHealth() const { return fortressHealth; }
		int FortressMaxHealth() const { return fortressMaxHealth; }
		/// Sets the fortress health when a mission checkpoint is restored (BattleSession::RestoreCheckpoint checks the range).
		void RestoreFortressHealth(int value) { fortressHealth = value; }
		int WorldLengthMm() const { return worldLengthMm; }
		const CombatRules& Rules() const { return rules; }
		uint32_t RandomState() const { return random.State(); }
		int RandomDraws() const { return random.Draws(); }
		bool IsDefeated() const { return fortressHealth <= 0; }
		void ResetRandomSeed(uint32_t seed) { random = SeededRandom(seed); }

		/// Adds a combatant in ID order; false if the ID was ever used.
		bool Add(const Combatant& combatant);
		/// Removes matching combatants without killing them; IDs stay reserved.
		int Withdraw(const std::function<bool(const Combatant&)>& predicate);
		bool MoveLane(int combatantId, int lane);

		/// Hard cap on live projectiles; firing beyond it is refused.
		int maxActiveProjectiles = 24;
		const std::vector<Projectile>& Projectiles() const { return projectiles; }
		/// Launches a friendly projectile. Hits use attacker ID -projectileId, so they sort before unit hits.
		/// Lane must be 0-2 and speed and damage positive.
		bool FireProjectile(int lane, int startMm, int speedMmPerTick, int damage);

		/// Unit hits resolved during the most recent Tick, in resolution order (fortress hits excluded).
		const std::vector<std::pair<int, int>>& LastHits() const { return lastHits; }
		const std::vector<std::pair<int, int>>& LastCriticalHits() const { return lastCriticalHits; }
		/// Attacks committed during the most recent Tick, as (attacker ID, target ID); target 0 is the fortress.
		const std::vector<std::pair<int, int>>& LastAttackStarts() const { return lastAttackStarts; }

		/// Damages every living combatant of the faction in the lane within the radius, in entity ID order.
		int AreaDamage(CombatFaction faction, int lane, int centerMm, int radiusMm, int damage, int knockbackMm = 0, int stunTicks = 0);
		/// Targets affected by the most recent AreaDamage call, in stable entity ID order.
		const std::vector<int>& LastAreaDamageTargets() const { return lastAreaDamageTargets; }

		void Tick();

	private:
		struct DamageEvent
		{
			int targetId;
			int attackerId;
			int damage;
		};

		static const Combatant* FindTarget(const Combatant& attacker, const std::vector<Combatant*>& candidates);
		static void ReleaseWindup(const Combatant& unit, const std::vector<Combatant*>& living, std::vector<DamageEvent>& events);
		static void ApplyDamage(Combatant& target, int rawDamage);
		bool RollCritical();
		void ApplyControlEffect(Combatant& target, int centerMm, int knockbackMm, int stunTicks);

		std::vector<Combatant> combatants;
		std::vector<int> usedIds;
		std::vector<Projectile> projectiles;
		std::vector<std::pair<int, int>> lastHits;
		std::vector<std::pair<int, int>> lastCriticalHits;
		std::vector<std::pair<int, int>> lastAttackStarts;
		std::vector<int> lastAreaDamageTargets;
		int nextProjectileId = 1;
		int tickIndex = 0;
		int fortressHealth;
		int fortressMaxHealth;
		int worldLengthMm;
		CombatRules rules;
		SeededRandom random;
	};
}

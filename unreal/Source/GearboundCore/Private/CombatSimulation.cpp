#include "GearboundCore/CombatSimulation.h"

#include <algorithm>
#include <cstdlib>

namespace gearbound::core
{
	std::string_view CombatStateName(CombatState state)
	{
		switch (state)
		{
		case CombatState::Idle: return "idle";
		case CombatState::Moving: return "moving";
		case CombatState::AcquiringTarget: return "acquiringtarget";
		case CombatState::Attacking: return "attacking";
		case CombatState::Recovering: return "recovering";
		case CombatState::Stunned: return "stunned";
		case CombatState::KnockedBack: return "knockedback";
		case CombatState::Dying: return "dying";
		case CombatState::Dead: return "dead";
		}
		return "unknown";
	}

	bool Combatant::ValidStats(int id, int lane, const CombatantStats& stats)
	{
		if (stats.windupTicks < 0 || (stats.windupTicks > 0 && stats.windupTicks >= stats.attackIntervalTicks)) return false;
		if (id <= 0 || lane < 0 || lane > 2) return false;
		if (stats.health <= 0 || stats.armor < 0 || stats.damage <= 0 || stats.attackRangeMm < 0 || stats.movementMmPerTick < 0
			|| stats.attackIntervalTicks < 1 || stats.shield < 0)
			return false;
		return stats.damageReductionPercent >= 0 && stats.damageReductionPercent <= 80;
	}

	CombatSimulation::CombatSimulation(int inFortressHealth, int inWorldLengthMm, CombatRules inRules, uint32_t randomSeed)
		: fortressHealth(inFortressHealth), fortressMaxHealth(inFortressHealth), worldLengthMm(inWorldLengthMm), rules(inRules), random(randomSeed)
	{
	}

	Combatant* CombatSimulation::Find(int combatantId)
	{
		for (Combatant& unit : combatants)
			if (unit.id == combatantId) return &unit;
		return nullptr;
	}

	const Combatant* CombatSimulation::Find(int combatantId) const
	{
		for (const Combatant& unit : combatants)
			if (unit.id == combatantId) return &unit;
		return nullptr;
	}

	bool CombatSimulation::Add(const Combatant& combatant)
	{
		if (std::find(usedIds.begin(), usedIds.end(), combatant.id) != usedIds.end()) return false;
		usedIds.push_back(combatant.id);
		const auto at = std::upper_bound(combatants.begin(), combatants.end(), combatant.id,
			[](int value, const Combatant& unit) { return value < unit.id; });
		combatants.insert(at, combatant);
		return true;
	}

	int CombatSimulation::Withdraw(const std::function<bool(const Combatant&)>& predicate)
	{
		const auto before = combatants.size();
		combatants.erase(std::remove_if(combatants.begin(), combatants.end(), predicate), combatants.end());
		return static_cast<int>(before - combatants.size());
	}

	bool CombatSimulation::MoveLane(int combatantId, int lane)
	{
		if (lane < 0 || lane > 2) return false;
		Combatant* unit = Find(combatantId);
		if (unit == nullptr || !unit->IsAlive()) return false;
		unit->lane = lane;
		return true;
	}

	bool CombatSimulation::FireProjectile(int lane, int startMm, int speedMmPerTick, int damage)
	{
		if (lane < 0 || lane > 2 || speedMmPerTick < 1 || damage < 1) return false;
		if (static_cast<int>(projectiles.size()) >= maxActiveProjectiles) return false;
		projectiles.push_back({ nextProjectileId++, lane, startMm, speedMmPerTick, damage });
		return true;
	}

	int CombatSimulation::AreaDamage(CombatFaction faction, int lane, int centerMm, int radiusMm, int damage, int knockbackMm, int stunTicks)
	{
		lastAreaDamageTargets.clear();
		if (knockbackMm < 0 || stunTicks < 0) return 0;
		std::vector<int> targetIds;
		for (const Combatant& unit : combatants)
			if (unit.IsAlive() && unit.faction == faction && unit.lane == lane && std::abs(unit.positionMm - centerMm) <= radiusMm)
				targetIds.push_back(unit.id);
		for (const int targetId : targetIds)
		{
			Combatant& target = *Find(targetId);
			lastAreaDamageTargets.push_back(targetId);
			ApplyDamage(target, damage);
			if (target.health <= 0) target.state = CombatState::Dead;
			else ApplyControlEffect(target, centerMm, knockbackMm, stunTicks);
		}
		return static_cast<int>(targetIds.size());
	}

	void CombatSimulation::Tick()
	{
		if (IsDefeated()) return;
		++tickIndex;
		lastHits.clear();
		lastCriticalHits.clear();
		lastAttackStarts.clear();

		// Combatants are kept in ID order, so this list is already sorted by entity ID.
		std::vector<Combatant*> living;
		for (Combatant& unit : combatants)
			if (unit.IsAlive()) living.push_back(&unit);

		// Phase 1: advance cooldowns and movement in stable entity order, all from start-of-tick positions.
		std::vector<int> startPositions;
		std::vector<int> nextPositions(living.size());
		for (const Combatant* unit : living) startPositions.push_back(unit->positionMm);
		for (size_t i = 0; i < living.size(); ++i)
		{
			Combatant& unit = *living[i];
			if (unit.stunRemaining > 0)
			{
				--unit.stunRemaining;
				nextPositions[i] = startPositions[i];
				unit.state = CombatState::Stunned;
				continue;
			}
			if (unit.attackCooldownTicks > 0) --unit.attackCooldownTicks;
			bool hasNearbyTarget = false;
			for (size_t t = 0; t < living.size() && !hasNearbyTarget; ++t)
			{
				const Combatant& target = *living[t];
				hasNearbyTarget = target.IsAlive() && target.faction != unit.faction && target.lane == unit.lane
					&& std::abs(startPositions[t] - startPositions[i]) <= unit.attackRangeMm;
			}
			const int start = startPositions[i];
			const bool atFortress = unit.faction == CombatFaction::Enemy && start <= 0;
			const bool atEnemyBoundary = unit.faction == CombatFaction::Friendly && start >= worldLengthMm;
			// A unit winding up an attack holds its position until the hit lands.
			if (!hasNearbyTarget && !atFortress && !atEnemyBoundary && unit.movementMmPerTick > 0 && unit.windupRemaining == 0)
			{
				const int step = unit.faction == CombatFaction::Friendly ? unit.movementMmPerTick : -unit.movementMmPerTick;
				nextPositions[i] = std::max(0, std::min(worldLengthMm, start + step));
				unit.state = CombatState::Moving;
			}
			else
			{
				nextPositions[i] = start;
				unit.state = CombatState::Idle;
			}
		}
		for (size_t i = 0; i < living.size(); ++i) living[i]->positionMm = nextPositions[i];

		// Phase 2: select targets and schedule hits after all movement is complete.
		std::vector<DamageEvent> events;
		std::vector<int> spentProjectiles;
		for (Projectile& shot : projectiles)
		{
			const int from = shot.positionMm;
			const int to = std::min(worldLengthMm, from + shot.speedMmPerTick);
			const Combatant* hit = nullptr;
			for (const Combatant* unit : living)
			{
				if (!unit->IsAlive() || unit->faction != CombatFaction::Enemy || unit->lane != shot.lane
					|| unit->positionMm < from || unit->positionMm > to)
					continue;
				if (hit == nullptr || unit->positionMm < hit->positionMm) hit = unit;
			}
			if (hit != nullptr)
			{
				events.push_back({ hit->id, -shot.id, shot.damage });
				spentProjectiles.push_back(shot.id);
			}
			else if (to >= worldLengthMm) spentProjectiles.push_back(shot.id);
			else shot.positionMm = to;
		}
		projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(), [&](const Projectile& shot)
		{
			return std::find(spentProjectiles.begin(), spentProjectiles.end(), shot.id) != spentProjectiles.end();
		}), projectiles.end());

		for (Combatant* unitPtr : living)
		{
			Combatant& unit = *unitPtr;
			if (unit.stunRemaining > 0 || unit.state == CombatState::Stunned) continue;
			if (unit.windupRemaining > 0)
			{
				// Telegraphed attack: the hit lands when the wind-up ends, on whoever is in range then.
				--unit.windupRemaining;
				unit.state = CombatState::Attacking;
				if (unit.windupRemaining == 0) ReleaseWindup(unit, living, events);
				continue;
			}
			const Combatant* target = FindTarget(unit, living);
			if (target != nullptr)
			{
				if (unit.attackCooldownTicks == 0)
				{
					lastAttackStarts.emplace_back(unit.id, target->id);
					if (unit.windupTicks > 0) unit.windupRemaining = unit.windupTicks;
					else events.push_back({ target->id, unit.id, unit.damage });
					unit.attackCooldownTicks = unit.attackIntervalTicks;
					unit.state = CombatState::Attacking;
				}
				else if (unit.state != CombatState::Moving) unit.state = CombatState::Recovering;
			}
			else if (unit.faction == CombatFaction::Enemy && unit.positionMm <= 0)
			{
				if (unit.attackCooldownTicks == 0)
				{
					lastAttackStarts.emplace_back(unit.id, 0);
					if (unit.windupTicks > 0) unit.windupRemaining = unit.windupTicks;
					else events.push_back({ 0, unit.id, unit.damage });
					unit.attackCooldownTicks = unit.attackIntervalTicks;
					unit.state = CombatState::Attacking;
				}
				else unit.state = CombatState::Recovering;
			}
		}

		// Phase 3: simultaneous hits are resolved by target ID, then attacker ID.
		std::stable_sort(events.begin(), events.end(), [](const DamageEvent& a, const DamageEvent& b)
		{
			return a.targetId != b.targetId ? a.targetId < b.targetId : a.attackerId < b.attackerId;
		});
		for (const DamageEvent& hit : events)
		{
			const bool critical = RollCritical();
			if (critical) lastCriticalHits.emplace_back(hit.attackerId, hit.targetId);
			const int damage = critical ? hit.damage * rules.criticalDamageMultiplier : hit.damage;
			if (hit.targetId == 0) fortressHealth = std::max(0, fortressHealth - damage);
			else
			{
				ApplyDamage(*Find(hit.targetId), damage);
				lastHits.emplace_back(hit.attackerId, hit.targetId);
			}
		}
		for (Combatant& unit : combatants)
			if (unit.health <= 0) unit.state = CombatState::Dead;
	}

	void CombatSimulation::ReleaseWindup(const Combatant& unit, const std::vector<Combatant*>& living, std::vector<DamageEvent>& events)
	{
		if (unit.cleave)
		{
			bool hit = false;
			for (const Combatant* target : living)
			{
				if (target->IsAlive() && target->faction != unit.faction && target->lane == unit.lane
					&& std::abs(target->positionMm - unit.positionMm) <= unit.attackRangeMm)
				{
					events.push_back({ target->id, unit.id, unit.damage });
					hit = true;
				}
			}
			if (hit) return;
		}
		else if (const Combatant* target = FindTarget(unit, living))
		{
			events.push_back({ target->id, unit.id, unit.damage });
			return;
		}
		if (unit.faction == CombatFaction::Enemy && unit.positionMm <= 0)
			events.push_back({ 0, unit.id, unit.damage });
	}

	const Combatant* CombatSimulation::FindTarget(const Combatant& attacker, const std::vector<Combatant*>& candidates)
	{
		// Candidates are in ID order, so keeping the first of equal distances breaks ties by ID.
		const Combatant* best = nullptr;
		int bestDistance = 0;
		for (const Combatant* target : candidates)
		{
			if (!target->IsAlive() || target->faction == attacker.faction || target->lane != attacker.lane) continue;
			const int distance = std::abs(target->positionMm - attacker.positionMm);
			if (distance > attacker.attackRangeMm) continue;
			if (best == nullptr || distance < bestDistance)
			{
				best = target;
				bestDistance = distance;
			}
		}
		return best;
	}

	void CombatSimulation::ApplyDamage(Combatant& target, int rawDamage)
	{
		const int afterArmor = std::max(0, rawDamage - target.armor);
		const int afterReduction = afterArmor * (100 - target.damageReductionPercent) / 100;
		const int remaining = std::max(1, afterReduction);
		const int absorbed = std::min(target.shield, remaining);
		target.shield -= absorbed;
		target.health = std::max(0, target.health - (remaining - absorbed));
	}

	bool CombatSimulation::RollCritical()
	{
		return rules.criticalChancePercent > 0 && random.NextInt(100) < rules.criticalChancePercent;
	}

	void CombatSimulation::ApplyControlEffect(Combatant& target, int centerMm, int knockbackMm, int stunTicks)
	{
		if (knockbackMm > 0)
		{
			const int direction = target.positionMm >= centerMm ? 1 : -1;
			target.positionMm = std::max(0, std::min(worldLengthMm, target.positionMm + direction * knockbackMm));
			target.state = CombatState::KnockedBack;
		}
		if (stunTicks > target.stunRemaining) target.stunRemaining = stunTicks;
	}
}

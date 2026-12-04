#include "GearboundCore/BattleSession.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace gearbound::core
{
	std::string_view BattlePhaseName(BattlePhase phase)
	{
		switch (phase)
		{
		case BattlePhase::Preparation: return "preparation";
		case BattlePhase::Combat: return "combat";
		case BattlePhase::Intermission: return "intermission";
		case BattlePhase::Victory: return "victory";
		case BattlePhase::Defeat: return "defeat";
		}
		return "unknown";
	}

	bool ScheduleWave(const AuthoredWave& wave, std::vector<ScheduledSpawn>& out, std::string& error)
	{
		struct Entry
		{
			int tick;
			int lane;
			int group;
			int k;
			const std::string* enemy;
		};
		std::vector<Entry> entries;
		for (int g = 0; g < static_cast<int>(wave.groups.size()); ++g)
		{
			const WaveGroupDefinition& group = wave.groups[g];
			if (group.count < 1 || group.intervalTicks < 1 || group.firstSpawnTick < 0 || group.lanePattern.empty())
			{
				error = "Wave '" + wave.id + "': spawn group timing is invalid.";
				return false;
			}
			for (int k = 0; k < group.count; ++k)
				entries.push_back({ group.firstSpawnTick + k * group.intervalTicks,
					group.lanePattern[k % group.lanePattern.size()], g, k, &group.enemyId });
		}
		std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b)
		{
			return std::tie(a.tick, a.lane, a.group, a.k) < std::tie(b.tick, b.lane, b.group, b.k);
		});
		out.clear();
		for (const Entry& entry : entries) out.push_back({ entry.tick, entry.lane, *entry.enemy });
		error.clear();
		return true;
	}

	std::string RouteWaveId(const std::string& nodeId, int index)
	{
		return index == 0 ? "wave-" + nodeId : "wave-" + nodeId + "-" + std::to_string(index + 1);
	}

	bool BuildWave(const AuthoredWave& wave, const std::vector<EnemyDefinition>& enemies, WaveDefinition& out, std::string& error)
	{
		std::vector<ScheduledSpawn> schedule;
		if (!ScheduleWave(wave, schedule, error)) return false;
		if (wave.id.empty() || wave.rewardScrap < 0)
		{
			error = "Wave ID is required and its reward cannot be negative.";
			return false;
		}
		WaveDefinition built;
		built.id = wave.id;
		built.rewardScrap = wave.rewardScrap;
		for (const ScheduledSpawn& spawn : schedule)
		{
			const auto enemy = std::find_if(enemies.begin(), enemies.end(), [&](const EnemyDefinition& e) { return e.id == spawn.enemyId; });
			if (enemy == enemies.end())
			{
				error = "Wave '" + wave.id + "' references unknown enemy '" + spawn.enemyId + "'.";
				return false;
			}
			CombatantStats stats;
			stats.health = enemy->health;
			stats.armor = enemy->armor;
			stats.damage = enemy->damage;
			stats.attackRangeMm = enemy->attackRangeMm;
			stats.movementMmPerTick = enemy->movementMmPerTick;
			stats.attackIntervalTicks = enemy->attackIntervalTicks;
			stats.windupTicks = enemy->windupTicks;
			stats.cleave = enemy->cleave;
			if (!Combatant::ValidStats(1, spawn.lane, stats))
			{
				error = "Enemy '" + enemy->id + "' cannot spawn: its stats are outside the combat ranges.";
				return false;
			}
			built.spawns.push_back({ spawn.tick, spawn.lane, stats });
		}
		std::stable_sort(built.spawns.begin(), built.spawns.end(), [](const WaveSpawnEvent& a, const WaveSpawnEvent& b)
		{
			return a.tick != b.tick ? a.tick < b.tick : a.lane < b.lane;
		});
		out = std::move(built);
		error.clear();
		return true;
	}

	CombatantStats GearOutputSystem::InfantryStats()
	{
		CombatantStats stats;
		stats.health = 30;
		stats.armor = 1;
		stats.damage = 5;
		stats.attackRangeMm = 250;
		stats.movementMmPerTick = 40;
		stats.attackIntervalTicks = 24;
		return stats;
	}

	void GearOutputSystem::Tick(const GearBoard& board, const GearNetworkResult& network, CombatSimulation& combat)
	{
		std::vector<const GearNode*> ordered;
		for (const GearNode& node : board.Nodes()) ordered.push_back(&node);
		std::stable_sort(ordered.begin(), ordered.end(), [](const GearNode* a, const GearNode* b)
		{
			return a->y != b->y ? a->y < b->y : a->x < b->x;
		});

		std::vector<std::string> activeGearIds;
		for (const GearNode* gear : ordered)
		{
			if (gear->kind != GearKind::Output || gear->outputKind == GearOutputKind::None) continue;
			activeGearIds.push_back(gear->id);
			auto [it, inserted] = clocks.try_emplace(gear->id);
			GearOutputClock& clock = it->second;
			if (inserted) clock.gearId = gear->id;

			const GearNodeResult* state = network.Find(gear->id);
			if (state == nullptr || state->state != NetworkState::Powered || state->effectiveIntervalTicks < 1)
			{
				clock.status = GearOutputStatus::Inactive;
				continue;
			}

			if (!clock.pendingSpawn) ++clock.progressTicks;
			if (!clock.pendingSpawn && clock.progressTicks < state->effectiveIntervalTicks)
			{
				clock.status = GearOutputStatus::Progressing;
				continue;
			}

			if (gear->outputKind == GearOutputKind::FireProjectile)
			{
				// Turret: one projectile per cycle from the fortress line; holds while the projectile cap is reached.
				if (!combat.FireProjectile(gear->targetLane, 0, gear->projectileSpeedMmPerTick, gear->projectileDamage))
				{
					clock.pendingSpawn = true;
					clock.progressTicks = state->effectiveIntervalTicks;
					clock.status = GearOutputStatus::UnitCapacityReached;
					continue;
				}
				clock.pendingSpawn = false;
				clock.progressTicks = 0;
				clock.status = GearOutputStatus::Produced;
				continue;
			}

			const auto friendlyInLane = std::count_if(combat.Combatants().begin(), combat.Combatants().end(), [&](const Combatant& unit)
			{
				return unit.IsAlive() && unit.faction == CombatFaction::Friendly && unit.lane == gear->targetLane;
			});
			if (friendlyInLane >= unitCapPerLane)
			{
				clock.pendingSpawn = true;
				clock.progressTicks = state->effectiveIntervalTicks;
				clock.status = GearOutputStatus::UnitCapacityReached;
				continue;
			}

			combat.Add(Combatant(nextEntityId++, CombatFaction::Friendly, gear->targetLane, 0, InfantryStats()));
			clock.pendingSpawn = false;
			clock.progressTicks = 0;
			clock.status = GearOutputStatus::Produced;
		}

		for (auto it = clocks.begin(); it != clocks.end();)
		{
			if (std::find(activeGearIds.begin(), activeGearIds.end(), it->first) == activeGearIds.end()) it = clocks.erase(it);
			else ++it;
		}
	}

	CombatantStats BattleSession::DefaultHeroStats()
	{
		CombatantStats stats;
		stats.health = 100;
		stats.armor = 2;
		stats.damage = 12;
		stats.attackRangeMm = 900;
		stats.movementMmPerTick = 35;
		stats.attackIntervalTicks = 18;
		return stats;
	}

	BattleSession::BattleSession(GearBoard inBoard, GearNetworkResult inNetwork, std::vector<WaveDefinition> inWaves, BattleSessionOptions options)
		: board(std::move(inBoard)), network(std::move(inNetwork)), waves(std::move(inWaves)), combat(std::move(options.combat)),
		  outputs(std::move(options.outputs)), special(std::move(options.special)), heroId(options.heroId)
	{
		if (options.heroRecovers) recovery = options.recovery;
		combatSeed = options.combatSeed.has_value() ? *options.combatSeed
			: SeededRandom::SeedFromStableId(waves.empty() ? std::string_view() : std::string_view(waves.front().id));
		if (combat.Find(heroId) == nullptr) combat.Add(Combatant(heroId, CombatFaction::Friendly, 1, 0, DefaultHeroStats()));
	}

	bool BattleSession::HeroAlive() const
	{
		const Combatant* hero = combat.Find(heroId);
		return hero != nullptr && hero->IsAlive();
	}

	bool BattleSession::SpecialReady() const
	{
		return phase == BattlePhase::Combat && !specialQueued && heroSp >= special.spMax && HeroAlive();
	}

	bool BattleSession::UseHeroSpecial()
	{
		if (!SpecialReady()) return false;
		specialQueued = true;
		const Combatant* hero = combat.Find(heroId);
		presentationEvents.push_back({ BattlePresentationEventType::HeroSpecialQueued, elapsedTicks, heroId, 0,
			hero == nullptr ? 0 : hero->lane, hero == nullptr ? 0 : hero->positionMm, 0 });
		return true;
	}

	bool BattleSession::ReplaceBoard(GearBoard edited)
	{
		if (phase != BattlePhase::Preparation && phase != BattlePhase::Intermission) return false;
		board = std::move(edited);
		network = RebuildNetwork(board);
		return true;
	}

	bool BattleSession::MoveHeroToLane(int lane)
	{
		const Combatant* hero = combat.Find(heroId);
		if (hero == nullptr) return false;
		const int previousLane = hero->lane;
		const int positionMm = hero->positionMm;
		if (!combat.MoveLane(heroId, lane)) return false;
		if (lane != previousLane)
			presentationEvents.push_back({ BattlePresentationEventType::HeroLaneChanged, elapsedTicks, heroId, 0, lane, positionMm, 0 });
		return true;
	}

	std::vector<BattlePresentationEvent> BattleSession::DrainPresentationEvents()
	{
		std::vector<BattlePresentationEvent> events = std::move(presentationEvents);
		presentationEvents.clear();
		return events;
	}

	bool BattleSession::RestoreCheckpoint(int checkpointWaveIndex, bool atIntermission, int fortressHealth, int heroLane, int heroHealth, int checkpointHeroSp, int checkpointScrapReward)
	{
		if (phase != BattlePhase::Preparation || elapsedTicks != 0) return false;
		const int waveCount = static_cast<int>(waves.size());
		if (checkpointWaveIndex < 0 || checkpointWaveIndex >= waveCount) return false;
		if (atIntermission && checkpointWaveIndex == waveCount - 1) return false;
		if (fortressHealth < 1 || fortressHealth > combat.FortressMaxHealth()) return false;
		if (heroLane < 0 || heroLane > 2) return false;
		Combatant* hero = combat.Find(heroId);
		// A knocked-out hero (health 0) stays knocked out after a resume.
		if (hero == nullptr || heroHealth < 0 || heroHealth > hero->maxHealth) return false;
		waveIndex = checkpointWaveIndex;
		phase = atIntermission ? BattlePhase::Intermission : BattlePhase::Preparation;
		combat.RestoreFortressHealth(fortressHealth);
		hero->lane = heroLane;
		hero->health = heroHealth;
		hero->positionMm = 0;
		hero->state = heroHealth == 0 ? CombatState::Dead : CombatState::Idle;
		// A checkpoint saved with the hero down restarts the recovery timer.
		heroRecoveryRemaining = heroHealth == 0 && recovery.has_value() ? recovery->ticks : 0;
		heroSp = std::clamp(checkpointHeroSp, 0, special.spMax);
		scrapReward = checkpointScrapReward < 0 ? 0 : checkpointScrapReward;
		return true;
	}

	bool BattleSession::Start()
	{
		if (waves.empty()) return false;
		if (phase == BattlePhase::Intermission)
		{
			++waveIndex;
			nextSpawnIndex = 0;
			waveStartTick = elapsedTicks;
		}
		else if (phase != BattlePhase::Preparation) return false;
		phase = BattlePhase::Combat;
		combat.ResetRandomSeed(SeededRandom::MixSeed32(combatSeed ^ SeededRandom::SeedFromStableId(CurrentWave().id)));
		presentationEvents.push_back({ BattlePresentationEventType::WaveStarted, elapsedTicks, 0, 0, 0, 0, waveIndex });
		return true;
	}

	void BattleSession::Tick()
	{
		if (phase != BattlePhase::Combat) return;
		const WaveDefinition& wave = CurrentWave();
		while (nextSpawnIndex < static_cast<int>(wave.spawns.size()) && wave.spawns[nextSpawnIndex].tick <= elapsedTicks - waveStartTick)
		{
			const WaveSpawnEvent& spawn = wave.spawns[nextSpawnIndex++];
			const int spawnedId = nextEnemyId++;
			if (combat.Add(Combatant(spawnedId, CombatFaction::Enemy, spawn.lane, combat.WorldLengthMm(), spawn.stats)))
				presentationEvents.push_back({ BattlePresentationEventType::UnitSpawned, elapsedTicks, spawnedId, 0, spawn.lane, combat.WorldLengthMm(), 0 });
		}

		// Recovery comes after spawns and before the special and combat, in every engine.
		if (heroRecoveryRemaining > 0)
		{
			--heroRecoveryRemaining;
			if (heroRecoveryRemaining == 0) ReviveHero();
		}

		if (specialQueued)
		{
			specialQueued = false;
			const Combatant* hero = combat.Find(heroId);
			if (hero != nullptr && hero->IsAlive())
			{
				const int affected = combat.AreaDamage(CombatFaction::Enemy, hero->lane, hero->positionMm, special.radiusMm, special.damage, special.knockbackMm, special.stunTicks);
				presentationEvents.push_back({ BattlePresentationEventType::HeroSpecialImpact, elapsedTicks, heroId, 0, hero->lane, hero->positionMm, affected });
				for (const int targetId : combat.LastAreaDamageTargets())
				{
					const Combatant* target = combat.Find(targetId);
					if (target == nullptr) continue;
					presentationEvents.push_back({ BattlePresentationEventType::HitLanded, elapsedTicks, heroId, targetId,
						target->lane, target->positionMm, 0 });
					if (!target->IsAlive())
						presentationEvents.push_back({ BattlePresentationEventType::UnitDefeated, elapsedTicks, heroId, targetId,
							target->lane, target->positionMm, 0 });
				}
				heroSp = 0;
			}
		}

		combat.Tick();
		for (const auto& attack : combat.LastAttackStarts())
		{
			const Combatant* attacker = combat.Find(attack.first);
			presentationEvents.push_back({ BattlePresentationEventType::AttackStarted, elapsedTicks, attack.first, attack.second,
				attacker == nullptr ? 0 : attacker->lane, attacker == nullptr ? 0 : attacker->positionMm, 0 });
		}
		std::vector<int> defeatedThisTick;
		for (const auto& hit : combat.LastHits())
		{
			const Combatant* target = combat.Find(hit.second);
			presentationEvents.push_back({ BattlePresentationEventType::HitLanded, elapsedTicks, hit.first, hit.second,
				target == nullptr ? 0 : target->lane, target == nullptr ? 0 : target->positionMm, 0 });
			if (target != nullptr && !target->IsAlive() && std::find(defeatedThisTick.begin(), defeatedThisTick.end(), target->id) == defeatedThisTick.end())
			{
				defeatedThisTick.push_back(target->id);
				presentationEvents.push_back({ BattlePresentationEventType::UnitDefeated, elapsedTicks, hit.first, target->id,
					target->lane, target->positionMm, 0 });
			}
			if (hit.first == heroId) heroSp = std::min(special.spMax, heroSp + special.spPerHit);
		}
		if (recovery.has_value() && heroRecoveryRemaining == 0)
		{
			const Combatant* hero = combat.Find(heroId);
			if (hero != nullptr && !hero->IsAlive()) heroRecoveryRemaining = recovery->ticks;
		}
		outputs.Tick(board, network, combat);
		++elapsedTicks;

		const bool enemiesLeft = std::any_of(combat.Combatants().begin(), combat.Combatants().end(), [](const Combatant& unit)
		{
			return unit.IsAlive() && unit.faction == CombatFaction::Enemy;
		});
		if (combat.IsDefeated())
		{
			phase = BattlePhase::Defeat;
			presentationEvents.push_back({ BattlePresentationEventType::BattleDefeat, elapsedTicks - 1, 0, 0, 0, 0, 0 });
		}
		else if (nextSpawnIndex >= static_cast<int>(wave.spawns.size()) && !enemiesLeft)
		{
			lastWaveReward = wave.rewardScrap;
			scrapReward += wave.rewardScrap;
			presentationEvents.push_back({ BattlePresentationEventType::WaveCleared, elapsedTicks - 1, 0, 0, 0, 0, waveIndex });
			if (IsFinalWave())
			{
				phase = BattlePhase::Victory;
				presentationEvents.push_back({ BattlePresentationEventType::BattleVictory, elapsedTicks - 1, 0, 0, 0, 0, waveIndex });
			}
			else
			{
				phase = BattlePhase::Intermission;
				const int keepId = heroId;
				combat.Withdraw([keepId](const Combatant& unit) { return unit.faction == CombatFaction::Friendly && unit.id != keepId; });
				// The hero returns to the fortress line, keeping health and lane.
				if (Combatant* hero = combat.Find(heroId)) hero->positionMm = 0;
				// A hero who is down recovers now rather than missing the next wave.
				if (heroRecoveryRemaining > 0) ReviveHero();
			}
		}
	}

	void BattleSession::ReviveHero()
	{
		heroRecoveryRemaining = 0;
		Combatant* hero = combat.Find(heroId);
		if (hero == nullptr || hero->IsAlive() || !recovery.has_value()) return;
		hero->health = recovery->HealthFor(hero->maxHealth);
		hero->positionMm = 0;
		hero->attackCooldownTicks = 0;
		hero->windupRemaining = 0;
		hero->state = CombatState::Idle;
	}
}

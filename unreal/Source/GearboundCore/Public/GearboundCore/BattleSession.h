// Waves, gear outputs and the battle session, ported from WaveDirector.cs, GearOutputSystem.cs and
// BattleSession.cs in unity/Assets/Game/Core. Tick order: spawns, hero recovery, queued special,
// combat, SP gain, knockout check, gear outputs, then phase change.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/CombatSimulation.h"
#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/SharedData.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace gearbound::core
{
	enum class BattlePhase { Preparation, Combat, Intermission, Victory, Defeat };
	enum class BattlePresentationEventType { WaveStarted, UnitSpawned, AttackStarted, HitLanded, UnitDefeated, HeroLaneChanged, HeroSpecialQueued, HeroSpecialImpact, WaveCleared, BattleVictory, BattleDefeat };

	/// Presentation-only notification emitted at its authoritative simulation tick. It never feeds back into combat.
	struct GEARBOUNDCORE_API BattlePresentationEvent
	{
		BattlePresentationEventType type;
		int tick;
		int subjectId;
		int targetId;
		int lane;
		int positionMm;
		int amount;
	};

	/// Lowercase phase name, as written into combat traces.
	GEARBOUNDCORE_API std::string_view BattlePhaseName(BattlePhase phase);

	struct GEARBOUNDCORE_API ScheduledSpawn
	{
		int tick;
		int lane;
		std::string enemyId;
	};

	struct GEARBOUNDCORE_API WaveSpawnEvent
	{
		int tick;
		int lane;
		CombatantStats stats;
	};

	struct GEARBOUNDCORE_API WaveDefinition
	{
		std::string id;
		/// Ordered by tick, then lane.
		std::vector<WaveSpawnEvent> spawns;
		int rewardScrap = 0;
	};

	/// Spawn k of a group fires at firstSpawnTick + k * intervalTicks in lanePattern[k % length].
	/// Order is tick, lane, group index, then k. Returns false when a group's timing is invalid.
	GEARBOUNDCORE_API bool ScheduleWave(const AuthoredWave& wave, std::vector<ScheduledSpawn>& out, std::string& error);

	/// Resolves archetype stats so the battle session receives a playable wave.
	GEARBOUNDCORE_API bool BuildWave(const AuthoredWave& wave, const std::vector<EnemyDefinition>& enemies, WaveDefinition& out, std::string& error);

	/// The stable ID of wave index (0-based) of a campaign route node: "wave-<node>", then "wave-<node>-2", ...
	/// Combat seeds its random rolls from wave IDs, so a route mission must use these, as Flutter does
	/// (routeWaveId in flutter/lib/data/shared_rules.dart). Checked by mission_replay_cases.json.
	GEARBOUNDCORE_API std::string RouteWaveId(const std::string& nodeId, int index);

	/// A hero's special ability, from shared/heroes/heroes.json.
	struct GEARBOUNDCORE_API HeroSpecial
	{
		std::string id;
		int spMax;
		int spPerHit;
		int damage;
		int radiusMm;
		int knockbackMm;
		int stunTicks;

		/// Rivet's Wrench Quake.
		static HeroSpecial Rivet() { return { "special.wrench_quake", 100, 10, 25, 1200, 350, 15 }; }
	};

	/// How a knocked-out hero comes back, from shared/heroes/heroes.json ("recovery").
	struct GEARBOUNDCORE_API HeroRecovery
	{
		/// Combat ticks the hero stays out after a knockout.
		int ticks;
		/// Share of maximum health the hero returns with (at least 1).
		int healthPercent;

		int HealthFor(int maxHealth) const { const int value = maxHealth * healthPercent / 100; return value < 1 ? 1 : value; }

		/// Rivet's recovery.
		static HeroRecovery Rivet() { return { 300, 50 }; }
	};

	enum class GearOutputStatus { Inactive, Progressing, UnitCapacityReached, Produced };

	struct GEARBOUNDCORE_API GearOutputClock
	{
		std::string gearId;
		int progressTicks = 0;
		bool pendingSpawn = false;
		GearOutputStatus status = GearOutputStatus::Inactive;
	};

	/// Fixed-tick output clocks: infantry presses spawn soldiers up to the lane cap, turrets fire projectiles.
	class GEARBOUNDCORE_API GearOutputSystem
	{
	public:
		explicit GearOutputSystem(int inUnitCapPerLane = 4, int firstEntityId = 100000)
			: unitCapPerLane(inUnitCapPerLane), nextEntityId(firstEntityId) {}

		const std::map<std::string, GearOutputClock>& Clocks() const { return clocks; }
		int UnitCapPerLane() const { return unitCapPerLane; }
		void Tick(const GearBoard& board, const GearNetworkResult& network, CombatSimulation& combat);

		/// Stats of a gear-produced infantry soldier.
		static CombatantStats InfantryStats();

	private:
		std::map<std::string, GearOutputClock> clocks;
		int unitCapPerLane;
		int nextEntityId;
	};

	struct GEARBOUNDCORE_API BattleSessionOptions
	{
		int heroId = 1;
		/// Used as the session's combat simulation; its world length and rules carry over.
		CombatSimulation combat = CombatSimulation();
		GearOutputSystem outputs = GearOutputSystem();
		HeroSpecial special = HeroSpecial::Rivet();
		/// False means a knocked-out hero stays out for the rest of the wave (the original traces' behavior).
		bool heroRecovers = true;
		HeroRecovery recovery = HeroRecovery::Rivet();
		/// Defaults to the stable seed of the first wave's ID.
		std::optional<uint32_t> combatSeed;
	};

	class GEARBOUNDCORE_API BattleSession
	{
	public:
		/// waves must hold at least one wave; the first is fought first.
		BattleSession(GearBoard board, GearNetworkResult network, std::vector<WaveDefinition> waves, BattleSessionOptions options = {});

		const GearBoard& Board() const { return board; }
		const GearNetworkResult& Network() const { return network; }
		CombatSimulation& Combat() { return combat; }
		const CombatSimulation& Combat() const { return combat; }
		const GearOutputSystem& Outputs() const { return outputs; }
		BattlePhase Phase() const { return phase; }
		int ElapsedTicks() const { return elapsedTicks; }
		int HeroId() const { return heroId; }
		const HeroSpecial& Special() const { return special; }
		/// Combat ticks until a knocked-out hero returns; 0 while the hero is up.
		int HeroRecoveryRemaining() const { return heroRecoveryRemaining; }
		/// Special points: gained when the hero's attacks land, spent in full by UseHeroSpecial. Carries across waves.
		int HeroSp() const { return heroSp; }
		/// Total wave rewards earned so far this mission.
		int ScrapReward() const { return scrapReward; }
		int LastWaveReward() const { return lastWaveReward; }
		int WaveIndex() const { return waveIndex; }
		const std::vector<WaveDefinition>& Waves() const { return waves; }
		const WaveDefinition& CurrentWave() const { return waves[waveIndex]; }
		bool IsFinalWave() const { return waveIndex == static_cast<int>(waves.size()) - 1; }
		/// Events remain queued until the renderer drains them; draining cannot alter gameplay state.
		std::vector<BattlePresentationEvent> DrainPresentationEvents();

		bool SpecialReady() const;
		/// Accepted only in combat with a full SP bar and a living hero. Applies at the start of the next Tick,
		/// after spawns and before combat, so every engine resolves it identically.
		bool UseHeroSpecial();
		void RefreshNetwork() { network = RebuildNetwork(board); }
		/// Takes the board the workshop edited, before a wave starts. Flutter's session and workshop share one
		/// board object; the C++ workshop keeps its own, so the client hands it over here. Refused (false) during
		/// combat and after the mission ends, so a wave always runs on the board it started with.
		bool ReplaceBoard(GearBoard edited);
		bool MoveHeroToLane(int lane);
		/// Applies a wave-boundary checkpoint to a fresh session (Dart restoreCheckpoint; see MissionCheckpoint). At an
		/// intermission the session waits to start the wave after waveIndex; otherwise it is back in preparation for
		/// waveIndex itself. False when the session already started or the values do not fit this mission.
		bool RestoreCheckpoint(int checkpointWaveIndex, bool atIntermission, int fortressHealth, int heroLane, int heroHealth, int checkpointHeroSp, int checkpointScrapReward);
		/// Starts the first wave from preparation, or the next wave from an intermission.
		bool Start();
		void Tick();

		/// Stats of the default hero (Rivet) when the combat simulation does not already hold one.
		static CombatantStats DefaultHeroStats();

	private:
		bool HeroAlive() const;
		void ReviveHero();

		GearBoard board;
		GearNetworkResult network;
		std::vector<WaveDefinition> waves;
		CombatSimulation combat = CombatSimulation();
		GearOutputSystem outputs = GearOutputSystem();
		HeroSpecial special;
		std::optional<HeroRecovery> recovery;
		uint32_t combatSeed;
		int heroId;
		BattlePhase phase = BattlePhase::Preparation;
		int elapsedTicks = 0;
		int nextSpawnIndex = 0;
		int waveStartTick = 0;
		int nextEnemyId = 1000;
		int heroRecoveryRemaining = 0;
		int heroSp = 0;
		bool specialQueued = false;
		std::vector<BattlePresentationEvent> presentationEvents;
		int scrapReward = 0;
		int lastWaveReward = 0;
		int waveIndex = 0;
	};
}

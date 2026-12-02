#include "GearboundCore/CombatScenario.h"

#include "GearboundCore/BattleSession.h"
#include "GearboundCore/SharedJson.h"

#include <algorithm>

namespace gearbound::core
{
	namespace
	{
		constexpr uint32_t TraceFnvOffset = 2166136261u;
		constexpr uint32_t TraceFnvPrime = 16777619u;

		struct HeroCommand
		{
			int tick;
			int lane;
		};

		bool RunScenario(const JsonValue& s, const MissionDefinition& mission, const std::vector<EnemyDefinition>& enemies,
			const CombatRules& combatRules, int every, CombatScenarioResult& out, std::string& error)
		{
			JsonReader reader;
			const std::string id = reader.Str(s, "id");
			const std::string waveId = reader.Str(s, "waveId");
			if (!reader.Ok()) { error = reader.Error(); return false; }
			const AuthoredWave* authored = mission.FindWave(waveId);
			if (authored == nullptr) { error = "Scenario '" + id + "' names unknown wave '" + waveId + "'."; return false; }

			GearBoard board;
			for (const JsonValue& item : reader.Arr(s, "gears"))
			{
				const JsonValue& g = reader.Obj(item, "gear");
				const std::string kind = reader.Str(g, "kind");
				const GearKind gearKind = kind == "core" ? GearKind::Core : kind == "transmission" ? GearKind::Transmission
					: kind == "booster" ? GearKind::Booster : GearKind::Output;
				GearOptions options;
				options.outputKind = kind == "infantry" ? GearOutputKind::SpawnInfantry
					: kind == "turret" ? GearOutputKind::FireProjectile : GearOutputKind::None;
				options.projectileDamage = g.Has("projectileDamage") ? reader.Int(g, "projectileDamage") : 0;
				options.projectileSpeedMmPerTick = g.Has("projectileSpeedMmPerTick") ? reader.Int(g, "projectileSpeedMmPerTick") : 0;
				options.baseIntervalTicks = g.Has("intervalTicks") ? reader.Int(g, "intervalTicks") : 0;
				options.targetLane = g.Has("targetLane") ? reader.Int(g, "targetLane") : 1;
				const std::string gearId = reader.Str(g, "id");
				const int x = reader.Int(g, "x");
				const int y = reader.Int(g, "y");
				if (!reader.Ok()) { error = reader.Error(); return false; }
				GearNode node;
				const std::vector<Direction> ports(std::begin(AllDirections), std::end(AllDirections));
				if (!MakeGear(gearId, gearKind, x, y, ports, options, node, error) || !board.TryPlace(node, error))
				{
					error = "Scenario '" + id + "': " + error;
					return false;
				}
			}

			std::vector<HeroCommand> commands;
			for (const JsonValue& item : reader.Arr(s, "heroCommands"))
			{
				const JsonValue& c = reader.Obj(item, "command");
				commands.push_back({ reader.Int(c, "tick"), reader.Int(c, "lane") });
			}

			// Optional flags; scenarios recorded before a feature existed leave it off so their hashes stay fixed.
			const bool heroRecovers = reader.Bool(s, "heroRecovers");
			const bool criticalRolls = reader.Bool(s, "criticalRolls");
			const bool autoSpecial = reader.Bool(s, "heroUsesSpecialWhenReady");
			BattleSessionOptions options;
			if (s.Has("combatSeed"))
			{
				const int64_t seed = reader.Long(s, "combatSeed");
				if (seed < 0 || seed > UINT32_MAX) reader.Fail("'combatSeed' is out of range.");
				options.combatSeed = static_cast<uint32_t>(seed);
			}
			const int worldLengthMm = reader.Int(s, "worldLengthMm");
			const int maxTicks = reader.Int(s, "maxTicks");
			const bool hasStartHealth = s.Has("heroStartHealth");
			const int heroStartHealth = hasStartHealth ? reader.Int(s, "heroStartHealth") : 0;
			if (!reader.Ok()) { error = "Scenario '" + id + "': " + reader.Error(); return false; }
			if (worldLengthMm <= 0) { error = "Scenario '" + id + "': worldLengthMm must be positive."; return false; }

			WaveDefinition wave;
			if (!BuildWave(*authored, enemies, wave, error)) return false;
			options.combat = CombatSimulation(100, worldLengthMm, criticalRolls ? combatRules : CombatRules::Disabled());
			options.heroRecovers = heroRecovers;
			GearNetworkResult network = RebuildNetwork(board);
			BattleSession session(std::move(board), std::move(network), { std::move(wave) }, std::move(options));
			// Optional: the hero starts the wave hurt, as after a checkpoint that carried its health.
			if (hasStartHealth) session.Combat().Find(session.HeroId())->health = heroStartHealth;
			session.Start();

			uint32_t hash = TraceFnvOffset;
			std::vector<uint32_t> checkpoints;
			std::string line;
			auto append = [&line](auto value) { line += std::to_string(value); };
			while (session.Phase() == BattlePhase::Combat && session.ElapsedTicks() < maxTicks)
			{
				for (const HeroCommand& command : commands)
					if (command.tick == session.ElapsedTicks()) session.MoveHeroToLane(command.lane);
				if (autoSpecial) session.UseHeroSpecial();
				session.Tick();

				const CombatSimulation& combat = session.Combat();
				line.clear();
				append(session.ElapsedTicks());
				line += '|';
				line += BattlePhaseName(session.Phase());
				line += '|';
				append(combat.FortressHealth());
				line += '|';
				for (const Combatant& u : combat.Combatants())
				{
					append(u.id); line += ':';
					append(u.lane); line += ':';
					append(u.positionMm); line += ':';
					append(u.health); line += ':';
					append(u.shield); line += ':';
					line += CombatStateName(u.state);
					line += ';';
				}
				// "sp:" has no trailing separator in the recorded traces.
				if (autoSpecial) { line += "sp:"; append(session.HeroSp()); }
				if (heroRecovers) { line += "rc:"; append(session.HeroRecoveryRemaining()); line += ';'; }
				if (criticalRolls)
				{
					line += "rng:"; append(combat.RandomState()); line += ':'; append(combat.RandomDraws()); line += ';';
				}
				// Projectiles join the hash only when present, so older scenarios keep their hashes.
				for (const Projectile& p : combat.Projectiles())
				{
					line += 'P'; append(p.id); line += ':'; append(p.lane); line += ':'; append(p.positionMm); line += ';';
				}
				for (const char c : line)
				{
					hash ^= static_cast<uint8_t>(c);
					hash *= TraceFnvPrime;
				}
				if (session.ElapsedTicks() % every == 0) checkpoints.push_back(hash);
			}

			const auto& units = session.Combat().Combatants();
			CombatScenarioResult result;
			result.id = id;
			result.phase = std::string(BattlePhaseName(session.Phase()));
			result.elapsedTicks = session.ElapsedTicks();
			result.fortressHealth = session.Combat().FortressHealth();
			for (const Combatant& u : units)
			{
				if (u.faction == CombatFaction::Friendly && u.id >= 100000) ++result.friendlyUnitsProduced;
				if (u.IsAlive() && u.faction == CombatFaction::Friendly) ++result.friendlyAlive;
				if (u.IsAlive() && u.faction == CombatFaction::Enemy) ++result.enemiesAlive;
			}
			result.traceHash = hash;
			result.checkpoints = std::move(checkpoints);
			out = std::move(result);
			return true;
		}
	}

	bool RunCombatScenarios(std::string_view scenariosJson, std::string_view missionJson, std::string_view enemiesJson,
		std::string_view gearRulesJson, std::vector<CombatScenarioResult>& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(scenariosJson, root, error)) { error = "scenarios: " + error; return false; }
		MissionDefinition mission;
		std::vector<EnemyDefinition> enemies;
		CombatRules rules;
		if (!LoadMission(missionJson, mission, error) || !LoadEnemies(enemiesJson, enemies, error) || !LoadCombatRules(gearRulesJson, rules, error))
			return false;

		JsonReader reader;
		reader.Obj(root, "scenarios");
		const int every = reader.Int(root, "checkpointEveryTicks");
		const auto& scenarios = reader.Arr(root, "scenarios");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		if (every < 1) { error = "checkpointEveryTicks must be positive."; return false; }

		std::vector<CombatScenarioResult> results;
		for (const JsonValue& item : scenarios)
		{
			const JsonValue& scenario = reader.Obj(item, "scenario");
			if (!reader.Ok()) { error = reader.Error(); return false; }
			CombatScenarioResult result;
			if (!RunScenario(scenario, mission, enemies, rules, every, result, error)) return false;
			results.push_back(std::move(result));
		}
		out = std::move(results);
		return true;
	}
}

#include "GearboundCore/MissionFlow.h"

#include "GearboundCore/Progression.h"

#include <algorithm>

namespace gearbound::core::mission_flow
{
	bool HandOverBoard(WorkshopController& workshop, BattleSession& session)
	{
		if (session.Phase() != BattlePhase::Preparation && session.Phase() != BattlePhase::Intermission) return false;
		workshop.Lock();
		return session.ReplaceBoard(workshop.Board());
	}

	std::vector<Combatant> DeployOpeningSoldiers(BattleSession& session, const std::vector<int>& lanes)
	{
		std::vector<Combatant> added;
		if (session.Phase() != BattlePhase::Preparation) return added;
		for (int i = 0; i < static_cast<int>(lanes.size()); ++i)
		{
			const Combatant soldier = OpeningSoldier(i, lanes[i]);
			if (session.Combat().Add(soldier)) added.push_back(soldier);
		}
		return added;
	}

	bool BeginIntermission(WorkshopController& workshop, const BattleSession& session, int& intermissionsHandled)
	{
		if (session.Phase() != BattlePhase::Intermission || intermissionsHandled > session.WaveIndex()) return false;
		intermissionsHandled = session.WaveIndex() + 1;
		workshop.BeginIntermission(session.WaveIndex() + 1, session.LastWaveReward());
		return true;
	}

	int Stars(BattlePhase phase, int fortressHealth)
	{
		if (phase != BattlePhase::Victory) return 0;
		return fortressHealth >= 75 ? 3 : fortressHealth >= 40 ? 2 : 1;
	}

	const char* PhaseName(BattlePhase phase)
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

	JsonValue WaveEndState(const BattleSession& session, const WorkshopController& workshop)
	{
		std::vector<const Combatant*> alive;
		for (const Combatant& unit : session.Combat().Combatants())
			if (unit.IsAlive()) alive.push_back(&unit);
		std::sort(alive.begin(), alive.end(), [](const Combatant* a, const Combatant* b) { return a->id < b->id; });
		JsonValue units = JsonValue::MakeArray();
		for (const Combatant* unit : alive)
		{
			JsonValue row = JsonValue::MakeArray();
			row.Push(JsonValue::Int(unit->id)).Push(JsonValue::Int(unit->lane)).Push(JsonValue::Int(unit->positionMm)).Push(JsonValue::Int(unit->health));
			units.Push(std::move(row));
		}
		JsonValue state = JsonValue::MakeObject();
		state.Set("phase", JsonValue::Str(PhaseName(session.Phase())))
			.Set("waveIndex", JsonValue::Int(session.WaveIndex()))
			.Set("ticks", JsonValue::Int(session.ElapsedTicks()))
			.Set("fortress", JsonValue::Int(session.Combat().FortressHealth()))
			.Set("heroSp", JsonValue::Int(session.HeroSp()))
			.Set("scrapReward", JsonValue::Int(session.ScrapReward()))
			.Set("battleScrap", JsonValue::Int(workshop.BattleScrapBalance()))
			.Set("units", std::move(units));
		return state;
	}

	std::vector<std::string> BoardRows(const GearBoard& board)
	{
		std::vector<GearNode> nodes = board.Nodes();
		std::sort(nodes.begin(), nodes.end(), [](const GearNode& a, const GearNode& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
		std::vector<std::string> rows;
		for (const GearNode& n : nodes) rows.push_back(n.definitionId + "@" + std::to_string(n.x) + "," + std::to_string(n.y) + " t" + std::to_string(n.tier));
		return rows;
	}
}

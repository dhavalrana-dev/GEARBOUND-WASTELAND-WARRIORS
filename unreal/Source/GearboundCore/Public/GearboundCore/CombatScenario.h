// Shared combat scenario runner, ported from unity/Assets/Game/Core/CombatScenario.cs.
// Each tick appends "tick|phase|fortress|" then "id:lane:pos:hp:shield:state;" for every combatant
// in ID order (plus optional sp/rc/rng/projectile fields) and folds the bytes into 32-bit FNV-1a.
// Results must equal shared/test-fixtures/combat_traces.json exactly.
#pragma once

#include "GearboundCore/Export.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API CombatScenarioResult
	{
		std::string id;
		std::string phase;
		int elapsedTicks = 0;
		int fortressHealth = 0;
		int friendlyUnitsProduced = 0;
		int friendlyAlive = 0;
		int enemiesAlive = 0;
		uint32_t traceHash = 0;
		std::vector<uint32_t> checkpoints;
	};

	/// Runs every scenario in combat_scenarios.json against the given mission, enemies and gear rules.
	GEARBOUNDCORE_API bool RunCombatScenarios(std::string_view scenariosJson, std::string_view missionJson, std::string_view enemiesJson,
		std::string_view gearRulesJson, std::vector<CombatScenarioResult>& out, std::string& error);
}

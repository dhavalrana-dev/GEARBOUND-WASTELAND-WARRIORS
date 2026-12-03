// Loads versioned shared JSON (schemaVersion 1) into engine-independent definitions.
// Ported from unity/Assets/Game/Core/SharedData.cs.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/GearNetwork.h"

#include <string>
#include <utility>
#include <string_view>
#include <vector>

namespace gearbound::core
{
	/// Shared combat tuning from "simulation" in shared/configs/gear_rules.json.
	struct GEARBOUNDCORE_API CombatRules
	{
		int criticalChancePercent = 0;
		int criticalDamageMultiplier = 1;

		static CombatRules Disabled() { return {}; }
	};

	struct GEARBOUNDCORE_API EnemyDefinition
	{
		std::string id;
		std::string name;
		std::string role;
		int health = 1;
		int armor = 0;
		int damage = 1;
		int attackRangeMm = 0;
		int movementMmPerTick = 0;
		int attackIntervalTicks = 1;
		int rewardScrap = 0;
		int windupTicks = 0;
		bool cleave = false;
	};

	struct GEARBOUNDCORE_API WaveGroupDefinition
	{
		std::string enemyId;
		int count = 0;
		int firstSpawnTick = 0;
		int intervalTicks = 0;
		std::vector<int> lanePattern;
	};

	struct GEARBOUNDCORE_API AuthoredWave
	{
		std::string id;
		int rewardScrap = 0;
		bool boss = false;
		std::vector<WaveGroupDefinition> groups;
	};

	struct GEARBOUNDCORE_API MissionDefinition
	{
		std::string missionId;
		std::vector<AuthoredWave> waves;

		const AuthoredWave* FindWave(std::string_view waveId) const
		{
			for (const AuthoredWave& wave : waves)
				if (wave.id == waveId) return &wave;
			return nullptr;
		}
	};

	/// A gear from shared/gears/starter_gears.json.
	struct GEARBOUNDCORE_API GearDefinition
	{
		std::string id;
		std::string name;
		/// power-core, transmission, booster, infantry or turret.
		std::string category;
		int tier = 1;
		std::string rarity;
		std::vector<Direction> ports;
		int baseIntervalTicks = 0;
		int cost = 0;
		int projectileDamage = 0;
		int projectileSpeedMmPerTick = 0;

		GearKind Kind() const
		{
			if (category == "power-core") return GearKind::Core;
			if (category == "transmission") return GearKind::Transmission;
			if (category == "booster") return GearKind::Booster;
			return GearKind::Output;
		}

		GearOutputKind OutputKind() const
		{
			return category == "infantry" ? GearOutputKind::SpawnInfantry
				: category == "turret" ? GearOutputKind::FireProjectile : GearOutputKind::None;
		}
	};

	/// Preparation-phase shop tuning from shared/economy/shop.json.
	struct GEARBOUNDCORE_API ShopConfig
	{
		int offerCount = 3;
		int maxCopiesPerOffer = 2;
		/// Rarity weights in source order.
		std::vector<std::pair<std::string, int>> rarityWeights;
		std::vector<std::string> excludedCategories;
		/// Empty when the shop guarantees no category.
		std::string guaranteedCategory;
		int rerollBaseCost = 1;
		int rerollCostStep = 1;
		int rerollCostCap = 5;
		int sellRefundPercent = 50;
		int startingScrap = 0;

		int WeightOf(const std::string& rarity) const
		{
			for (const auto& entry : rarityWeights)
				if (entry.first == rarity) return entry.second;
			return 0;
		}
	};

	/// Each loader returns false with an error message on malformed data, unknown schema versions,
	/// out-of-range stats or duplicate IDs.
	GEARBOUNDCORE_API bool LoadGears(std::string_view json, std::vector<GearDefinition>& out, std::string& error);
	GEARBOUNDCORE_API bool LoadShop(std::string_view json, ShopConfig& out, std::string& error);
	GEARBOUNDCORE_API bool LoadCombatRules(std::string_view json, CombatRules& out, std::string& error);
	GEARBOUNDCORE_API bool LoadEnemies(std::string_view json, std::vector<EnemyDefinition>& out, std::string& error);
	GEARBOUNDCORE_API bool LoadMission(std::string_view json, MissionDefinition& out, std::string& error);
}

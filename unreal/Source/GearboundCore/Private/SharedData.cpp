#include "GearboundCore/SharedData.h"

#include "GearboundCore/SharedJson.h"

#include <unordered_set>

namespace gearbound::core
{
	namespace
	{
		bool ParseRoot(std::string_view json, std::string_view what, JsonValue& root, std::string& error)
		{
			std::string parseError;
			if (!ParseJson(json, root, parseError))
			{
				error = std::string(what) + ": " + parseError;
				return false;
			}
			JsonReader reader;
			reader.Obj(root, what);
			if (reader.Ok() && reader.Int(root, "schemaVersion") != 1) reader.Fail(std::string(what) + ": unsupported schemaVersion.");
			error = reader.Error();
			return reader.Ok();
		}

		template <typename T>
		bool UniqueIds(const std::vector<T>& items, std::string_view what, std::string& error)
		{
			std::unordered_set<std::string> seen;
			for (const T& item : items)
				if (!seen.insert(item.id).second)
				{
					error = "Duplicate " + std::string(what) + " ID '" + item.id + "'.";
					return false;
				}
			return true;
		}
	}

	bool LoadGears(std::string_view json, std::vector<GearDefinition>& out, std::string& error)
	{
		JsonValue root;
		if (!ParseRoot(json, "gears", root, error)) return false;
		JsonReader reader;
		std::vector<GearDefinition> list;
		for (const JsonValue& item : reader.Arr(root, "gears"))
		{
			const JsonValue& g = reader.Obj(item, "gear");
			GearDefinition gear;
			gear.id = reader.Str(g, "id");
			gear.name = reader.Str(g, "name");
			gear.category = reader.Str(g, "category");
			gear.tier = reader.Int(g, "tier");
			gear.rarity = reader.Str(g, "rarity");
			gear.baseIntervalTicks = reader.Int(g, "baseIntervalTicks");
			gear.cost = reader.Int(g, "cost");
			for (const JsonValue& port : reader.Arr(g, "ports"))
			{
				const std::string name = port.type == JsonValue::Type::String ? port.string : std::string();
				if (name == "north") gear.ports.push_back(Direction::North);
				else if (name == "east") gear.ports.push_back(Direction::East);
				else if (name == "south") gear.ports.push_back(Direction::South);
				else if (name == "west") gear.ports.push_back(Direction::West);
				else reader.Fail("Unknown port '" + name + "'.");
			}
			if (const JsonValue* projectile = g.Find("projectile"); projectile != nullptr && projectile->IsObject())
			{
				gear.projectileDamage = reader.Int(*projectile, "damage");
				gear.projectileSpeedMmPerTick = reader.Int(*projectile, "speedMmPerTick");
			}
			if (!reader.Ok()) break;
			if (gear.id.empty()) reader.Fail("Gear ID is required.");
			else if (gear.tier < 1 || gear.baseIntervalTicks < 0 || gear.cost < 0)
				reader.Fail("Gear '" + gear.id + "' stats are outside their allowed range.");
			else if (gear.OutputKind() == GearOutputKind::FireProjectile && (gear.projectileDamage < 1 || gear.projectileSpeedMmPerTick < 1))
				reader.Fail("Turret '" + gear.id + "' needs positive projectile damage and speed.");
			if (!reader.Ok()) break;
			list.push_back(std::move(gear));
		}
		if (!reader.Ok()) { error = reader.Error(); return false; }
		if (!UniqueIds(list, "gear", error)) return false;
		out = std::move(list);
		return true;
	}

	bool LoadShop(std::string_view json, ShopConfig& out, std::string& error)
	{
		JsonValue root;
		if (!ParseRoot(json, "shop", root, error)) return false;
		JsonReader reader;
		ShopConfig shop;
		shop.offerCount = reader.Int(root, "offerCount");
		shop.maxCopiesPerOffer = reader.Int(root, "maxCopiesPerOffer");
		const JsonValue& weights = reader.Obj(root, "rarityWeights", "rarityWeights");
		for (const auto& member : weights.members) shop.rarityWeights.emplace_back(member.first, reader.Int(weights, member.first));
		for (const JsonValue& category : reader.Arr(root, "excludedCategories"))
		{
			if (category.type != JsonValue::Type::String) { reader.Fail("excludedCategories must hold strings."); break; }
			shop.excludedCategories.push_back(category.string);
		}
		if (const JsonValue* guaranteed = root.Find("guaranteedCategory"); guaranteed != nullptr && guaranteed->type == JsonValue::Type::String)
			shop.guaranteedCategory = guaranteed->string;
		const JsonValue& reroll = reader.Obj(root, "reroll", "reroll");
		shop.rerollBaseCost = reader.Int(reroll, "baseCost");
		shop.rerollCostStep = reader.Int(reroll, "costStep");
		shop.rerollCostCap = reader.Int(reroll, "costCap");
		shop.sellRefundPercent = reader.Int(root, "sellRefundPercent");
		shop.startingScrap = reader.Int(root, "startingScrap");
		if (reader.Ok() && (shop.offerCount < 1 || shop.maxCopiesPerOffer < 1 || shop.startingScrap < 0 || shop.sellRefundPercent < 0))
			reader.Fail("Shop tuning is outside its allowed range.");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(shop);
		return true;
	}

	bool LoadCombatRules(std::string_view json, CombatRules& out, std::string& error)
	{
		JsonValue root;
		if (!ParseRoot(json, "gear rules", root, error)) return false;
		JsonReader reader;
		const JsonValue& simulation = reader.Obj(root, "simulation", "simulation");
		CombatRules rules;
		rules.criticalChancePercent = reader.Int(simulation, "criticalChancePercent");
		rules.criticalDamageMultiplier = reader.Int(simulation, "criticalDamageMultiplier");
		if (reader.Ok() && (rules.criticalChancePercent < 0 || rules.criticalChancePercent > 100 || rules.criticalDamageMultiplier < 1))
			reader.Fail("Critical hit tuning is outside its allowed range.");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = rules;
		return true;
	}

	bool LoadEnemies(std::string_view json, std::vector<EnemyDefinition>& out, std::string& error)
	{
		JsonValue root;
		if (!ParseRoot(json, "enemies", root, error)) return false;
		JsonReader reader;
		std::vector<EnemyDefinition> list;
		for (const JsonValue& item : reader.Arr(root, "enemies"))
		{
			const JsonValue& e = reader.Obj(item, "enemy");
			EnemyDefinition enemy;
			enemy.id = reader.Str(e, "id");
			enemy.name = reader.Str(e, "name");
			enemy.role = reader.Str(e, "role");
			enemy.health = reader.Int(e, "health");
			enemy.armor = reader.Int(e, "armor");
			enemy.damage = reader.Int(e, "damage");
			enemy.attackRangeMm = reader.Int(e, "attackRangeMm");
			enemy.movementMmPerTick = reader.Int(e, "movementMmPerTick");
			enemy.attackIntervalTicks = reader.Int(e, "attackIntervalTicks");
			enemy.rewardScrap = reader.Int(e, "rewardScrap");
			enemy.windupTicks = e.Has("windupTicks") ? reader.Int(e, "windupTicks") : 0;
			enemy.cleave = reader.Bool(e, "cleave");
			if (!reader.Ok()) break;
			if (enemy.id.empty()) reader.Fail("Enemy ID is required.");
			else if (enemy.windupTicks < 0 || enemy.health < 1 || enemy.armor < 0 || enemy.damage < 1 || enemy.attackRangeMm < 0
				|| enemy.movementMmPerTick < 0 || enemy.attackIntervalTicks < 1 || enemy.rewardScrap < 0)
				reader.Fail("Enemy '" + enemy.id + "' stats are outside their allowed range.");
			if (!reader.Ok()) break;
			list.push_back(std::move(enemy));
		}
		if (!reader.Ok()) { error = reader.Error(); return false; }
		if (!UniqueIds(list, "enemy", error)) return false;
		out = std::move(list);
		return true;
	}

	bool LoadMission(std::string_view json, MissionDefinition& out, std::string& error)
	{
		JsonValue root;
		if (!ParseRoot(json, "mission", root, error)) return false;
		JsonReader reader;
		MissionDefinition mission;
		mission.missionId = reader.Str(root, "missionId");
		for (const JsonValue& item : reader.Arr(root, "waves"))
		{
			const JsonValue& w = reader.Obj(item, "wave");
			AuthoredWave wave;
			wave.id = reader.Str(w, "id");
			wave.rewardScrap = reader.Int(w, "rewardScrap");
			wave.boss = reader.Bool(w, "boss");
			for (const JsonValue& g : reader.Arr(w, "groups"))
			{
				const JsonValue& groupJson = reader.Obj(g, "group");
				WaveGroupDefinition group;
				group.enemyId = reader.Str(groupJson, "enemyId");
				group.count = reader.Int(groupJson, "count");
				group.firstSpawnTick = reader.Int(groupJson, "firstSpawnTick");
				group.intervalTicks = reader.Int(groupJson, "intervalTicks");
				for (const JsonValue& lane : reader.Arr(groupJson, "lanePattern"))
				{
					if (lane.type != JsonValue::Type::Integer || lane.integer < 0 || lane.integer > 2)
					{
						reader.Fail("lanePattern must contain lanes 0-2.");
						break;
					}
					group.lanePattern.push_back(static_cast<int>(lane.integer));
				}
				if (reader.Ok() && group.lanePattern.empty()) reader.Fail("lanePattern must contain lanes 0-2.");
				if (!reader.Ok()) break;
				wave.groups.push_back(std::move(group));
			}
			if (!reader.Ok()) break;
			mission.waves.push_back(std::move(wave));
		}
		if (!reader.Ok()) { error = reader.Error(); return false; }
		if (!UniqueIds(mission.waves, "wave", error)) return false;
		out = std::move(mission);
		return true;
	}
}

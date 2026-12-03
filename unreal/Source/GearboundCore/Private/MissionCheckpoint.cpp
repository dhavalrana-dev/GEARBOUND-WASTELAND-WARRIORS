#include "GearboundCore/MissionCheckpoint.h"

#include <algorithm>
#include <array>
#include <climits>

namespace gearbound::core
{
	namespace
	{
		// Dart enum names (flutter/lib/mechanical/gear_network.dart), in C++ enum order.
		constexpr std::array<const char*, 4> DirectionNames = { "north", "east", "south", "west" };
		constexpr std::array<const char*, 4> KindNames = { "core", "transmission", "booster", "output" };
		constexpr std::array<const char*, 3> OutputNames = { "none", "spawnInfantry", "fireProjectile" };

		template <size_t N>
		int IndexOf(const std::array<const char*, N>& names, const std::string& name)
		{
			for (size_t i = 0; i < N; ++i)
				if (name == names[i]) return static_cast<int>(i);
			return -1;
		}

		/// Strict reads like the Dart `as` casts: the key must exist with exactly this type.
		bool ReadInt(const JsonValue& obj, std::string_view key, int& out)
		{
			const JsonValue* value = obj.Find(key);
			if (value == nullptr || value->type != JsonValue::Type::Integer || value->integer < INT_MIN || value->integer > INT_MAX) return false;
			out = static_cast<int>(value->integer);
			return true;
		}
		bool ReadBool(const JsonValue& obj, std::string_view key, bool& out)
		{
			const JsonValue* value = obj.Find(key);
			if (value == nullptr || value->type != JsonValue::Type::Bool) return false;
			out = value->boolean;
			return true;
		}
		bool ReadString(const JsonValue& obj, std::string_view key, std::string& out)
		{
			const JsonValue* value = obj.Find(key);
			if (value == nullptr || value->type != JsonValue::Type::String) return false;
			out = value->string;
			return true;
		}
		/// Optional keys (`as int? ?? 0` in Dart): missing or null gives the fallback; another type fails.
		bool ReadOptionalInt(const JsonValue& obj, std::string_view key, int fallback, int& out)
		{
			const JsonValue* value = obj.Find(key);
			if (value == nullptr || value->IsNull()) { out = fallback; return true; }
			return ReadInt(obj, key, out);
		}
	}

	JsonValue MissionCheckpoint::NodeToJson(const GearNode& node)
	{
		// Dart sorts the port names alphabetically.
		std::vector<std::string> ports;
		for (unsigned i = 0; i < DirectionNames.size(); ++i)
			if ((node.localPorts & (1u << i)) != 0) ports.emplace_back(DirectionNames[i]);
		std::sort(ports.begin(), ports.end());
		JsonValue portArray = JsonValue::MakeArray();
		for (std::string& port : ports) portArray.Push(JsonValue::Str(std::move(port)));

		JsonValue json = JsonValue::MakeObject();
		json.Set("id", JsonValue::Str(node.id))
			.Set("definitionId", JsonValue::Str(node.definitionId))
			.Set("kind", JsonValue::Str(KindNames[static_cast<size_t>(node.kind)]))
			.Set("x", JsonValue::Int(node.x))
			.Set("y", JsonValue::Int(node.y))
			.Set("ports", std::move(portArray))
			.Set("interval", JsonValue::Int(node.baseIntervalTicks))
			.Set("rotation", JsonValue::Int(node.rotationQuarterTurns))
			.Set("tier", JsonValue::Int(node.tier))
			.Set("output", JsonValue::Str(OutputNames[static_cast<size_t>(node.outputKind)]))
			.Set("lane", JsonValue::Int(node.targetLane))
			.Set("projectileDamage", JsonValue::Int(node.projectileDamage))
			.Set("projectileSpeed", JsonValue::Int(node.projectileSpeedMmPerTick));
		return json;
	}

	bool MissionCheckpoint::NodeFromJson(const JsonValue& json, GearNode& out)
	{
		if (!json.IsObject()) return false;
		GearNode node;
		std::string kind, output;
		if (!ReadString(json, "id", node.id) || !ReadString(json, "definitionId", node.definitionId) || !ReadString(json, "kind", kind)
			|| !ReadInt(json, "x", node.x) || !ReadInt(json, "y", node.y) || !ReadInt(json, "interval", node.baseIntervalTicks)
			|| !ReadInt(json, "rotation", node.rotationQuarterTurns) || !ReadInt(json, "tier", node.tier) || !ReadString(json, "output", output)
			|| !ReadInt(json, "lane", node.targetLane) || !ReadOptionalInt(json, "projectileDamage", 0, node.projectileDamage)
			|| !ReadOptionalInt(json, "projectileSpeed", 0, node.projectileSpeedMmPerTick))
			return false;
		const int kindIndex = IndexOf(KindNames, kind);
		const int outputIndex = IndexOf(OutputNames, output);
		const JsonValue* ports = json.Find("ports");
		if (kindIndex < 0 || outputIndex < 0 || ports == nullptr || !ports->IsArray()) return false;
		node.kind = static_cast<GearKind>(kindIndex);
		node.outputKind = static_cast<GearOutputKind>(outputIndex);
		// The Dart GearNode constructor's checks: a positive tier, projectile stats on turrets, a lane 0-2.
		if (node.tier < 1 || node.targetLane < 0 || node.targetLane > 2) return false;
		if (node.outputKind == GearOutputKind::FireProjectile && (node.projectileDamage < 1 || node.projectileSpeedMmPerTick < 1)) return false;
		node.rotationQuarterTurns = (node.rotationQuarterTurns % 4 + 4) % 4;
		for (const JsonValue& port : ports->items)
		{
			const int direction = port.type == JsonValue::Type::String ? IndexOf(DirectionNames, port.string) : -1;
			if (direction < 0) return false;
			node.localPorts |= 1u << static_cast<unsigned>(direction);
		}
		out = std::move(node);
		return true;
	}

	JsonValue MissionCheckpoint::ToJson() const
	{
		JsonValue lanes = JsonValue::MakeArray();
		for (const int lane : openingLanes) lanes.Push(JsonValue::Int(lane));
		JsonValue nodes = JsonValue::MakeArray();
		for (const GearNode& node : board) nodes.Push(NodeToJson(node));
		JsonValue hero = JsonValue::MakeObject();
		hero.Set("lane", JsonValue::Int(heroLane)).Set("health", JsonValue::Int(heroHealth)).Set("sp", JsonValue::Int(heroSp));

		JsonValue json = JsonValue::MakeObject();
		json.Set("schemaVersion", JsonValue::Int(SchemaVersion))
			.Set("levelId", JsonValue::Str(levelId))
			.Set("levelIndex", JsonValue::Int(levelIndex))
			.Set("waveIndex", JsonValue::Int(waveIndex))
			.Set("waveCount", JsonValue::Int(waveCount))
			.Set("atIntermission", JsonValue::Boolean(atIntermission))
			.Set("fortressHealth", JsonValue::Int(fortressHealth))
			.Set("hero", std::move(hero))
			.Set("scrapReward", JsonValue::Int(scrapReward))
			.Set("openingLanes", std::move(lanes))
			.Set("usedVanguard", JsonValue::Boolean(usedVanguard))
			.Set("poweredGearCount", JsonValue::Int(poweredGearCount))
			.Set("board", std::move(nodes))
			.Set("workshop", workshop ? *workshop : JsonValue::Null());
		return json;
	}

	bool MissionCheckpoint::TryDecode(std::string_view text, MissionCheckpoint& out)
	{
		JsonValue json;
		std::string error;
		if (!ParseJson(text, json, error) || !json.IsObject()) return false;
		int schema = 0;
		if (!ReadInt(json, "schemaVersion", schema) || schema != SchemaVersion) return false;
		MissionCheckpoint c;
		const JsonValue* hero = json.Find("hero");
		if (hero == nullptr || !hero->IsObject()) return false;
		if (!ReadString(json, "levelId", c.levelId) || !ReadInt(json, "levelIndex", c.levelIndex) || !ReadInt(json, "waveIndex", c.waveIndex)
			|| !ReadInt(json, "waveCount", c.waveCount) || !ReadBool(json, "atIntermission", c.atIntermission)
			|| !ReadInt(json, "fortressHealth", c.fortressHealth) || !ReadInt(*hero, "lane", c.heroLane) || !ReadInt(*hero, "health", c.heroHealth)
			|| !ReadInt(*hero, "sp", c.heroSp) || !ReadInt(json, "scrapReward", c.scrapReward)
			|| !ReadOptionalInt(json, "poweredGearCount", 0, c.poweredGearCount))
			return false;
		c.poweredGearCount = std::clamp(c.poweredGearCount, 0, 100);
		if (const JsonValue* vanguard = json.Find("usedVanguard"); vanguard != nullptr && !vanguard->IsNull())
		{
			if (vanguard->type != JsonValue::Type::Bool) return false;
			c.usedVanguard = vanguard->boolean;
		}
		const JsonValue* lanes = json.Find("openingLanes");
		const JsonValue* nodes = json.Find("board");
		if (lanes == nullptr || !lanes->IsArray() || nodes == nullptr || !nodes->IsArray()) return false;
		for (const JsonValue& lane : lanes->items)
		{
			if (lane.type != JsonValue::Type::Integer || lane.integer < INT_MIN || lane.integer > INT_MAX) return false;
			c.openingLanes.push_back(static_cast<int>(lane.integer));
		}
		for (const JsonValue& node : nodes->items)
		{
			GearNode parsed;
			if (!NodeFromJson(node, parsed)) return false;
			c.board.push_back(std::move(parsed));
		}
		if (const JsonValue* workshop = json.Find("workshop"); workshop != nullptr && !workshop->IsNull())
		{
			if (!workshop->IsObject()) return false;
			c.workshop = *workshop;
		}
		out = std::move(c);
		return true;
	}
}

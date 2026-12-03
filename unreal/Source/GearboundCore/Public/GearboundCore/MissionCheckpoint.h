// Wave-boundary checkpoint of an active mission, ported from flutter/lib/features/workshop/mission_snapshot.dart
// in the same JSON format, so a mission survives the OS closing the app. Mid-wave combat is not captured: a
// resume either re-enters the rebuild phase (atIntermission) or restarts the wave that was in progress with the
// board locked as it was, so closing the app can never be used to rebuild against a wave already seen.
#pragma once

#include "GearboundCore/Export.h"
#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/SharedJson.h"

#include <optional>
#include <string>
#include <vector>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API MissionCheckpoint
	{
		static constexpr int SchemaVersion = 1;

		std::string levelId;
		int levelIndex = 0;
		/// At an intermission: the wave just cleared. Otherwise: the wave to restart.
		int waveIndex = 0;
		int waveCount = 0;
		bool atIntermission = false;
		int fortressHealth = 0;
		int heroLane = 0;
		int heroHealth = 0;
		int heroSp = 0;
		int scrapReward = 0;
		/// Opening soldier lanes (streak and Vanguard), deployed again if wave 1 restarts.
		std::vector<int> openingLanes;
		bool usedVanguard = false;
		int poweredGearCount = 0;
		std::vector<GearNode> board;
		/// WorkshopController::ToJson(); empty on a board without a shop.
		std::optional<JsonValue> workshop;

		JsonValue ToJson() const;
		std::string Encode() const { return WriteJson(ToJson()); }

		/// False for anything unreadable or from another schema version (Dart tryDecode returns null).
		static bool TryDecode(std::string_view text, MissionCheckpoint& out);

		static JsonValue NodeToJson(const GearNode& node);
		static bool NodeFromJson(const JsonValue& json, GearNode& out);
	};
}

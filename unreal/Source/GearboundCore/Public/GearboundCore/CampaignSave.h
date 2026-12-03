// Campaign save format (versions 1-6), ported from the load/save half of
// flutter/lib/progression/campaign_progress.dart. Checked by shared/test-fixtures/save_migration_cases.json.
// Versions 1 and 2 were flat maps whose "scrap" and "boosters" become ledger-backed balances; every reward paid
// before the ledger existed is marked processed so it can never be paid again. Values are sanitized on load.
// The claim flows (contracts, events, Supply Log, star chests) live in GearboundCore/Progression.h.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/SharedJson.h"
#include "GearboundCore/Wallet.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gearbound::core
{
	/// Ordered string-to-integer map; keeps the save's key order like a Dart map.
	using OrderedIntMap = std::vector<std::pair<std::string, int64_t>>;

	struct GEARBOUNDCORE_API CampaignSave
	{
		static constexpr int SaveVersion = 6;
		/// Overclock Streak cap (winStreakMaxLevel in flutter/lib/progression/rewards.dart).
		static constexpr int WinStreakMaxLevel = 3;
		static constexpr const char* WorkshopScrap = "workshop_scrap";

		/// Booster stack caps from boosterDefinitions in flutter/lib/progression/rewards.dart (not yet in shared JSON).
		static std::map<std::string, int64_t> DefaultBoosterMaxStack() { return { { "booster.vanguard", 9 } }; }

		Wallet wallet{ AssetRules{} };
		OrderedIntMap bestStars;
		std::string dayKey;
		OrderedIntMap contractProgress;
		std::set<std::string> claimedContracts;
		std::vector<std::string> activeDailyContractIds;
		std::string weekKey;
		int64_t eventPoints = 0;
		std::set<int64_t> claimedEventTiers;
		OrderedIntMap weeklyBestStars;
		OrderedIntMap weeklyContractProgress;
		std::set<std::string> claimedWeeklyContracts;
		std::vector<std::string> activeWeeklyContractIds;
		std::string activeWeeklyRuleSetId;
		OrderedIntMap achievementProgress;
		std::set<std::string> completedAchievements;
		bool weeklyCompletionChestClaimed = false;
		int64_t winStreak = 0;
		std::set<int64_t> claimedStarChests;
		int64_t loginStep = 0;
		std::string lastLoginClaimDay;
		std::string lastObservedUtc;
		/// Set when this save was migrated from an older format.
		std::optional<int> migratedFromVersion;

		int64_t Scrap() const { return wallet.Balance(WorkshopScrap); }
		/// Positive booster balances, in the order of the asset rules' booster caps.
		OrderedIntMap Boosters() const;

		/// Reads save versions 1-6. Fails on a newer version (the store must not overwrite it) or a field of the wrong type.
		static bool FromJson(const JsonValue& json, const AssetRules& rules, CampaignSave& out, std::string& error);
		/// Writes the current (v6) format.
		JsonValue ToJson() const;
	};
}

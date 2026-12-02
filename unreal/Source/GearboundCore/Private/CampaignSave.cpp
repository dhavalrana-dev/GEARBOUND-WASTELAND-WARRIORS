#include "GearboundCore/CampaignSave.h"

#include <algorithm>
#include <type_traits>

namespace gearbound::core
{
	namespace
	{
		/// The ledger time used for legacy balance migration (Dart DateTime.utc(2026)).
		constexpr const char* MigrationTimeUtc = "2026-01-01T00:00:00.000Z";

		const JsonValue* Field(const JsonValue& obj, std::string_view key)
		{
			const JsonValue* value = obj.Find(key);
			return value == nullptr || value->IsNull() ? nullptr : value;
		}

		/// Dart "as String? ?? fallback": missing or null gives the fallback, any other type fails the load.
		std::string OptString(const JsonValue& obj, std::string_view key, JsonReader& reader)
		{
			const JsonValue* value = Field(obj, key);
			if (value == nullptr) return {};
			if (value->type != JsonValue::Type::String) { reader.Fail("'" + std::string(key) + "' must be a string."); return {}; }
			return value->string;
		}

		bool OptBool(const JsonValue& obj, std::string_view key, JsonReader& reader)
		{
			const JsonValue* value = Field(obj, key);
			if (value == nullptr) return false;
			if (value->type != JsonValue::Type::Bool) { reader.Fail("'" + std::string(key) + "' must be a boolean."); return false; }
			return value->boolean;
		}

		const JsonValue& OptObject(const JsonValue& obj, std::string_view key, JsonReader& reader)
		{
			static const JsonValue empty = JsonValue::MakeObject();
			const JsonValue* value = Field(obj, key);
			if (value == nullptr) return empty;
			if (!value->IsObject()) { reader.Fail("'" + std::string(key) + "' must be an object."); return empty; }
			return *value;
		}

		OrderedIntMap IntMap(const JsonValue* value)
		{
			OrderedIntMap map;
			if (value != nullptr && value->IsObject())
				for (const auto& member : value->members)
					if (member.second.type == JsonValue::Type::Integer) map.emplace_back(member.first, member.second.integer);
			return map;
		}

		OrderedIntMap Stars(const JsonValue* value)
		{
			OrderedIntMap stars;
			for (const auto& entry : IntMap(value))
				if (entry.second >= 1) stars.emplace_back(entry.first, std::min<int64_t>(entry.second, 3));
			return stars;
		}

		std::set<int64_t> Ints(const JsonValue* value)
		{
			std::set<int64_t> out;
			if (value != nullptr && value->IsArray())
				for (const JsonValue& item : value->items)
					if (item.type == JsonValue::Type::Integer) out.insert(item.integer);
			return out;
		}

		std::set<std::string> Strings(const JsonValue* value)
		{
			std::set<std::string> out;
			if (value != nullptr && value->IsArray())
				for (const JsonValue& item : value->items)
					if (item.type == JsonValue::Type::String) out.insert(item.string);
			return out;
		}

		std::vector<std::string> OrderedStrings(const JsonValue* value)
		{
			std::vector<std::string> out;
			if (value != nullptr && value->IsArray())
				for (const JsonValue& item : value->items)
					if (item.type == JsonValue::Type::String && std::find(out.begin(), out.end(), item.string) == out.end()) out.push_back(item.string);
			return out;
		}

		int64_t NonNegative(const JsonValue* value)
		{
			return value != nullptr && value->type == JsonValue::Type::Integer && value->integer > 0 ? value->integer : 0;
		}

		int64_t Streak(const JsonValue* value) { return std::min<int64_t>(NonNegative(value), CampaignSave::WinStreakMaxLevel); }

		JsonValue IntMapJson(const OrderedIntMap& map)
		{
			JsonValue json = JsonValue::MakeObject();
			for (const auto& entry : map) json.Set(entry.first, JsonValue::Int(entry.second));
			return json;
		}

		template <typename T>
		JsonValue ListJson(const T& items)
		{
			JsonValue json = JsonValue::MakeArray();
			for (const auto& item : items)
			{
				if constexpr (std::is_same_v<std::decay_t<decltype(item)>, std::string>) json.Push(JsonValue::Str(item));
				else json.Push(JsonValue::Int(item));
			}
			return json;
		}

		void SeedLegacyBalances(CampaignSave& save, int64_t scrap, const OrderedIntMap& boosters, int version)
		{
			const std::string tag = "v" + std::to_string(version);
			if (scrap > 0)
			{
				TxnRequest request;
				request.idempotencyKey = "migration:" + tag + ":workshop_scrap";
				request.type = "migration";
				request.source = "save_v2";
				request.deltas.push_back({ CampaignSave::WorkshopScrap, scrap });
				save.wallet.Apply(request, MigrationTimeUtc);
			}
			TxnRequest request;
			request.idempotencyKey = "migration:" + tag + ":boosters";
			request.type = "migration";
			request.source = "save_v2";
			for (const auto& entry : boosters)
				if (entry.second > 0 && save.wallet.Rules().boosterMaxStack.count(entry.first) > 0) request.deltas.push_back({ entry.first, entry.second });
			if (!request.deltas.empty()) save.wallet.Apply(request, MigrationTimeUtc);
		}

		bool FromLegacy(const JsonValue& json, const AssetRules& rules, int version, CampaignSave& out, std::string& error)
		{
			JsonReader reader;
			CampaignSave save;
			save.wallet = Wallet(rules);
			save.bestStars = Stars(Field(json, "bestStars"));
			save.dayKey = OptString(json, "dayKey", reader);
			save.contractProgress = IntMap(Field(json, "contractProgress"));
			save.claimedContracts = Strings(Field(json, "claimedContracts"));
			save.weekKey = OptString(json, "weekKey", reader);
			save.eventPoints = NonNegative(Field(json, "eventPoints"));
			save.claimedEventTiers = Ints(Field(json, "claimedEventTiers"));
			save.weeklyBestStars = Stars(Field(json, "weeklyBestStars"));
			save.winStreak = Streak(Field(json, "winStreak"));
			save.claimedStarChests = Ints(Field(json, "claimedStarChests"));
			save.loginStep = NonNegative(Field(json, "loginStep"));
			save.lastLoginClaimDay = OptString(json, "lastLoginClaimDay", reader);
			save.migratedFromVersion = version;
			if (!reader.Ok()) { error = reader.Error(); return false; }

			SeedLegacyBalances(save, NonNegative(Field(json, "scrap")), IntMap(Field(json, "boosters")), version);
			// Contracts, event tiers, chests, first clears and Supply Log days paid before v3 have no ledger entry;
			// mark their keys processed so they can never be paid again.
			std::vector<std::string> legacyKeys;
			for (const std::string& id : save.claimedContracts) legacyKeys.push_back("contract:" + save.dayKey + ":" + id);
			for (const int64_t points : save.claimedEventTiers) legacyKeys.push_back("scrapstorm:" + save.weekKey + ":" + std::to_string(points));
			for (const int64_t stars : save.claimedStarChests) legacyKeys.push_back("star_chest:" + std::to_string(stars));
			for (const auto& entry : save.bestStars) legacyKeys.push_back("first_clear:" + entry.first);
			for (int64_t step = 0; step < save.loginStep; ++step) legacyKeys.push_back("supply_log:" + std::to_string(step));
			save.wallet.MarkProcessed(legacyKeys);
			out = std::move(save);
			return true;
		}
	}

	OrderedIntMap CampaignSave::Boosters() const
	{
		OrderedIntMap boosters;
		for (const auto& entry : wallet.Rules().boosterMaxStack)
		{
			const int64_t count = wallet.Balance(entry.first);
			if (count > 0) boosters.emplace_back(entry.first, count);
		}
		return boosters;
	}

	bool CampaignSave::FromJson(const JsonValue& json, const AssetRules& rules, CampaignSave& out, std::string& error)
	{
		if (!json.IsObject()) { error = "Save root is not an object."; return false; }
		int version = 1;
		if (const JsonValue* saveVersion = Field(json, "saveVersion"))
		{
			if (saveVersion->type != JsonValue::Type::Integer) { error = "'saveVersion' must be an integer."; return false; }
			version = static_cast<int>(std::clamp<int64_t>(saveVersion->integer, INT32_MIN, INT32_MAX));
		}
		if (version > SaveVersion) { error = "Unsupported save version " + std::to_string(version) + "."; return false; }
		if (version < 3) return FromLegacy(json, rules, version, out, error);

		JsonReader reader;
		const JsonValue& campaign = OptObject(json, "campaign", reader);
		const JsonValue& periods = OptObject(json, "periods", reader);
		const JsonValue& clock = OptObject(json, "clock", reader);
		const JsonValue& walletJson = OptObject(json, "wallet", reader);
		CampaignSave save;
		save.bestStars = Stars(Field(campaign, "bestStars"));
		save.winStreak = Streak(Field(campaign, "winStreak"));
		save.claimedStarChests = Ints(Field(campaign, "claimedStarChests"));
		save.achievementProgress = IntMap(Field(campaign, "achievementProgress"));
		save.completedAchievements = Strings(Field(campaign, "completedAchievements"));
		save.loginStep = NonNegative(Field(campaign, "loginStep"));
		save.lastLoginClaimDay = OptString(campaign, "lastLoginClaimDay", reader);
		save.dayKey = OptString(periods, "dayKey", reader);
		save.contractProgress = IntMap(Field(periods, "contractProgress"));
		save.claimedContracts = Strings(Field(periods, "claimedContracts"));
		save.activeDailyContractIds = OrderedStrings(Field(periods, "activeDailyContractIds"));
		save.weekKey = OptString(periods, "weekKey", reader);
		save.eventPoints = NonNegative(Field(periods, "eventPoints"));
		save.claimedEventTiers = Ints(Field(periods, "claimedEventTiers"));
		save.weeklyBestStars = Stars(Field(periods, "weeklyBestStars"));
		save.weeklyContractProgress = IntMap(Field(periods, "weeklyContractProgress"));
		save.claimedWeeklyContracts = Strings(Field(periods, "claimedWeeklyContracts"));
		save.activeWeeklyContractIds = OrderedStrings(Field(periods, "activeWeeklyContractIds"));
		save.activeWeeklyRuleSetId = OptString(periods, "activeWeeklyRuleSetId", reader);
		save.weeklyCompletionChestClaimed = OptBool(periods, "weeklyCompletionChestClaimed", reader);
		save.lastObservedUtc = OptString(clock, "lastObservedUtc", reader);
		save.wallet = Wallet::FromJson(walletJson, rules);
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(save);
		return true;
	}

	JsonValue CampaignSave::ToJson() const
	{
		JsonValue campaign = JsonValue::MakeObject();
		campaign.Set("bestStars", IntMapJson(bestStars))
			.Set("winStreak", JsonValue::Int(winStreak))
			.Set("claimedStarChests", ListJson(claimedStarChests))
			.Set("achievementProgress", IntMapJson(achievementProgress))
			.Set("completedAchievements", ListJson(completedAchievements))
			.Set("loginStep", JsonValue::Int(loginStep))
			.Set("lastLoginClaimDay", JsonValue::Str(lastLoginClaimDay));
		JsonValue periods = JsonValue::MakeObject();
		periods.Set("dayKey", JsonValue::Str(dayKey))
			.Set("contractProgress", IntMapJson(contractProgress))
			.Set("claimedContracts", ListJson(claimedContracts))
			.Set("activeDailyContractIds", ListJson(activeDailyContractIds))
			.Set("weekKey", JsonValue::Str(weekKey))
			.Set("eventPoints", JsonValue::Int(eventPoints))
			.Set("claimedEventTiers", ListJson(claimedEventTiers))
			.Set("weeklyBestStars", IntMapJson(weeklyBestStars))
			.Set("weeklyContractProgress", IntMapJson(weeklyContractProgress))
			.Set("claimedWeeklyContracts", ListJson(claimedWeeklyContracts))
			.Set("activeWeeklyContractIds", ListJson(activeWeeklyContractIds))
			.Set("activeWeeklyRuleSetId", JsonValue::Str(activeWeeklyRuleSetId))
			.Set("weeklyCompletionChestClaimed", JsonValue::Boolean(weeklyCompletionChestClaimed));
		JsonValue clock = JsonValue::MakeObject();
		clock.Set("lastObservedUtc", JsonValue::Str(lastObservedUtc));
		JsonValue json = JsonValue::MakeObject();
		json.Set("saveVersion", JsonValue::Int(SaveVersion))
			.Set("campaign", std::move(campaign))
			.Set("periods", std::move(periods))
			.Set("wallet", wallet.ToJson())
			.Set("clock", std::move(clock));
		return json;
	}
}

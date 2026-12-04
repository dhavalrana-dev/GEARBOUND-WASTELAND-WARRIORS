#include "GearboundCore/Progression.h"

#include <algorithm>
#include <cstdio>

namespace gearbound::core
{
	namespace
	{
		constexpr int64_t MsPerDay = 86400000;

		int64_t FloorDiv(int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0)) ? 1 : 0); }

		/// Days since 1970-01-01 for a proleptic Gregorian date (Howard Hinnant's algorithm).
		int64_t DaysFromCivil(int64_t y, int64_t m, int64_t d)
		{
			y -= m <= 2 ? 1 : 0;
			const int64_t era = FloorDiv(y, 400);
			const int64_t yoe = y - era * 400;
			const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
			const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
			return era * 146097 + doe - 719468;
		}

		void CivilFromDays(int64_t z, int64_t& y, int64_t& m, int64_t& d)
		{
			z += 719468;
			const int64_t era = FloorDiv(z, 146097);
			const int64_t doe = z - era * 146097;
			const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
			const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
			const int64_t mp = (5 * doy + 2) / 153;
			d = doy - (153 * mp + 2) / 5 + 1;
			m = mp < 10 ? mp + 3 : mp - 9;
			y = yoe + era * 400 + (m <= 2 ? 1 : 0);
		}

		bool Digits(std::string_view text, size_t at, size_t count, int64_t& value)
		{
			if (at + count > text.size()) return false;
			value = 0;
			for (size_t i = at; i < at + count; ++i)
			{
				if (text[i] < '0' || text[i] > '9') return false;
				value = value * 10 + (text[i] - '0');
			}
			return true;
		}

		/// FNV-1a over the UTF-8 bytes, as ProgressionContractRules._select hashes its period seed.
		uint32_t Fnv1a(std::string_view text)
		{
			uint32_t hash = 0x811c9dc5u;
			for (const char c : text) hash = (hash ^ static_cast<uint8_t>(c)) * 0x01000193u;
			return hash;
		}

		int64_t Get(const OrderedIntMap& map, const std::string& key)
		{
			for (const auto& entry : map)
				if (entry.first == key) return entry.second;
			return 0;
		}

		bool Contains(const OrderedIntMap& map, const std::string& key)
		{
			return std::any_of(map.begin(), map.end(), [&](const auto& entry) { return entry.first == key; });
		}

		/// Dart map assignment: replaces the value in place, or appends a new key.
		void Put(OrderedIntMap& map, const std::string& key, int64_t value)
		{
			for (auto& entry : map)
				if (entry.first == key) { entry.second = value; return; }
			map.emplace_back(key, value);
		}

		bool ReadBundle(const JsonValue& json, JsonReader& reader, RewardBundle& out)
		{
			out.scrap = reader.Long(json, "scrap");
			for (const auto& member : reader.Obj(json, "boosters", "boosters").members)
			{
				if (member.second.type != JsonValue::Type::Integer) { reader.Fail("Booster counts must be integers."); return false; }
				out.boosters.emplace_back(member.first, member.second.integer);
			}
			return reader.Ok();
		}

		int OptionalInt(const JsonValue& json, std::string_view key, JsonReader& reader)
		{
			const JsonValue* value = json.Find(key);
			if (value == nullptr || value->IsNull()) return 0;
			if (value->type != JsonValue::Type::Integer) { reader.Fail("'" + std::string(key) + "' must be an integer."); return 0; }
			return static_cast<int>(value->integer);
		}

		std::vector<ContractDefinition> ReadContracts(const JsonValue& root, std::string_view key, JsonReader& reader)
		{
			std::vector<ContractDefinition> contracts;
			for (const JsonValue& item : reader.Arr(root, key))
			{
				ContractDefinition c;
				c.id = reader.Str(item, "id");
				c.title = reader.Str(item, "title");
				c.target = reader.Long(item, "target");
				c.scrapReward = reader.Long(item, "scrapReward");
				c.eventType = reader.Str(item, "eventType");
				c.availableFromLevelIndex = OptionalInt(item, "availableFromLevelIndex", reader);
				contracts.push_back(std::move(c));
			}
			return contracts;
		}

		std::vector<ContractDefinition> Select(const std::vector<ContractDefinition>& pool, int count, int unlockedLevelIndex, const std::string& periodSeed)
		{
			std::vector<ContractDefinition> eligible;
			for (const ContractDefinition& task : pool)
				if (task.availableFromLevelIndex <= unlockedLevelIndex) eligible.push_back(task);
			std::stable_sort(eligible.begin(), eligible.end(), [](const ContractDefinition& a, const ContractDefinition& b) { return a.id < b.id; });
			if (eligible.empty() || count <= 0) return {};
			const size_t selected = std::clamp<size_t>(static_cast<size_t>(count), 1, eligible.size());
			const size_t start = Fnv1a(periodSeed) % eligible.size();
			std::vector<ContractDefinition> out;
			for (size_t i = 0; i < selected; ++i) out.push_back(eligible[(start + i) % eligible.size()]);
			return out;
		}
	}

	namespace progression_time
	{
		bool ParseIso(std::string_view text, int64_t& utcMs)
		{
			int64_t y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0, ms = 0;
			if (!Digits(text, 0, 4, y) || text.size() < 10 || text[4] != '-' || !Digits(text, 5, 2, mo) || text[7] != '-' || !Digits(text, 8, 2, d)) return false;
			if (mo < 1 || mo > 12 || d < 1 || d > 31) return false;
			size_t at = 10;
			if (at < text.size() && (text[at] == 'T' || text[at] == ' '))
			{
				if (!Digits(text, at + 1, 2, h) || at + 3 >= text.size() || text[at + 3] != ':' || !Digits(text, at + 4, 2, mi)) return false;
				at += 6;
				if (at < text.size() && text[at] == ':')
				{
					if (!Digits(text, at + 1, 2, s)) return false;
					at += 3;
					if (at < text.size() && (text[at] == '.' || text[at] == ','))
					{
						size_t digits = 0;
						++at;
						while (at < text.size() && text[at] >= '0' && text[at] <= '9')
						{
							if (digits < 3) ms = ms * 10 + (text[at] - '0');
							++digits;
							++at;
						}
						if (digits == 0) return false;
						for (size_t pad = digits; pad < 3; ++pad) ms *= 10;
					}
				}
				if (h > 23 || mi > 59 || s > 59) return false;
			}
			if (at < text.size() && (text[at] == 'Z' || text[at] == 'z')) ++at;
			if (at != text.size()) return false;
			utcMs = ((DaysFromCivil(y, mo, d) * 24 + h) * 60 + mi) * 60000 + s * 1000 + ms;
			return true;
		}

		std::string FormatIso(int64_t utcMs)
		{
			const int64_t days = FloorDiv(utcMs, MsPerDay);
			const int64_t inDay = utcMs - days * MsPerDay;
			int64_t y = 0, m = 0, d = 0;
			CivilFromDays(days, y, m, d);
			char buffer[40];
			std::snprintf(buffer, sizeof(buffer), "%04lld-%02lld-%02lldT%02lld:%02lld:%02lld.%03lldZ", static_cast<long long>(y), static_cast<long long>(m),
				static_cast<long long>(d), static_cast<long long>(inDay / 3600000), static_cast<long long>(inDay / 60000 % 60),
				static_cast<long long>(inDay / 1000 % 60), static_cast<long long>(inDay % 1000));
			return buffer;
		}

		std::string DateKey(int64_t ms)
		{
			int64_t y = 0, m = 0, d = 0;
			CivilFromDays(FloorDiv(ms, MsPerDay), y, m, d);
			char buffer[16];
			std::snprintf(buffer, sizeof(buffer), "%04lld-%02lld-%02lld", static_cast<long long>(y), static_cast<long long>(m), static_cast<long long>(d));
			return buffer;
		}
	}

	bool ProgressionRules::Load(std::string_view progressionRewardsJson, std::string_view campaignRouteJson, ProgressionRules& out, std::string& error)
	{
		JsonValue root;
		JsonValue route;
		if (!ParseJson(progressionRewardsJson, root, error)) { error = "progression_rewards: " + error; return false; }
		if (!ParseJson(campaignRouteJson, route, error)) { error = "campaign_route: " + error; return false; }
		JsonReader reader;
		reader.Obj(root, "progression_rewards");
		if (reader.Ok() && reader.Int(root, "schemaVersion") != 3) reader.Fail("progression_rewards: unsupported schemaVersion.");
		ProgressionRules rules;
		for (const JsonValue& booster : reader.Arr(root, "boosters")) rules.boosterMaxStack.emplace_back(reader.Str(booster, "id"), reader.Long(booster, "maxStack"));
		if (reader.Ok() && reader.Long(reader.Obj(root, "winStreak", "winStreak"), "maxLevel") != CampaignSave::WinStreakMaxLevel)
			reader.Fail("progression_rewards: winStreak.maxLevel differs from the save format's cap.");
		for (const JsonValue& chest : reader.Arr(root, "starChests"))
		{
			RewardBundle bundle;
			ReadBundle(chest, reader, bundle);
			rules.starChests.emplace_back(reader.Long(chest, "stars"), std::move(bundle));
		}
		for (const JsonValue& day : reader.Arr(reader.Obj(root, "loginTrack", "loginTrack"), "days"))
		{
			RewardBundle bundle;
			ReadBundle(day, reader, bundle);
			rules.loginTrackDays.push_back(std::move(bundle));
		}
		if (reader.Ok() && rules.loginTrackDays.empty()) reader.Fail("progression_rewards: the Supply Log has no days.");
		rules.dailyPool = ReadContracts(root, "dailyContracts", reader);
		rules.dailySelectionCount = reader.Int(root, "dailySelectionCount");
		rules.weeklyPool = ReadContracts(root, "weeklyContracts", reader);
		rules.weeklySelectionCount = reader.Int(root, "weeklySelectionCount");
		ReadBundle(reader.Obj(root, "weeklyCompletionChest", "weeklyCompletionChest"), reader, rules.weeklyCompletionChest);
		for (const JsonValue& item : reader.Arr(root, "achievements"))
		{
			AchievementDefinition a;
			a.id = reader.Str(item, "id");
			a.eventType = reader.Str(item, "eventType");
			a.target = reader.Long(item, "target");
			a.cosmeticId = reader.Str(item, "cosmeticId");
			a.availableFromLevelIndex = OptionalInt(item, "availableFromLevelIndex", reader);
			rules.achievements.push_back(std::move(a));
		}
		for (const JsonValue& item : reader.Arr(root, "weeklyRuleSets"))
		{
			WeeklyRuleSetDefinition r;
			r.id = reader.Str(item, "id");
			r.effect = reader.Str(item, "effect");
			r.bonusScrap = reader.Long(item, "bonusScrap");
			r.minimumPoweredGears = OptionalInt(item, "minimumPoweredGears", reader);
			rules.weeklyRuleSets.push_back(std::move(r));
		}
		for (const JsonValue& item : reader.Arr(root, "weeklyEventTiers")) rules.eventTiers.push_back({ reader.Long(item, "points"), reader.Long(item, "scrap") });

		reader.Obj(route, "campaign_route");
		for (const JsonValue& node : reader.Arr(route, "nodes")) rules.levelIds.push_back(reader.Str(node, "id"));
		if (reader.Ok() && rules.levelIds.empty()) reader.Fail("campaign_route: no nodes.");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(rules);
		return true;
	}

	std::map<std::string, int64_t> ProgressionRules::BoosterMaxStackMap() const
	{
		return std::map<std::string, int64_t>(boosterMaxStack.begin(), boosterMaxStack.end());
	}

	std::vector<ContractDefinition> ProgressionRules::DailyFor(int unlockedLevelIndex, const std::string& dayKey) const
	{
		return Select(dailyPool, dailySelectionCount, unlockedLevelIndex, "daily:" + dayKey);
	}

	std::vector<ContractDefinition> ProgressionRules::WeeklyFor(int unlockedLevelIndex, const std::string& weekKey) const
	{
		return Select(weeklyPool, weeklySelectionCount, unlockedLevelIndex, "weekly:" + weekKey);
	}

	const WeeklyRuleSetDefinition* ProgressionRules::WeeklyRuleFor(const std::string& weekKey) const
	{
		if (weeklyRuleSets.empty()) return nullptr;
		std::vector<const WeeklyRuleSetDefinition*> ordered;
		for (const WeeklyRuleSetDefinition& rule : weeklyRuleSets) ordered.push_back(&rule);
		std::stable_sort(ordered.begin(), ordered.end(), [](const auto* a, const auto* b) { return a->id < b->id; });
		int64_t parsed = 0;
		if (!progression_time::ParseIso(weekKey, parsed)) return ordered.front();
		// Only the date matters: whole days from Monday 2026-01-05, divided towards zero as Dart's ~/ does.
		const int64_t days = FloorDiv(parsed, MsPerDay) - DaysFromCivil(2026, 1, 5);
		const int64_t weekIndex = days / 7;
		const int64_t count = static_cast<int64_t>(ordered.size());
		return ordered[static_cast<size_t>(((weekIndex % count) + count) % count)];
	}

	std::string ProgressionRules::ChapterOf(const std::string& levelId)
	{
		const size_t dash = levelId.rfind('-');
		return dash == std::string::npos ? levelId : levelId.substr(0, dash);
	}

	CampaignProgress CampaignProgress::Fresh(const ProgressionRules& rules, const AssetRules& assetRules, int utcOffsetMinutes)
	{
		CampaignSave save;
		save.wallet = Wallet(assetRules);
		return CampaignProgress(rules, std::move(save), utcOffsetMinutes);
	}

	int64_t CampaignProgress::TotalStars() const
	{
		int64_t total = 0;
		for (const auto& entry : save.bestStars) total += entry.second;
		return total;
	}

	int CampaignProgress::UnlockedLevelIndex() const
	{
		const auto& levels = rules->levelIds;
		size_t index = 0;
		while (index + 1 < levels.size() && Contains(save.bestStars, levels[index])) ++index;
		return static_cast<int>(index);
	}

	const RewardBundle& CampaignProgress::NextLoginReward() const
	{
		const auto& days = rules->loginTrackDays;
		return days[static_cast<size_t>(save.loginStep % static_cast<int64_t>(days.size()))];
	}

	int64_t CampaignProgress::EffectiveNow(int64_t nowUtcMs, bool observe)
	{
		int64_t last = 0;
		if (progression_time::ParseIso(save.lastObservedUtc, last) && nowUtcMs < last)
		{
			if (observe) clockRollbackDetected = true;
			return last;
		}
		if (observe) save.lastObservedUtc = progression_time::FormatIso(nowUtcMs);
		return nowUtcMs;
	}

	std::string CampaignProgress::LocalDateKey(int64_t utcMs) const
	{
		return progression_time::DateKey(utcMs + static_cast<int64_t>(utcOffsetMinutes) * 60000);
	}

	void CampaignProgress::EnsurePeriods(int64_t utcMs)
	{
		const std::string today = LocalDateKey(utcMs);
		if (save.dayKey != today)
		{
			save.dayKey = today;
			save.contractProgress.clear();
			save.claimedContracts.clear();
			save.activeDailyContractIds.clear();
		}
		const int64_t localDays = FloorDiv(utcMs + static_cast<int64_t>(utcOffsetMinutes) * 60000, MsPerDay);
		const int64_t weekdayFromMonday = ((localDays + 3) % 7 + 7) % 7; // 1970-01-01 was a Thursday
		const std::string currentWeek = progression_time::DateKey((localDays - weekdayFromMonday) * MsPerDay);
		if (save.weekKey != currentWeek)
		{
			save.weekKey = currentWeek;
			save.eventPoints = 0;
			save.claimedEventTiers.clear();
			save.weeklyBestStars.clear();
			save.weeklyContractProgress.clear();
			save.claimedWeeklyContracts.clear();
			save.weeklyCompletionChestClaimed = false;
			save.activeWeeklyContractIds.clear();
			save.activeWeeklyRuleSetId.clear();
		}
	}

	bool CampaignProgress::Grant(const RewardBundle& reward, const std::string& key, const std::string& source, int64_t utcMs)
	{
		TxnRequest request;
		request.idempotencyKey = key;
		request.type = "grant";
		request.source = source;
		if (reward.scrap > 0) request.deltas.push_back({ CampaignSave::WorkshopScrap, reward.scrap });
		for (const auto& booster : reward.boosters)
			if (booster.second > 0) request.deltas.push_back({ booster.first, booster.second });
		if (request.deltas.empty()) return true;
		return save.wallet.Apply(request, progression_time::FormatIso(utcMs)).status != TxnStatus::Rejected;
	}

	bool CampaignProgress::CanClaimLogin(int64_t nowUtcMs)
	{
		return save.lastLoginClaimDay != LocalDateKey(EffectiveNow(nowUtcMs, false));
	}

	bool CampaignProgress::ClaimLogin(int64_t nowUtcMs)
	{
		const int64_t now = EffectiveNow(nowUtcMs);
		EnsurePeriods(now);
		const std::string today = LocalDateKey(now);
		if (save.lastLoginClaimDay == today) return false;
		if (!Grant(NextLoginReward(), "supply_log:" + std::to_string(save.loginStep), "supply_log", now)) return false;
		++save.loginStep;
		save.lastLoginClaimDay = today;
		return true;
	}

	bool CampaignProgress::CanClaimStarChest(int64_t stars) const
	{
		const bool exists = std::any_of(rules->starChests.begin(), rules->starChests.end(), [&](const auto& chest) { return chest.first == stars; });
		return exists && TotalStars() >= stars && save.claimedStarChests.count(stars) == 0;
	}

	bool CampaignProgress::ClaimStarChest(int64_t stars, int64_t nowUtcMs)
	{
		if (!CanClaimStarChest(stars)) return false;
		const auto chest = std::find_if(rules->starChests.begin(), rules->starChests.end(), [&](const auto& item) { return item.first == stars; });
		if (!Grant(chest->second, "star_chest:" + std::to_string(stars), "star_chest", EffectiveNow(nowUtcMs))) return false;
		save.claimedStarChests.insert(stars);
		return true;
	}

	std::vector<int> OpeningSoldierLanes(int64_t streakLevel, bool vanguard)
	{
		std::vector<int> lanes;
		const int64_t streak = std::clamp<int64_t>(streakLevel, 0, CampaignSave::WinStreakMaxLevel);
		for (int64_t i = 0; i < streak; ++i) lanes.push_back(StreakSoldierLaneOrder[i]);
		if (vanguard) lanes.insert(lanes.end(), { 0, 1, 2 });
		return lanes;
	}

	Combatant OpeningSoldier(int index, int lane)
	{
		CombatantStats stats;
		stats.health = 30;
		stats.armor = 1;
		stats.damage = 5;
		stats.attackRangeMm = 250;
		stats.movementMmPerTick = 40;
		stats.attackIntervalTicks = 24;
		return Combatant(OpeningSoldierFirstId + index, CombatFaction::Friendly, lane, 0, stats);
	}

	bool CampaignProgress::ConsumeBooster(const std::string& id, const std::optional<std::string>& attemptKey, int64_t nowUtcMs)
	{
		const std::string key = "booster_use:" + (attemptKey.has_value() ? *attemptKey : "auto-" + std::to_string(save.wallet.Sequence())) + ":" + id;
		if (save.wallet.HasProcessed(key)) return true;
		TxnRequest request;
		request.idempotencyKey = key;
		request.type = "spend";
		request.source = "mission_start";
		request.referenceId = attemptKey.value_or("");
		request.deltas.push_back({ id, -1 });
		return save.wallet.Apply(request, progression_time::FormatIso(EffectiveNow(nowUtcMs, false))).status == TxnStatus::Applied;
	}

	std::vector<ContractDefinition> CampaignProgress::ResolveActive(const std::vector<std::string>& ids, const std::vector<ContractDefinition>& pool) const
	{
		const int unlocked = UnlockedLevelIndex();
		std::vector<ContractDefinition> out;
		for (const std::string& id : ids)
		{
			// Dart builds {id: task} from the pool, so a repeated id resolves to its last definition.
			const auto found = std::find_if(pool.rbegin(), pool.rend(), [&](const ContractDefinition& task) { return task.id == id; });
			if (found != pool.rend() && found->availableFromLevelIndex <= unlocked) out.push_back(*found);
		}
		return out;
	}

	std::vector<ContractDefinition> CampaignProgress::DailyContracts(int64_t nowUtcMs)
	{
		EnsurePeriods(EffectiveNow(nowUtcMs, false));
		if (save.activeDailyContractIds.empty())
			for (const ContractDefinition& task : rules->DailyFor(UnlockedLevelIndex(), save.dayKey)) save.activeDailyContractIds.push_back(task.id);
		return ResolveActive(save.activeDailyContractIds, rules->dailyPool);
	}

	std::vector<ContractDefinition> CampaignProgress::WeeklyContracts(int64_t nowUtcMs)
	{
		EnsurePeriods(EffectiveNow(nowUtcMs, false));
		if (save.activeWeeklyContractIds.empty())
			for (const ContractDefinition& task : rules->WeeklyFor(UnlockedLevelIndex(), save.weekKey)) save.activeWeeklyContractIds.push_back(task.id);
		return ResolveActive(save.activeWeeklyContractIds, rules->weeklyPool);
	}

	const WeeklyRuleSetDefinition* CampaignProgress::WeeklyRule(int64_t nowUtcMs)
	{
		EnsurePeriods(EffectiveNow(nowUtcMs, false));
		if (save.activeWeeklyRuleSetId.empty())
		{
			const WeeklyRuleSetDefinition* rule = rules->WeeklyRuleFor(save.weekKey);
			save.activeWeeklyRuleSetId = rule != nullptr ? rule->id : "";
		}
		for (const WeeklyRuleSetDefinition& rule : rules->weeklyRuleSets)
			if (rule.id == save.activeWeeklyRuleSetId) return &rule;
		return nullptr;
	}

	void CampaignProgress::RefreshPeriods(int64_t nowUtcMs) { EnsurePeriods(EffectiveNow(nowUtcMs)); }

	void CampaignProgress::RecordSetup(int64_t poweredGearCount, int64_t nowUtcMs)
	{
		const int64_t now = EffectiveNow(nowUtcMs);
		EnsurePeriods(now);
		const std::vector<ContractDefinition> daily = DailyContracts(now);
		const std::vector<ContractDefinition> weekly = WeeklyContracts(now);
		RecordBestSetup(daily, poweredGearCount, now, false);
		RecordBestSetup(weekly, poweredGearCount, now, true);
	}

	void CampaignProgress::RecordLaneCommand(int64_t nowUtcMs)
	{
		const int64_t now = EffectiveNow(nowUtcMs);
		EnsurePeriods(now);
		AdvanceContracts("lane_command", 1, now);
	}

	bool CampaignProgress::RecordVictory(const std::string& levelId, int64_t stars, int64_t nowUtcMs, int64_t poweredGearCount, bool usedVanguard, int64_t mergeCount)
	{
		const auto& levels = rules->levelIds;
		const auto levelIt = std::find(levels.begin(), levels.end(), levelId);
		if (levelIt == levels.end() || stars < 1 || stars > 3) return false;
		const int64_t now = EffectiveNow(nowUtcMs);
		EnsurePeriods(now);
		const int levelIndex = static_cast<int>(levelIt - levels.begin());
		if (!IsUnlocked(levelIndex)) return false;

		const int64_t previous = Get(save.bestStars, levelId);
		const int64_t previousWeekly = Get(save.weeklyBestStars, levelId);
		const bool firstClear = previous == 0;
		Put(save.bestStars, levelId, std::max(stars, previous));
		if (stars > previousWeekly)
		{
			Put(save.weeklyBestStars, levelId, stars);
			save.eventPoints += stars - previousWeekly;
		}
		if (firstClear) Grant(RewardBundle{ 3 + stars, {} }, "first_clear:" + levelId, "campaign", now);

		const int achievementUnlockIndex = UnlockedLevelIndex();
		RecordAchievementEvent("mission_clear", 1, achievementUnlockIndex);
		if (stars == 3) RecordAchievementEvent("three_star_clear", 1, achievementUnlockIndex);
		const bool isChapterFinal = levelIndex == static_cast<int>(levels.size()) - 1
			|| ProgressionRules::ChapterOf(levels[static_cast<size_t>(levelIndex) + 1]) != ProgressionRules::ChapterOf(levelId);
		if (isChapterFinal) RecordAchievementEvent("chapter_clear", 1, achievementUnlockIndex);
		if (mergeCount > 0) RecordAchievementEvent("gear_merge", mergeCount, achievementUnlockIndex);

		if (const WeeklyRuleSetDefinition* weeklyRule = WeeklyRule(now))
		{
			bool qualifies = false;
			if (weeklyRule->effect == "no_vanguard") qualifies = !usedVanguard;
			else if (weeklyRule->effect == "powered_gear_minimum") qualifies = poweredGearCount >= weeklyRule->minimumPoweredGears;
			if (qualifies)
				Grant(RewardBundle{ weeklyRule->bonusScrap, {} }, "weekly_rule:" + save.weekKey + ":" + weeklyRule->id + ":" + levelId, "weekly_rule_set", now);
		}
		if (save.winStreak < CampaignSave::WinStreakMaxLevel) ++save.winStreak;
		AdvanceContracts("mission_clear", 1, now);
		return true;
	}

	void CampaignProgress::RecordAchievementEvent(const std::string& eventType, int64_t amount, int unlockedIndex)
	{
		if (amount <= 0) return;
		for (const AchievementDefinition& achievement : rules->achievements)
		{
			if (achievement.eventType != eventType || achievement.availableFromLevelIndex > unlockedIndex || save.completedAchievements.count(achievement.id) > 0) continue;
			const int64_t next = std::min(Get(save.achievementProgress, achievement.id) + amount, achievement.target);
			Put(save.achievementProgress, achievement.id, next);
			if (next >= achievement.target) save.completedAchievements.insert(achievement.id);
		}
	}

	bool CampaignProgress::CanClaimWeeklyCompletionChest(int64_t nowUtcMs)
	{
		const int64_t now = EffectiveNow(nowUtcMs, false);
		EnsurePeriods(now);
		const std::vector<ContractDefinition> tasks = WeeklyContracts(now);
		const bool allClaimed = std::all_of(tasks.begin(), tasks.end(), [&](const ContractDefinition& task) { return save.claimedWeeklyContracts.count(task.id) > 0; });
		return !tasks.empty() && allClaimed && !save.weeklyCompletionChestClaimed;
	}

	bool CampaignProgress::ClaimWeeklyCompletionChest(int64_t nowUtcMs)
	{
		if (!CanClaimWeeklyCompletionChest(nowUtcMs)) return false;
		const int64_t now = EffectiveNow(nowUtcMs);
		if (!Grant(rules->weeklyCompletionChest, "weekly_completion_chest:" + save.weekKey, "weekly_contract_chest", now)) return false;
		save.weeklyCompletionChestClaimed = true;
		return true;
	}

	bool CampaignProgress::ClaimEventTier(int64_t points, int64_t nowUtcMs)
	{
		const auto tier = std::find_if(rules->eventTiers.begin(), rules->eventTiers.end(), [&](const EventRewardTier& item) { return item.points == points; });
		if (tier == rules->eventTiers.end() || save.eventPoints < tier->points || save.claimedEventTiers.count(points) > 0) return false;
		// The key uses the current week before the clock is observed, as the Dart claim does.
		const std::string key = "scrapstorm:" + save.weekKey + ":" + std::to_string(points);
		if (!Grant(RewardBundle{ tier->scrap, {} }, key, "scrapstorm", EffectiveNow(nowUtcMs))) return false;
		save.claimedEventTiers.insert(points);
		return true;
	}

	void CampaignProgress::AdvanceContracts(const std::string& eventType, int64_t amount, int64_t utcMs)
	{
		for (const ContractDefinition& task : DailyContracts(utcMs))
			if (task.eventType == eventType) AdvanceContract(task, amount, utcMs, false);
		for (const ContractDefinition& task : WeeklyContracts(utcMs))
			if (task.eventType == eventType) AdvanceContract(task, amount, utcMs, true);
	}

	void CampaignProgress::RecordBestSetup(const std::vector<ContractDefinition>& tasks, int64_t poweredGearCount, int64_t utcMs, bool weekly)
	{
		OrderedIntMap& values = weekly ? save.weeklyContractProgress : save.contractProgress;
		const std::set<std::string>& claimed = weekly ? save.claimedWeeklyContracts : save.claimedContracts;
		for (const ContractDefinition& task : tasks)
		{
			if (task.eventType != "powered_gear_count" || claimed.count(task.id) > 0) continue;
			const int64_t setup = std::clamp<int64_t>(poweredGearCount, 0, task.target);
			if (setup > Get(values, task.id))
			{
				Put(values, task.id, setup);
				CompleteContractIfReady(task, utcMs, weekly);
			}
		}
	}

	void CampaignProgress::AdvanceContract(const ContractDefinition& task, int64_t amount, int64_t utcMs, bool weekly)
	{
		OrderedIntMap& values = weekly ? save.weeklyContractProgress : save.contractProgress;
		const std::set<std::string>& claimed = weekly ? save.claimedWeeklyContracts : save.claimedContracts;
		if (claimed.count(task.id) > 0) return;
		Put(values, task.id, std::clamp<int64_t>(Get(values, task.id) + amount, 0, task.target));
		CompleteContractIfReady(task, utcMs, weekly);
	}

	void CampaignProgress::CompleteContractIfReady(const ContractDefinition& task, int64_t utcMs, bool weekly)
	{
		const OrderedIntMap& values = weekly ? save.weeklyContractProgress : save.contractProgress;
		std::set<std::string>& claimed = weekly ? save.claimedWeeklyContracts : save.claimedContracts;
		const std::string key = weekly ? "weekly_contract:" + save.weekKey + ":" + task.id : "contract:" + save.dayKey + ":" + task.id;
		if (Contains(values, task.id) && Get(values, task.id) == task.target && claimed.count(task.id) == 0
			&& Grant(RewardBundle{ task.scrapReward, {} }, key, weekly ? "weekly_contract" : "daily_contract", utcMs))
			claimed.insert(task.id);
	}
}

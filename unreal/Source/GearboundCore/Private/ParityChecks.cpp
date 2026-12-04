#include "GearboundCore/ParityChecks.h"

#include "GearboundCore/AdPolicy.h"
#include "GearboundCore/BattleSession.h"
#include "GearboundCore/CampaignSave.h"
#include "GearboundCore/CombatScenario.h"
#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/Progression.h"
#include "GearboundCore/Projection.h"
#include "GearboundCore/SeededRandom.h"
#include "GearboundCore/SharedData.h"
#include "GearboundCore/SharedJson.h"
#include "GearboundCore/CampaignStore.h"
#include "GearboundCore/MissionCheckpoint.h"
#include "GearboundCore/MissionFlow.h"
#include "GearboundCore/UiTokens.h"
#include "GearboundCore/Wallet.h"
#include "GearboundCore/Workshop.h"

#include <algorithm>
#include <map>
#include <unordered_set>

namespace gearbound::core
{
	namespace
	{
		bool LoadFixture(const SharedFileReader& read, const std::string& path, JsonValue& out, ParityReport& report)
		{
			std::string text;
			std::string error;
			if (!read(path, text)) { report.Expect(false, "could not read shared/" + path); return false; }
			if (!ParseJson(text, out, error)) { report.Expect(false, path + ": " + error); return false; }
			return true;
		}

		bool ReadShared(const SharedFileReader& read, const std::string& path, std::string& text, ParityReport& report)
		{
			if (read(path, text)) return true;
			report.Expect(false, "could not read shared/" + path);
			return false;
		}

		void CheckRandomVectors(const SharedFileReader& read, ParityReport& report)
		{
			JsonValue fixture;
			if (!LoadFixture(read, "test-fixtures/random_vectors.json", fixture, report)) return;
			JsonReader reader;
			report.Expect(reader.Long(fixture, "zeroSeedReplacement") == SeededRandom::ZeroSeedReplacement, "zero seed replacement");
			for (const JsonValue& c : reader.Arr(fixture, "nextUintCases"))
			{
				const int64_t seed = reader.Long(c, "seed");
				SeededRandom rng(static_cast<uint32_t>(seed));
				int index = 0;
				for (const JsonValue& expected : reader.Arr(c, "nextUint"))
				{
					const uint32_t actual = rng.NextUint();
					report.Expect(expected.integer == static_cast<int64_t>(actual),
						"seed " + std::to_string(seed) + " draw " + std::to_string(index) + ": expected " + std::to_string(expected.integer)
						+ ", got " + std::to_string(actual));
					++index;
				}
			}
			const JsonValue& intCase = reader.Obj(fixture, "nextIntCase", "nextIntCase");
			SeededRandom rng(static_cast<uint32_t>(reader.Long(intCase, "seed")));
			const auto& bounds = reader.Arr(intCase, "bounds");
			const auto& results = reader.Arr(intCase, "results");
			report.Expect(bounds.size() == results.size(), "nextInt bounds and results have the same length");
			for (size_t i = 0; i < bounds.size() && i < results.size(); ++i)
			{
				const int actual = rng.NextInt(static_cast<int>(bounds[i].integer));
				report.Expect(actual == results[i].integer, "nextInt case " + std::to_string(i) + ": expected "
					+ std::to_string(results[i].integer) + ", got " + std::to_string(actual));
			}
			report.Expect(rng.Draws() == static_cast<int>(bounds.size()), "NextInt consumes exactly one draw per call");
			report.Expect(reader.Ok(), "random_vectors.json shape: " + reader.Error());
		}

		void CheckJsonStrictness(const SharedFileReader&, ParityReport& report)
		{
			JsonValue value;
			std::string error;
			report.Expect(!ParseJson("{\"a\":1,}", value, error), "rejects a trailing comma");
			report.Expect(!ParseJson("{\"a\":1,\"a\":2}", value, error), "rejects duplicate keys");
			report.Expect(!ParseJson("[1 2]", value, error), "rejects a missing separator");
			report.Expect(!ParseJson("{} {}", value, error), "rejects trailing content");
			report.Expect(ParseJson("-3", value, error) && value.type == JsonValue::Type::Integer && value.integer == -3, "reads -3 as an integer");
			report.Expect(ParseJson("\"\\u00e9\"", value, error) && value.string == "\xC3\xA9", "decodes \\u escapes to UTF-8");
		}

		void CheckGearNetworkRules(const SharedFileReader&, ParityReport& report)
		{
			{
				GearBoard board;
				report.Expect(board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0)), "chain: place core");
				report.Expect(board.TryPlace(MakeOpenGear("shaft", GearKind::Transmission, 1, 0)), "chain: place shaft");
				report.Expect(board.TryPlace(MakeOpenGear("mill", GearKind::Output, 2, 0, 90)), "chain: place mill");
				const auto result = RebuildNetwork(board);
				report.Expect(result.Find("mill")->state == NetworkState::Powered, "chain-powered: output is powered");
				report.Expect(result.Find("core")->rotationParity == 0, "chain-powered: core parity 0");
				report.Expect(result.Find("shaft")->rotationParity == 1, "chain-powered: shaft parity alternates");
				report.Expect(result.Find("mill")->effectiveIntervalTicks == 90, "chain-powered: unboosted interval");
			}
			{
				GearBoard board;
				board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0));
				board.TryPlace(MakeOpenGear("mill", GearKind::Output, 4, 4, 90));
				report.Expect(RebuildNetwork(board).Find("mill")->state == NetworkState::Unpowered, "disconnected: output is unpowered");
			}
			{
				GearBoard board;
				board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0));
				board.TryPlace(MakeOpenGear("shaft", GearKind::Transmission, 1, 0));
				board.TryPlace(MakeOpenGear("mill", GearKind::Output, 2, 0, 90));
				board.RemoveAt(1, 0);
				report.Expect(RebuildNetwork(board).Find("mill")->state == NetworkState::Unpowered, "removed-coupler: output is unpowered");
			}
			{
				GearBoard board;
				board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0));
				for (int i = 1; i <= 4; ++i) board.TryPlace(MakeOpenGear("b" + std::to_string(i), GearKind::Booster, i, 0));
				board.TryPlace(MakeOpenGear("mill", GearKind::Output, 4, 1, 90));
				const GearNodeResult* output = RebuildNetwork(board).Find("mill");
				report.Expect(output->boosterBonusPercent == 30, "booster-cap: four boosters cap at 30 percent");
				report.Expect(output->effectiveIntervalTicks == 70, "booster-cap: interval 90 becomes 70");
			}
			{
				GearBoard board;
				report.Expect(!board.TryPlace(MakeOpenGear("bad", GearKind::Core, -1, 0)), "placement rejects out-of-bounds cells");
				report.Expect(board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0)), "placement accepts a free cell");
				report.Expect(!board.TryPlace(MakeOpenGear("other", GearKind::Output, 0, 0)), "placement rejects occupied cells");
				report.Expect(!board.TryPlace(MakeOpenGear("core-b", GearKind::Core, 4, 4)), "initial board allows only one core");
			}
			{
				GearBoard board;
				board.TryPlace(MakeOpenGear("core", GearKind::Core, 0, 0));
				board.TryPlace(MakeOpenGear("east", GearKind::Transmission, 1, 0));
				board.TryPlace(MakeOpenGear("south", GearKind::Transmission, 0, 1));
				board.TryPlace(MakeOpenGear("corner", GearKind::Transmission, 1, 1));
				const auto result = RebuildNetwork(board);
				report.Expect(result.Find("corner")->state == NetworkState::Powered, "even-loop: loop stays powered");
				report.Expect(result.Find("corner")->rotationParity == 0, "even-loop: parity is consistent");
			}
			{
				GearBoard board(5, 5, 2);
				board.TryPlace(MakeOpenGear("core-a", GearKind::Core, 0, 0));
				board.TryPlace(MakeOpenGear("core-b", GearKind::Core, 1, 0));
				board.TryPlace(MakeOpenGear("mill", GearKind::Output, 2, 0, 90));
				report.Expect(RebuildNetwork(board).Find("mill")->state == NetworkState::Conflicted, "two-cores: component is conflicted");
			}
			{
				GearBoard board;
				GearOptions press;
				press.baseIntervalTicks = 90;
				press.definitionId = "unit.press";
				GearNode a;
				GearNode b;
				std::string error;
				MakeGear("press-a", GearKind::Output, 2, 1, { Direction::West }, press, a, error);
				MakeGear("press-b", GearKind::Output, 1, 0, { Direction::West }, press, b, error);
				board.TryPlace(a);
				board.TryPlace(b);
				GearNode merged;
				report.Expect(board.TryMerge(2, 1, 1, 0, 3, 60, merged, error), "merge accepts a matching pair");
				report.Expect(merged.x == 1 && merged.y == 0, "merge keeps the row-major first cell");
				report.Expect(merged.tier == 2 && merged.baseIntervalTicks == 60, "merge raises the tier and interval");
				report.Expect(merged.id == "unit.press:t2@1,0", "merge builds a stable ID");
				report.Expect(board.At(2, 1) == nullptr, "merge consumes the other gear");
			}
			{
				GearBoard board;
				GearOptions tierOne;
				tierOne.baseIntervalTicks = 90;
				tierOne.definitionId = "unit.press";
				GearOptions tierTwo = tierOne;
				tierTwo.baseIntervalTicks = 60;
				tierTwo.tier = 2;
				GearNode a;
				GearNode b;
				std::string error;
				MakeGear("press-a", GearKind::Output, 0, 0, { Direction::East }, tierOne, a, error);
				MakeGear("press-b", GearKind::Output, 1, 0, { Direction::West }, tierTwo, b, error);
				board.TryPlace(a);
				board.TryPlace(b);
				GearNode merged;
				report.Expect(!board.TryMerge(0, 0, 1, 0, 3, 40, merged, error), "merge rejects mismatched tiers");
				report.Expect(board.At(0, 0) != nullptr && board.At(1, 0) != nullptr, "a rejected merge leaves the board unchanged");
			}
			{
				// Ports must be reciprocal: an east-facing port next to a gear with no west port does not link.
				GearBoard board;
				GearNode core;
				GearNode mill;
				std::string error;
				GearOptions millOptions;
				millOptions.baseIntervalTicks = 90;
				MakeGear("core", GearKind::Core, 0, 0, { Direction::East }, {}, core, error);
				MakeGear("mill", GearKind::Output, 1, 0, { Direction::North }, millOptions, mill, error);
				board.TryPlace(core);
				board.TryPlace(mill);
				report.Expect(RebuildNetwork(board).Find("mill")->state == NetworkState::Unpowered, "one-sided ports do not link");
				board.At(1, 0)->RotateClockwise();
				board.At(1, 0)->RotateClockwise();
				board.At(1, 0)->RotateClockwise();
				report.Expect(RebuildNetwork(board).Find("mill")->state == NetworkState::Powered, "rotating the port to face west links it");
			}
		}

		void CheckWaveSchedules(const SharedFileReader& read, ParityReport& report)
		{
			std::string missionText;
			std::string enemiesText;
			JsonValue fixture;
			if (!ReadShared(read, "waves/mission_001.json", missionText, report) || !ReadShared(read, "enemies/enemies.json", enemiesText, report)
				|| !LoadFixture(read, "test-fixtures/mission_001_spawns.json", fixture, report))
				return;
			MissionDefinition mission;
			std::vector<EnemyDefinition> enemies;
			std::string error;
			if (!LoadMission(missionText, mission, error) || !LoadEnemies(enemiesText, enemies, error)) { report.Expect(false, error); return; }

			JsonReader reader;
			const auto& waves = reader.Arr(fixture, "waves");
			report.Expect(waves.size() == mission.waves.size(), "mission_001 wave count matches the spawn fixture");
			for (size_t w = 0; w < waves.size() && w < mission.waves.size(); ++w)
			{
				std::vector<std::string> expected;
				for (const JsonValue& s : reader.Arr(waves[w], "spawns"))
					expected.push_back(std::to_string(reader.Int(s, "tick")) + ":" + std::to_string(reader.Int(s, "lane")) + ":" + reader.Str(s, "enemyId"));
				std::vector<ScheduledSpawn> schedule;
				report.Expect(ScheduleWave(mission.waves[w], schedule, error), mission.waves[w].id + ": schedules");
				std::vector<std::string> actual;
				for (const ScheduledSpawn& s : schedule) actual.push_back(std::to_string(s.tick) + ":" + std::to_string(s.lane) + ":" + s.enemyId);
				report.Expect(actual == expected, mission.waves[w].id + ": schedule matches mission_001_spawns.json");
				WaveDefinition built;
				report.Expect(BuildWave(mission.waves[w], enemies, built, error) && built.spawns.size() == expected.size(),
					mission.waves[w].id + ": builds every spawn");
			}
			report.Expect(reader.Ok(), "mission_001_spawns.json shape: " + reader.Error());
		}

		GearBoard PressBoard(const std::vector<int>& pressLanes)
		{
			GearBoard board;
			board.TryPlace(MakeOpenGear("core", GearKind::Core, 2, 2));
			const int cells[][2] = { { 1, 2 }, { 3, 2 }, { 2, 1 } };
			for (size_t i = 0; i < pressLanes.size(); ++i)
			{
				GearOptions press;
				press.baseIntervalTicks = 90;
				press.outputKind = GearOutputKind::SpawnInfantry;
				press.targetLane = pressLanes[i];
				GearNode node;
				std::string error;
				const std::vector<Direction> ports(std::begin(AllDirections), std::end(AllDirections));
				MakeGear("press-" + std::to_string(i), GearKind::Output, cells[i][0], cells[i][1], ports, press, node, error);
				board.TryPlace(node);
			}
			return board;
		}

		/// Plays wave one on a board of presses. With handoverLanes, the session starts on the first board and
		/// receives the second through ReplaceBoard before the wave, as the Unreal client hands over the workshop board.
		BattlePhase PlaySharedWaveOne(const MissionDefinition& mission, const std::vector<EnemyDefinition>& enemies, const std::vector<int>& pressLanes,
			const std::vector<int>* handoverLanes = nullptr, ParityReport* report = nullptr)
		{
			GearBoard board = PressBoard(pressLanes);
			WaveDefinition wave;
			std::string error;
			BuildWave(mission.waves[0], enemies, wave, error);
			GearNetworkResult network = RebuildNetwork(board);
			BattleSession session(std::move(board), std::move(network), { std::move(wave) });
			if (handoverLanes != nullptr)
			{
				const GearBoard edited = PressBoard(*handoverLanes);
				const bool accepted = session.ReplaceBoard(edited);
				if (report != nullptr)
				{
					report->Expect(accepted && session.Board().Nodes().size() == edited.Nodes().size(), "ReplaceBoard is accepted in preparation");
					report->Expect(session.Network().edges == RebuildNetwork(edited).edges, "ReplaceBoard rebuilds the network");
				}
			}
			session.Start();
			if (report != nullptr && handoverLanes != nullptr)
				report->Expect(!session.ReplaceBoard(PressBoard({})), "ReplaceBoard is refused during combat");
			for (int tick = 0; tick < 30 * 120 && session.Phase() == BattlePhase::Combat; ++tick) session.Tick();
			return session.Phase();
		}

		void CheckSharedWaveOne(const SharedFileReader& read, ParityReport& report)
		{
			std::string missionText;
			std::string enemiesText;
			if (!ReadShared(read, "waves/mission_001.json", missionText, report) || !ReadShared(read, "enemies/enemies.json", enemiesText, report)) return;
			MissionDefinition mission;
			std::vector<EnemyDefinition> enemies;
			std::string error;
			if (!LoadMission(missionText, mission, error) || !LoadEnemies(enemiesText, enemies, error) || mission.waves.empty())
			{
				report.Expect(false, "mission_001 loads: " + error);
				return;
			}
			// Design pressure: one press plus an idle hero cannot cover three lanes.
			report.Expect(PlaySharedWaveOne(mission, enemies, { 1 }) == BattlePhase::Defeat, "wave one is lost with undefended side lanes");
			report.Expect(PlaySharedWaveOne(mission, enemies, { 0, 2 }) == BattlePhase::Victory, "wave one is won when presses cover the side lanes");
			const std::vector<int> covered = { 0, 2 };
			report.Expect(PlaySharedWaveOne(mission, enemies, { 1 }, &covered, &report) == BattlePhase::Victory,
				"a board handed over before the wave decides it: covering the side lanes wins");
		}

		void CheckCombatTraces(const SharedFileReader& read, ParityReport& report)
		{
			std::string scenarios;
			std::string mission;
			std::string enemies;
			std::string rules;
			JsonValue traces;
			if (!ReadShared(read, "test-fixtures/combat_scenarios.json", scenarios, report) || !ReadShared(read, "waves/mission_001.json", mission, report)
				|| !ReadShared(read, "enemies/enemies.json", enemies, report) || !ReadShared(read, "configs/gear_rules.json", rules, report)
				|| !LoadFixture(read, "test-fixtures/combat_traces.json", traces, report))
				return;
			std::vector<CombatScenarioResult> results;
			std::string error;
			if (!RunCombatScenarios(scenarios, mission, enemies, rules, results, error)) { report.Expect(false, "combat scenarios run: " + error); return; }

			JsonReader reader;
			const auto& expected = reader.Arr(traces, "results");
			report.Expect(expected.size() == results.size(), "combat trace count: expected " + std::to_string(expected.size())
				+ ", got " + std::to_string(results.size()));
			for (size_t i = 0; i < expected.size() && i < results.size(); ++i)
			{
				const JsonValue& e = expected[i];
				const CombatScenarioResult& r = results[i];
				const std::string id = reader.Str(e, "id");
				report.Expect(id == r.id, "scenario " + std::to_string(i) + " id: expected " + id + ", got " + r.id);
				report.Expect(reader.Str(e, "phase") == r.phase, id + " phase: expected " + reader.Str(e, "phase") + ", got " + r.phase);
				report.Expect(reader.Int(e, "elapsedTicks") == r.elapsedTicks, id + " elapsedTicks: expected "
					+ std::to_string(reader.Int(e, "elapsedTicks")) + ", got " + std::to_string(r.elapsedTicks));
				report.Expect(reader.Int(e, "fortressHealth") == r.fortressHealth, id + " fortressHealth");
				report.Expect(reader.Int(e, "friendlyUnitsProduced") == r.friendlyUnitsProduced, id + " friendlyUnitsProduced");
				report.Expect(reader.Int(e, "friendlyAlive") == r.friendlyAlive, id + " friendlyAlive");
				report.Expect(reader.Int(e, "enemiesAlive") == r.enemiesAlive, id + " enemiesAlive");
				report.Expect(reader.Long(e, "traceHash") == static_cast<int64_t>(r.traceHash), id + " traceHash: expected "
					+ std::to_string(reader.Long(e, "traceHash")) + ", got " + std::to_string(r.traceHash));
				std::vector<int64_t> checkpoints;
				for (const JsonValue& c : reader.Arr(e, "checkpoints")) checkpoints.push_back(c.integer);
				std::vector<int64_t> actual(r.checkpoints.begin(), r.checkpoints.end());
				size_t firstMismatch = 0;
				while (firstMismatch < checkpoints.size() && firstMismatch < actual.size() && checkpoints[firstMismatch] == actual[firstMismatch]) ++firstMismatch;
				report.Expect(checkpoints == actual, id + " checkpoints: first difference at checkpoint " + std::to_string(firstMismatch)
					+ " (tick " + std::to_string((firstMismatch + 1) * 30) + ")");
			}
			report.Expect(reader.Ok(), "combat_traces.json shape: " + reader.Error());
		}
	}

	namespace
	{
		bool LoadWorkshopData(const SharedFileReader& read, WorkshopData& data, ParityReport& report)
		{
			std::string gears;
			std::string shop;
			std::string rules;
			std::string error;
			if (!ReadShared(read, "gears/starter_gears.json", gears, report) || !ReadShared(read, "economy/shop.json", shop, report)
				|| !ReadShared(read, "configs/gear_rules.json", rules, report))
				return false;
			if (!LoadGears(gears, data.catalog, error) || !LoadShop(shop, data.shop, error) || !WorkshopRules::Load(rules, data.rules, error))
			{
				report.Expect(false, "workshop data loads: " + error);
				return false;
			}
			return true;
		}

		std::string OfferText(const ShopOffer& offer) { return offer.has_value() ? *offer : "null"; }

		void CheckShopRolls(const SharedFileReader& read, ParityReport& report)
		{
			WorkshopData data;
			JsonValue fixture;
			if (!LoadWorkshopData(read, data, report) || !LoadFixture(read, "test-fixtures/shop_cases.json", fixture, report)) return;
			JsonReader reader;
			const auto& costs = reader.Arr(fixture, "rerollCosts");
			for (size_t k = 0; k < costs.size(); ++k)
				report.Expect(RerollCost(data.shop, static_cast<int>(k)) == costs[k].integer, "reroll cost after " + std::to_string(k) + " rerolls");

			for (const JsonValue& c : reader.Arr(fixture, "cases"))
			{
				const std::string id = reader.Str(c, "id");
				SeededRandom rng(static_cast<uint32_t>(reader.Long(c, "seed")));
				std::unordered_set<std::string> unlocked;
				const JsonValue* unlockedJson = c.Find("unlocked");
				const bool hasUnlocked = unlockedJson != nullptr && unlockedJson->IsArray();
				if (hasUnlocked)
					for (const JsonValue& u : unlockedJson->items) unlocked.insert(u.string);
				std::vector<ShopOffer> locked;
				const JsonValue* lockedJson = c.Find("locked");
				const bool hasLocked = lockedJson != nullptr && lockedJson->IsArray();
				if (hasLocked)
					for (const JsonValue& l : lockedJson->items) locked.push_back(l.type == JsonValue::Type::String ? ShopOffer(l.string) : std::nullopt);
				const bool boardHas = reader.Bool(c, "boardHasGuaranteedCategory");
				int roll = 0;
				for (const JsonValue& expectedRoll : reader.Arr(c, "expectedOffers"))
				{
					std::string expected;
					for (const JsonValue& o : expectedRoll.items) expected += (o.type == JsonValue::Type::String ? o.string : "null") + ",";
					std::string actual;
					for (const ShopOffer& o : RollShop(rng, data.catalog, data.shop, hasUnlocked ? &unlocked : nullptr, hasLocked ? &locked : nullptr, boardHas))
						actual += OfferText(o) + ",";
					report.Expect(actual == expected, id + " roll " + std::to_string(roll) + ": expected [" + expected + "], got [" + actual + "]");
					++roll;
				}
			}

			// The shop never offers a power core and never exceeds the per-offer copy cap.
			SeededRandom rng(777);
			bool coreOffered = false;
			bool capExceeded = false;
			for (int i = 0; i < 500; ++i)
			{
				const auto offers = RollShop(rng, data.catalog, data.shop);
				for (const ShopOffer& offer : offers)
				{
					if (offer == ShopOffer("core.wayfarer")) coreOffered = true;
					if (std::count(offers.begin(), offers.end(), offer) > data.shop.maxCopiesPerOffer) capExceeded = true;
				}
			}
			report.Expect(!coreOffered, "500 rolls never offer a power core");
			report.Expect(!capExceeded, "500 rolls respect the per-offer copy cap");
			report.Expect(reader.Ok(), "shop_cases.json shape: " + reader.Error());
		}

		std::string NetworkStateName(NetworkState state)
		{
			switch (state)
			{
			case NetworkState::Unpowered: return "unpowered";
			case NetworkState::Powered: return "powered";
			case NetworkState::Jammed: return "jammed";
			case NetworkState::Conflicted: return "conflicted";
			}
			return "unknown";
		}

		std::string WorkshopSnapshot(const WorkshopController& w, const std::string& result)
		{
			const GearNetworkResult network = RebuildNetwork(w.Board());
			std::vector<const GearNode*> nodes;
			for (const GearNode& node : w.Board().Nodes()) nodes.push_back(&node);
			std::stable_sort(nodes.begin(), nodes.end(), [](const GearNode* a, const GearNode* b) { return a->y != b->y ? a->y < b->y : a->x < b->x; });
			std::string text = "result=" + result + " scrap=" + std::to_string(w.BattleScrapBalance()) + " offers=[";
			for (size_t i = 0; i < w.Offers().size(); ++i) text += (i > 0 ? "," : "") + OfferText(w.Offers()[i]);
			text += "] hand=" + (w.Hand().has_value() ? *w.Hand() : std::string("null"));
			text += " selected=" + (w.Selected().has_value() ? std::to_string(w.Selected()->first) + "," + std::to_string(w.Selected()->second) : std::string("null"));
			text += " held=[";
			for (size_t i = 0; i < w.Held().size(); ++i) text += std::string(i > 0 ? "," : "") + (w.Held()[i] ? "true" : "false");
			text += "] rerolls=" + std::to_string(w.RerollsTaken()) + " locked=" + (w.IsLocked() ? "true" : "false") + " board=[";
			for (size_t i = 0; i < nodes.size(); ++i)
			{
				const GearNode& n = *nodes[i];
				text += (i > 0 ? ";" : "") + n.id + "|" + n.definitionId + "|t" + std::to_string(n.tier) + "|" + std::to_string(n.x) + "," + std::to_string(n.y)
					+ "|lane" + std::to_string(n.targetLane) + "|" + std::to_string(n.baseIntervalTicks) + "|r" + std::to_string(n.rotationQuarterTurns)
					+ "|" + NetworkStateName(network.Find(n.id)->state);
			}
			return text + "]";
		}

		std::string ExpectedWorkshopStep(const JsonValue& s)
		{
			JsonReader reader;
			std::string text = "result=" + reader.Str(s, "result") + " scrap=" + std::to_string(reader.Int(s, "scrap")) + " offers=[";
			const auto& offers = reader.Arr(s, "offers");
			for (size_t i = 0; i < offers.size(); ++i) text += (i > 0 ? "," : "") + (offers[i].type == JsonValue::Type::String ? offers[i].string : std::string("null"));
			const JsonValue* hand = s.Find("hand");
			text += "] hand=" + (hand != nullptr && hand->type == JsonValue::Type::String ? hand->string : std::string("null"));
			const JsonValue* selected = s.Find("selected");
			text += " selected=" + (selected != nullptr && selected->IsArray() && selected->items.size() == 2
				? std::to_string(selected->items[0].integer) + "," + std::to_string(selected->items[1].integer) : std::string("null"));
			text += " held=[";
			const auto& held = reader.Arr(s, "held");
			for (size_t i = 0; i < held.size(); ++i) text += std::string(i > 0 ? "," : "") + (held[i].boolean ? "true" : "false");
			text += "] rerolls=" + std::to_string(reader.Int(s, "rerollsTaken")) + " locked=" + (reader.Bool(s, "locked") ? "true" : "false") + " board=[";
			const auto& board = reader.Arr(s, "board");
			for (size_t i = 0; i < board.size(); ++i) text += (i > 0 ? ";" : "") + board[i].string;
			return text + "]";
		}

		Cell CellOf(const JsonValue& value) { return { static_cast<int>(value.items[0].integer), static_cast<int>(value.items[1].integer) }; }

		std::string ApplyWorkshopOp(WorkshopController& w, const JsonValue& op)
		{
			JsonReader reader;
			const std::string name = reader.Str(op, "op");
			auto named = [](WorkshopAction action) { return std::string(WorkshopActionName(action)); };
			if (name == "buy") return named(w.Buy(reader.Int(op, "slot")));
			if (name == "buyId")
			{
				const std::string id = reader.Str(op, "id");
				const auto& offers = w.Offers();
				const auto it = std::find(offers.begin(), offers.end(), ShopOffer(id));
				return named(w.Buy(it == offers.end() ? -1 : static_cast<int>(it - offers.begin())));
			}
			if (name == "tap") return named(w.TapCell(reader.Int(op, "x"), reader.Int(op, "y")));
			if (name == "rotate") return named(w.RotateSelectedClockwise());
			if (name == "drop") return named(w.Drop(CellOf(*op.Find("from")), CellOf(*op.Find("to"))));
			if (name == "sell") return named(w.SellSelected());
			if (name == "undo") return named(w.Undo());
			if (name == "cancel") return named(w.CancelHand());
			if (name == "reroll") return named(w.Reroll());
			if (name == "hold") return named(w.ToggleHold(reader.Int(op, "slot")));
			if (name == "lock") { w.Lock(); return "ok"; }
			if (name == "intermission") return named(w.BeginIntermission(reader.Int(op, "wave"), reader.Int(op, "reward")));
			if (name == "preview")
			{
				const JsonValue* from = op.Find("from");
				const PlacementPreview p = w.PreviewAt(reader.Int(op, "x"), reader.Int(op, "y"),
					from != nullptr && from->IsArray() ? std::optional<Cell>(CellOf(*from)) : std::nullopt);
				return std::string("valid=") + (p.valid ? "true" : "false") + ";state=" + (p.state.has_value() ? NetworkStateName(*p.state) : "null")
					+ ";interval=" + std::to_string(p.intervalTicks) + ";lane=" + (p.lane.has_value() ? std::to_string(*p.lane) : "null");
			}
			return "unknown op " + name;
		}

		std::string FixedClock() { return "2026-01-01T00:00:00.000Z"; }

		void CheckWorkshopCases(const SharedFileReader& read, ParityReport& report)
		{
			WorkshopData data;
			JsonValue fixture;
			if (!LoadWorkshopData(read, data, report) || !LoadFixture(read, "test-fixtures/workshop_cases.json", fixture, report)) return;
			JsonReader reader;
			for (const JsonValue& v : reader.Arr(fixture, "mixSeed32"))
			{
				const int64_t seed = reader.Long(v, "seed");
				report.Expect(SeededRandom::MixSeed32(static_cast<uint32_t>(seed)) == static_cast<uint32_t>(reader.Long(v, "mixed")),
					"mixSeed32(" + std::to_string(seed) + ")");
			}

			const auto& cases = reader.Arr(fixture, "cases");
			report.Expect(cases.size() >= 5, "workshop_cases.json has at least five cases");
			for (const JsonValue& c : cases)
			{
				const std::string id = reader.Str(c, "id");
				WorkshopController w;
				std::string error;
				if (!WorkshopController::Create(data, static_cast<uint32_t>(reader.Long(c, "seed")), FixedClock, w, error))
				{
					report.Expect(false, id + ": controller starts: " + error);
					continue;
				}
				const auto& ops = reader.Arr(c, "ops");
				const auto& steps = reader.Arr(c, "steps");
				report.Expect(steps.size() == ops.size() + 1, id + ": one step per op plus the start");
				if (steps.size() != ops.size() + 1) continue;
				std::string actual = WorkshopSnapshot(w, "start");
				std::string expected = ExpectedWorkshopStep(steps[0]);
				report.Expect(actual == expected, id + " start:\n      expected " + expected + "\n      got      " + actual);
				for (size_t i = 0; i < ops.size(); ++i)
				{
					const JsonValue& op = ops[i];
					const JsonValue& step = steps[i + 1];
					std::string result;
					if (reader.Str(op, "op") == "checkpoint")
					{
						// C++ must save exactly what Dart saved, survive a text round trip, then resume from Dart's JSON.
						const JsonValue* dart = step.Find("checkpoint");
						JsonValue mine;
						const std::string written = WriteJson(w.ToJson());
						report.Expect(dart != nullptr && ParseJson(written, mine, error) && JsonEquals(*dart, mine),
							id + " step " + std::to_string(i + 1) + ": checkpoint differs from Dart's: " + written);
						WorkshopController restored;
						if (dart == nullptr || !WorkshopController::Restore(w.Board(), data, *dart, FixedClock, restored, error))
						{
							report.Expect(false, id + " step " + std::to_string(i + 1) + ": restore failed: " + error);
							break;
						}
						w = std::move(restored);
						result = "checkpoint";
					}
					else result = ApplyWorkshopOp(w, op);
					actual = WorkshopSnapshot(w, result);
					expected = ExpectedWorkshopStep(step);
					report.Expect(actual == expected, id + " step " + std::to_string(i + 1) + " (" + WriteJson(op) + "):\n      expected "
						+ expected + "\n      got      " + actual);
					if (actual != expected) break;
				}
			}

			// Behaviour the Unity EditMode tests pinned beyond the fixture.
			std::string error;
			WorkshopController w;
			WorkshopController::Create(data, 3, FixedClock, w, error);
			w.Lock();
			w.BeginIntermission(1, 10);
			w.Lock();
			w.BeginIntermission(1, 10);
			report.Expect(w.BattleScrapBalance() == 22, "a wave reward is paid once per wave number");

			WorkshopController::Create(data, 7, FixedClock, w, error);
			for (int slot = 0; slot < 3; ++slot) w.ToggleHold(slot);
			const int scrap = w.BattleScrapBalance();
			report.Expect(w.Reroll() == WorkshopAction::AllHeld && w.BattleScrapBalance() == scrap && w.RerollsTaken() == 0,
				"holding every offer refuses a reroll without charging");

			bool heldSurvives = true;
			for (uint32_t seed = 1; seed < 40; ++seed)
			{
				WorkshopController::Create(data, seed, FixedClock, w, error);
				const ShopOffer kept = w.Offers()[1];
				w.ToggleHold(1);
				w.Reroll();
				heldSurvives = heldSurvives && w.Offers()[1] == kept;
				w.Lock();
				w.BeginIntermission(1, 5);
				heldSurvives = heldSurvives && w.Offers()[1] == kept && w.Held()[1];
			}
			report.Expect(heldSurvives, "a held offer survives a reroll and the next wave's shop (seeds 1-39)");

			WorkshopController::Create(data, 9, FixedClock, w, error);
			w.ToggleHold(2);
			JsonValue checkpoint = w.ToJson();
			checkpoint.members.erase(std::remove_if(checkpoint.members.begin(), checkpoint.members.end(),
				[](const auto& member) { return member.first == "held"; }), checkpoint.members.end());
			WorkshopController restored;
			report.Expect(WorkshopController::Restore(w.Board(), data, checkpoint, FixedClock, restored, error)
				&& restored.Held() == std::vector<bool>{ false, false, false } && restored.Reroll() == WorkshopAction::Ok,
				"a checkpoint without holds restores with none");
			report.Expect(reader.Ok(), "workshop_cases.json shape: " + reader.Error());
		}

		void CheckRewardTransactions(const SharedFileReader& read, ParityReport& report)
		{
			std::string currencies;
			JsonValue fixture;
			if (!ReadShared(read, "economy/currencies.json", currencies, report)
				|| !LoadFixture(read, "test-fixtures/reward_transaction_cases.json", fixture, report))
				return;
			JsonReader reader;
			std::map<std::string, int64_t> stacks;
			for (const auto& member : reader.Obj(fixture, "boosterMaxStack", "boosterMaxStack").members) stacks[member.first] = member.second.integer;
			AssetRules rules;
			std::string error;
			if (!LoadAssetRules(currencies, stacks, rules, error)) { report.Expect(false, error); return; }

			for (const JsonValue& c : reader.Arr(fixture, "cases"))
			{
				const std::string id = reader.Str(c, "id");
				Wallet wallet(rules);
				int stepIndex = 0;
				for (const JsonValue& s : reader.Arr(c, "steps"))
				{
					const JsonValue& r = reader.Obj(s, "request", "request");
					const JsonValue& e = reader.Obj(s, "expect", "expect");
					TxnRequest request;
					request.idempotencyKey = reader.Str(r, "key");
					request.type = reader.Str(r, "type");
					request.source = reader.Str(r, "source");
					request.verification = reader.Str(r, "verification") == "verified" ? TxnVerification::Verified : TxnVerification::Local;
					for (const JsonValue& d : reader.Arr(r, "deltas")) request.deltas.push_back({ reader.Str(d, "asset"), reader.Long(d, "amount") });
					const TxnResult result = wallet.Apply(request, "2026-11-27T00:00:00.000Z");
					const std::string where = id + " step " + std::to_string(stepIndex++);
					report.Expect(reader.Str(e, "status") == TxnStatusName(result.status), where + " status: expected " + reader.Str(e, "status")
						+ ", got " + std::string(TxnStatusName(result.status)));
					if (e.Has("reason")) report.Expect(reader.Str(e, "reason") == result.reason, where + " reason: expected " + reader.Str(e, "reason") + ", got " + result.reason);
					for (const auto& balance : reader.Obj(e, "balances", "balances").members)
						report.Expect(wallet.Balance(balance.first) == balance.second.integer, where + " balance " + balance.first + ": expected "
							+ std::to_string(balance.second.integer) + ", got " + std::to_string(wallet.Balance(balance.first)));
				}
				// The wallet's saved form must read back to the same state.
				const Wallet reloaded = Wallet::FromJson(wallet.ToJson(), rules);
				report.Expect(JsonEquals(reloaded.ToJson(), wallet.ToJson()), id + ": wallet JSON round trip");
			}
			report.Expect(reader.Ok(), "reward_transaction_cases.json shape: " + reader.Error());
		}

		std::optional<int> OptionalInt(const JsonValue& obj, std::string_view key)
		{
			const JsonValue* value = obj.Find(key);
			return value != nullptr && value->type == JsonValue::Type::Integer ? std::optional<int>(static_cast<int>(value->integer)) : std::nullopt;
		}

		void CheckAdPolicy(const SharedFileReader& read, ParityReport& report)
		{
			std::string policyText;
			JsonValue fixture;
			if (!ReadShared(read, "monetization/ad_policy.json", policyText, report) || !LoadFixture(read, "test-fixtures/ad_policy_cases.json", fixture, report)) return;
			AdPolicy policy;
			std::string error;
			if (!AdPolicy::Load(policyText, policy, error)) { report.Expect(false, error); return; }
			report.Expect(!policy.Enabled(), "ads ship disabled until a real provider and consent flow exist");
			JsonReader reader;
			for (const JsonValue& c : reader.Arr(fixture, "interstitialCases"))
			{
				const JsonValue& s = reader.Obj(c, "state", "state");
				const JsonValue& e = reader.Obj(c, "expect", "expect");
				InterstitialState state;
				state.context = reader.Str(s, "context");
				state.nowSeconds = reader.Int(s, "nowSeconds");
				state.missionsCompleted = reader.Int(s, "missionsCompleted");
				state.missionsSinceLastInterstitial = reader.Int(s, "missionsSinceLastInterstitial");
				state.lastInterstitialSeconds = OptionalInt(s, "lastInterstitialSeconds");
				state.interstitialsThisSession = reader.Int(s, "interstitialsThisSession");
				state.lastRewardedSeconds = OptionalInt(s, "lastRewardedSeconds");
				state.noAds = reader.Bool(s, "noAds");
				state.consentReady = reader.Bool(s, "consentReady");
				const AdDecision d = policy.Interstitial(state);
				const std::string id = reader.Str(c, "id");
				report.Expect(d.allowed == reader.Bool(e, "show") && d.reason == reader.Str(e, "reason"),
					id + ": expected " + reader.Str(e, "reason") + ", got " + d.reason);
			}
			for (const JsonValue& c : reader.Arr(fixture, "rewardedCases"))
			{
				const JsonValue& s = reader.Obj(c, "state", "state");
				const JsonValue& e = reader.Obj(c, "expect", "expect");
				RewardedState state;
				state.usedToday = reader.Int(s, "usedToday");
				state.usedThisMission = reader.Int(s, "usedThisMission");
				state.lastUsedSeconds = OptionalInt(s, "lastUsedSeconds");
				state.nowSeconds = reader.Int(s, "nowSeconds");
				state.consentReady = reader.Bool(s, "consentReady");
				const AdDecision d = policy.Rewarded(reader.Str(c, "placement"), state);
				const std::string id = reader.Str(c, "id");
				report.Expect(d.allowed == reader.Bool(e, "eligible") && d.reason == reader.Str(e, "reason"),
					id + ": expected " + reader.Str(e, "reason") + ", got " + d.reason);
			}
			report.Expect(reader.Ok(), "ad_policy_cases.json shape: " + reader.Error());
		}

		bool SameIntMap(const OrderedIntMap& actual, const JsonValue& expected)
		{
			if (!expected.IsObject() || expected.members.size() != actual.size()) return false;
			for (const auto& entry : actual)
			{
				const JsonValue* value = expected.Find(entry.first);
				if (value == nullptr || value->integer != entry.second) return false;
			}
			return true;
		}

		void CheckSaveMigration(const SharedFileReader& read, ParityReport& report)
		{
			std::string currencies;
			JsonValue fixture;
			if (!ReadShared(read, "economy/currencies.json", currencies, report) || !LoadFixture(read, "test-fixtures/save_migration_cases.json", fixture, report)) return;
			AssetRules rules;
			std::string error;
			if (!LoadAssetRules(currencies, CampaignSave::DefaultBoosterMaxStack(), rules, error)) { report.Expect(false, error); return; }
			JsonReader reader;
			for (const JsonValue& c : reader.Arr(fixture, "cases"))
			{
				const std::string id = reader.Str(c, "id");
				CampaignSave save;
				if (!CampaignSave::FromJson(reader.Obj(c, "save", "save"), rules, save, error)) { report.Expect(false, id + ": load failed: " + error); continue; }
				const JsonValue& e = reader.Obj(c, "expect", "expect");
				report.Expect(save.migratedFromVersion == OptionalInt(e, "migratedFrom"), id + ": migratedFrom");
				report.Expect(save.Scrap() == reader.Long(e, "workshop_scrap"), id + ": workshop_scrap expected " + std::to_string(reader.Long(e, "workshop_scrap"))
					+ ", got " + std::to_string(save.Scrap()));
				report.Expect(SameIntMap(save.Boosters(), reader.Obj(e, "boosters", "boosters")), id + ": boosters");
				report.Expect(SameIntMap(save.bestStars, reader.Obj(e, "bestStars", "bestStars")), id + ": bestStars");
				report.Expect(save.winStreak == reader.Long(e, "winStreak"), id + ": winStreak");
				report.Expect(save.loginStep == reader.Long(e, "loginStep"), id + ": loginStep");

				// Claims replayed right after migration must be refused. The claim flows are not ported yet (task 6.9),
				// so this checks the state that makes flutter/test/progression/save_migration_test.dart refuse them:
				// the claim record and its processed ledger key, or the Supply Log day already claimed.
				for (const JsonValue& claim : reader.Arr(c, "replayClaims"))
				{
					const std::string name = claim.string;
					bool guarded = false;
					if (name.rfind("starChest:", 0) == 0)
					{
						const int64_t stars = std::stoll(name.substr(10));
						guarded = save.claimedStarChests.count(stars) > 0 && save.wallet.HasProcessed("star_chest:" + std::to_string(stars));
					}
					else if (name.rfind("eventTier:", 0) == 0)
					{
						const int64_t points = std::stoll(name.substr(10));
						guarded = save.claimedEventTiers.count(points) > 0 && save.wallet.HasProcessed("scrapstorm:" + save.weekKey + ":" + std::to_string(points));
					}
					else if (name == "supplyLogSameDay")
					{
						// The Dart test claims at 2026-11-23 14:00; every earlier Supply Log step is marked paid.
						guarded = save.lastLoginClaimDay == "2026-11-23";
						for (int64_t step = 0; step < save.loginStep; ++step) guarded = guarded && save.wallet.HasProcessed("supply_log:" + std::to_string(step));
					}
					report.Expect(guarded, id + ": replayed claim " + name + " is refused");
				}

				// Round-trips through the current format without changing anything.
				JsonValue reparsed;
				CampaignSave reloaded;
				const bool roundTrip = ParseJson(WriteJson(save.ToJson()), reparsed, error) && CampaignSave::FromJson(reparsed, rules, reloaded, error);
				report.Expect(roundTrip && !reloaded.migratedFromVersion.has_value() && reloaded.Scrap() == save.Scrap()
					&& reloaded.Boosters() == save.Boosters() && reloaded.bestStars == save.bestStars && JsonEquals(reloaded.ToJson(), save.ToJson()),
					id + ": v6 round trip keeps every value");
			}

			JsonValue future = JsonValue::MakeObject();
			future.Set("saveVersion", JsonValue::Int(CampaignSave::SaveVersion + 1));
			CampaignSave ignored;
			report.Expect(!CampaignSave::FromJson(future, rules, ignored, error), "a save from a newer version is refused, not overwritten");
			report.Expect(reader.Ok(), "save_migration_cases.json shape: " + reader.Error());
		}
	}

	namespace
	{
		JsonValue IdList(const std::vector<ContractDefinition>& contracts)
		{
			JsonValue list = JsonValue::MakeArray();
			for (const ContractDefinition& c : contracts) list.Push(JsonValue::Str(c.id));
			return list;
		}

		JsonValue ProgressSnapshot(const CampaignProgress& p, JsonValue result)
		{
			JsonValue boosters = JsonValue::MakeObject();
			for (const auto& entry : p.Boosters()) boosters.Set(entry.first, JsonValue::Int(entry.second));
			JsonValue snapshot = JsonValue::MakeObject();
			snapshot.Set("result", std::move(result))
				.Set("scrap", JsonValue::Int(p.Scrap()))
				.Set("boosters", std::move(boosters))
				.Set("winStreak", JsonValue::Int(p.Save().winStreak))
				.Set("loginStep", JsonValue::Int(p.Save().loginStep))
				.Set("totalStars", JsonValue::Int(p.TotalStars()))
				.Set("unlockedLevelIndex", JsonValue::Int(p.UnlockedLevelIndex()))
				.Set("eventPoints", JsonValue::Int(p.Save().eventPoints))
				.Set("dayKey", JsonValue::Str(p.Save().dayKey))
				.Set("weekKey", JsonValue::Str(p.Save().weekKey))
				.Set("clockRollbackDetected", JsonValue::Boolean(p.ClockRollbackDetected()));
			return snapshot;
		}

		void CheckProgressionCases(const SharedFileReader& read, ParityReport& report)
		{
			std::string rewardsText;
			std::string routeText;
			std::string currencies;
			JsonValue fixture;
			if (!ReadShared(read, "events/progression_rewards.json", rewardsText, report) || !ReadShared(read, "missions/campaign_route.json", routeText, report)
				|| !ReadShared(read, "economy/currencies.json", currencies, report) || !LoadFixture(read, "test-fixtures/progression_cases.json", fixture, report))
				return;
			ProgressionRules rules;
			AssetRules assetRules;
			std::string error;
			if (!ProgressionRules::Load(rewardsText, routeText, rules, error) || !LoadAssetRules(currencies, rules.BoosterMaxStackMap(), assetRules, error))
			{
				report.Expect(false, "progression rules load: " + error);
				return;
			}
			JsonReader reader;

			std::string expectedLevels;
			for (const JsonValue& id : reader.Arr(fixture, "campaignLevels")) expectedLevels += id.string + ",";
			std::string actualLevels;
			for (const std::string& id : rules.levelIds) actualLevels += id + ",";
			report.Expect(actualLevels == expectedLevels, "campaign_route.json order matches the Dart campaign levels: " + actualLevels);

			const JsonValue& selections = reader.Obj(fixture, "selections", "selections");
			for (const JsonValue& s : reader.Arr(selections, "contracts"))
			{
				const int unlocked = reader.Int(s, "unlockedLevelIndex");
				const std::string key = reader.Str(s, "periodKey");
				const std::string where = "contracts for level " + std::to_string(unlocked) + " on " + key;
				report.Expect(JsonEquals(IdList(rules.DailyFor(unlocked, key)), *s.Find("daily")), where + " (daily)");
				report.Expect(JsonEquals(IdList(rules.WeeklyFor(unlocked, key)), *s.Find("weekly")), where + " (weekly)");
			}
			for (const JsonValue& s : reader.Arr(selections, "weeklyRules"))
			{
				const WeeklyRuleSetDefinition* rule = rules.WeeklyRuleFor(reader.Str(s, "weekKey"));
				const JsonValue actual = rule != nullptr ? JsonValue::Str(rule->id) : JsonValue::Null();
				report.Expect(JsonEquals(actual, *s.Find("rule")), "weekly rule for '" + reader.Str(s, "weekKey") + "'");
			}

			for (const JsonValue& c : reader.Arr(fixture, "cases"))
			{
				const std::string id = reader.Str(c, "id");
				CampaignProgress p = CampaignProgress::Fresh(rules, assetRules);
				const auto& ops = reader.Arr(c, "ops");
				const auto& steps = reader.Arr(c, "steps");
				report.Expect(ops.size() == steps.size(), id + ": one step per op");
				if (ops.size() != steps.size()) continue;
				bool ok = true;
				for (size_t i = 0; i < ops.size() && ok; ++i)
				{
					const JsonValue& op = ops[i];
					const std::string name = reader.Str(op, "op");
					int64_t at = 0;
					if (const JsonValue* atJson = op.Find("at"))
						if (!progression_time::ParseIso(atJson->string, at)) report.Expect(false, id + ": bad time " + atJson->string);
					auto optInt = [&](std::string_view key) { const JsonValue* v = op.Find(key); return v != nullptr ? v->integer : int64_t{ 0 }; };
					JsonValue result;
					if (name == "claimLogin") result = JsonValue::Boolean(p.ClaimLogin(at));
					else if (name == "canClaimLogin") result = JsonValue::Boolean(p.CanClaimLogin(at));
					else if (name == "claimStarChest") result = JsonValue::Boolean(p.ClaimStarChest(optInt("stars"), at));
					else if (name == "victory")
					{
						const JsonValue* vanguard = op.Find("vanguard");
						result = JsonValue::Boolean(p.RecordVictory(reader.Str(op, "level"), optInt("stars"), at, optInt("powered"), vanguard != nullptr && vanguard->boolean, optInt("merges")));
					}
					else if (name == "defeat") p.RecordDefeat();
					else if (name == "abandon") p.RecordAbandon();
					else if (name == "setup") p.RecordSetup(optInt("powered"), at);
					else if (name == "laneCommand") p.RecordLaneCommand(at);
					else if (name == "claimEventTier") result = JsonValue::Boolean(p.ClaimEventTier(optInt("points"), at));
					else if (name == "claimWeeklyChest") result = JsonValue::Boolean(p.ClaimWeeklyCompletionChest(at));
					else if (name == "consumeBooster")
					{
						const JsonValue* attempt = op.Find("attempt");
						result = JsonValue::Boolean(p.ConsumeBooster(reader.Str(op, "id"), attempt != nullptr ? std::optional<std::string>(attempt->string) : std::nullopt, at));
					}
					else if (name == "daily") result = IdList(p.DailyContracts(at));
					else if (name == "weekly") result = IdList(p.WeeklyContracts(at));
					else if (name == "weeklyRule")
					{
						const WeeklyRuleSetDefinition* rule = p.WeeklyRule(at);
						result = rule != nullptr ? JsonValue::Str(rule->id) : JsonValue::Null();
					}
					else if (name == "refresh") p.RefreshPeriods(at);
					else if (name == "save")
					{
						// C++ must save what Dart saved, then continue from Dart's JSON.
						const JsonValue* dart = steps[i].Find("save");
						JsonValue mine;
						const std::string written = WriteJson(p.Save().ToJson());
						report.Expect(dart != nullptr && ParseJson(written, mine, error) && JsonEquals(*dart, mine),
							id + " step " + std::to_string(i) + ": save differs from Dart's: " + written);
						CampaignSave loaded;
						if (dart == nullptr || !CampaignSave::FromJson(*dart, assetRules, loaded, error)) { report.Expect(false, id + ": load failed: " + error); break; }
						p = CampaignProgress(rules, std::move(loaded));
						result = JsonValue::Str("saved");
					}
					else report.Expect(false, id + ": unknown op " + name);

					JsonValue expected = steps[i];
					expected.members.erase(std::remove_if(expected.members.begin(), expected.members.end(), [](const auto& m) { return m.first == "save"; }), expected.members.end());
					const JsonValue actual = ProgressSnapshot(p, std::move(result));
					ok = JsonEquals(actual, expected);
					report.Expect(ok, id + " step " + std::to_string(i) + " (" + WriteJson(op) + "):\n      expected " + WriteJson(expected) + "\n      got      " + WriteJson(actual));
				}
				if (ok)
				{
					const JsonValue* expectedFinal = c.Find("final");
					report.Expect(expectedFinal != nullptr && JsonEquals(p.Save().ToJson(), *expectedFinal),
						id + ": final save differs from Dart's: " + WriteJson(p.Save().ToJson()));
				}
			}

			// The clock offset moves day boundaries: 23:30 UTC is already the next day at UTC+05:30.
			CampaignProgress local = CampaignProgress::Fresh(rules, assetRules, 330);
			int64_t lateMonday = 0;
			progression_time::ParseIso("2026-11-23T23:30:00.000Z", lateMonday);
			local.RefreshPeriods(lateMonday);
			report.Expect(local.Save().dayKey == "2026-11-24" && local.Save().weekKey == "2026-11-23", "a UTC offset shifts the day key: " + local.Save().dayKey);
			report.Expect(progression_time::FormatIso(lateMonday) == "2026-11-23T23:30:00.000Z", "ISO time round trip");
			report.Expect(reader.Ok(), "progression_cases.json shape: " + reader.Error());
		}
	}

	namespace
	{
		/// projection_cases.json, generated by flutter/tool/projection_cases.dart: every value must match exactly.
		void CheckProjectionCases(const SharedFileReader& read, ParityReport& report)
		{
			std::string projectionText;
			JsonValue fixture;
			if (!ReadShared(read, "art/projection.json", projectionText, report) || !LoadFixture(read, "test-fixtures/projection_cases.json", fixture, report))
				return;
			LaneProjection projection;
			std::string error;
			if (!LaneProjection::Load(projectionText, projection, error))
			{
				report.Expect(false, "projection.json load: " + error);
				return;
			}
			JsonReader reader;
			for (const JsonValue& point : reader.Arr(fixture, "points"))
			{
				const int lane = reader.Int(point, "lane");
				const int64_t position = reader.Long(point, "positionMm");
				const int64_t world = reader.Long(point, "worldLengthMm");
				const int elevation = reader.Int(point, "elevation");
				const std::string where = "point lane " + std::to_string(lane) + " at " + std::to_string(position) + "/" + std::to_string(world)
					+ " elevation " + std::to_string(elevation);
				const JsonValue* expected = point.Find("expected");
				const std::optional<ProjectedPoint> actual = projection.Project(lane, position, world, elevation);
				if (expected == nullptr || expected->IsNull())
				{
					report.Expect(!actual.has_value(), where + " is rejected");
					continue;
				}
				if (!actual)
				{
					report.Expect(false, where + " projects");
					continue;
				}
				const bool same = actual->x == reader.Int(*expected, "x") && actual->y == reader.Int(*expected, "y")
					&& actual->groundY == reader.Int(*expected, "groundY") && actual->scale == reader.Int(*expected, "scale")
					&& actual->shadowX == reader.Int(*expected, "shadowX") && actual->shadowY == reader.Int(*expected, "shadowY");
				report.Expect(same, where + " matches: x " + std::to_string(actual->x) + " y " + std::to_string(actual->y) + " shadow "
					+ std::to_string(actual->shadowX) + "," + std::to_string(actual->shadowY));
			}
			for (const JsonValue& size : reader.Arr(fixture, "sizes"))
			{
				const int lane = reader.Int(size, "lane");
				const int64_t value = reader.Long(size, "size");
				const int64_t actual = projection.Scaled(lane, value);
				report.Expect(actual == reader.Long(size, "expected"), "size " + std::to_string(value) + " in lane " + std::to_string(lane) + " scales to " + std::to_string(actual));
			}

			const JsonValue& scene = reader.Obj(fixture, "scene", "projection_cases scene");
			std::vector<std::pair<int64_t, std::string>> keyed;
			for (const JsonValue& item : reader.Arr(scene, "items"))
			{
				RenderRole role;
				const std::string roleName = reader.Str(item, "role");
				if (!ParseRenderRole(roleName, role))
				{
					report.Expect(false, "scene role " + roleName + " is known");
					continue;
				}
				const int lane = reader.Int(item, "lane");
				const int64_t entityId = reader.Long(item, "entityId");
				const std::optional<ProjectedPoint> point = projection.Project(lane, reader.Long(item, "positionMm"), 10000);
				const std::optional<int64_t> key = point ? projection.SortKey(lane, point->groundY, role, entityId) : std::nullopt;
				const std::string label = roleName + ":" + std::to_string(entityId);
				report.Expect(key.has_value() && *key == reader.Long(item, "sortKey"), "sort key of " + label);
				if (key) keyed.emplace_back(*key, label);
			}
			std::sort(keyed.begin(), keyed.end());
			std::string actualOrder;
			for (const auto& entry : keyed) actualOrder += entry.second + ",";
			std::string expectedOrder;
			for (const JsonValue& label : reader.Arr(scene, "order")) expectedOrder += label.string + ",";
			report.Expect(actualOrder == expectedOrder, "scene draws back to front as " + expectedOrder + " (got " + actualOrder + ")");

			for (const JsonValue& input : reader.Arr(fixture, "invalidSortKeys"))
			{
				RenderRole role = RenderRole::Body;
				ParseRenderRole(reader.Str(input, "role"), role);
				const std::optional<int64_t> key = projection.SortKey(reader.Int(input, "lane"), reader.Int(input, "groundY"), role, reader.Long(input, "entityId"));
				report.Expect(!key.has_value(), "invalid sort key input lane " + std::to_string(reader.Int(input, "lane")) + " entity "
					+ std::to_string(reader.Long(input, "entityId")) + " is rejected");
			}
			report.Expect(reader.Ok(), "projection_cases.json reads: " + reader.Error());
		}
	}

	namespace
	{
		/// ui_tokens.json loads with every color the HUD reads; the color parser rejects malformed values.
		/// The save slot rules of flutter/lib/progression/campaign_store.dart: highest valid sequence wins, a corrupt
		/// slot falls back to the other, a newer save version blocks persistence, and the envelope round-trips.
		void CheckCampaignStore(const SharedFileReader& read, ParityReport& report)
		{
			std::string currencies;
			JsonValue fixture;
			if (!ReadShared(read, "economy/currencies.json", currencies, report) || !LoadFixture(read, "test-fixtures/save_migration_cases.json", fixture, report)) return;
			AssetRules rules;
			std::string error;
			if (!LoadAssetRules(currencies, CampaignSave::DefaultBoosterMaxStack(), rules, error)) { report.Expect(false, error); return; }
			JsonReader reader;
			const std::vector<JsonValue>& cases = reader.Arr(fixture, "cases");
			CampaignSave sample;
			if (cases.empty() || !CampaignSave::FromJson(reader.Obj(cases.back(), "save", "save"), rules, sample, error)) { report.Expect(false, "sample save loads: " + error); return; }
			const JsonValue sampleJson = sample.ToJson();
			using Slot = std::optional<std::string>;

			const CampaignSlotLoad none = CampaignStore::Load(Slot(), Slot(), rules);
			report.Expect(!none.save && none.source == SaveLoadSource::Fresh && !none.persistenceBlocked, "no slots: fresh");

			const CampaignSlotLoad primary = CampaignStore::Load(CampaignStore::Encode(3, sample), Slot(), rules);
			report.Expect(primary.save && primary.source == SaveLoadSource::Primary && primary.sequence == 3, "primary only: primary, sequence 3");
			report.Expect(primary.save && JsonEquals(primary.save->ToJson(), sampleJson), "the envelope round-trips the save");

			const CampaignSlotLoad newer = CampaignStore::Load(CampaignStore::Encode(3, sample), CampaignStore::Encode(4, sample), rules);
			report.Expect(newer.source == SaveLoadSource::Backup && newer.sequence == 4, "a backup with a higher sequence wins");

			const CampaignSlotLoad tie = CampaignStore::Load(CampaignStore::Encode(5, sample), CampaignStore::Encode(5, sample), rules);
			report.Expect(tie.source == SaveLoadSource::Primary, "equal sequences: primary wins");

			const CampaignSlotLoad corrupt = CampaignStore::Load(std::string("{\"sequence\": 9, \"save\": "), CampaignStore::Encode(2, sample), rules);
			report.Expect(corrupt.source == SaveLoadSource::Backup && corrupt.corruptSlots == std::vector<std::string>{ "primary" } && !corrupt.persistenceBlocked,
				"a corrupt primary falls back to the backup and is reported");

			JsonValue future = JsonValue::MakeObject();
			future.Set("sequence", JsonValue::Int(7));
			JsonValue futureSave = sampleJson;
			for (auto& [key, value] : futureSave.members)
				if (key == "saveVersion") value = JsonValue::Int(CampaignSave::SaveVersion + 1);
			future.Set("save", futureSave);
			const CampaignSlotLoad blocked = CampaignStore::Load(WriteJson(future), CampaignStore::Encode(1, sample), rules);
			report.Expect(blocked.persistenceBlocked && blocked.corruptSlots.empty(), "a newer save version blocks persistence and is not called corrupt");
			report.Expect(blocked.source == SaveLoadSource::Backup && blocked.sequence == 1, "the readable older slot still loads while blocked");
		}

		/// mission_checkpoint_cases.json (decoded the same way by flutter/test/features/mission_checkpoint_test.dart) and
		/// the Dart BattleSession.restoreCheckpoint rules.
		void CheckMissionCheckpoint(const SharedFileReader& read, ParityReport& report)
		{
			JsonValue fixture;
			std::string missionText;
			std::string enemiesText;
			if (!LoadFixture(read, "test-fixtures/mission_checkpoint_cases.json", fixture, report) || !ReadShared(read, "waves/mission_001.json", missionText, report)
				|| !ReadShared(read, "enemies/enemies.json", enemiesText, report))
				return;
			JsonReader reader;
			for (const JsonValue& c : reader.Arr(fixture, "cases"))
			{
				const std::string id = reader.Str(c, "id");
				const JsonValue* inputText = c.Find("inputText");
				const JsonValue* input = c.Find("input");
				const std::string text = inputText != nullptr ? inputText->string : input != nullptr ? WriteJson(*input) : std::string();
				MissionCheckpoint decoded;
				const bool ok = MissionCheckpoint::TryDecode(text, decoded);
				const JsonValue* expected = c.Find("expect");
				if (expected == nullptr || expected->IsNull())
				{
					report.Expect(!ok, id + ": decode is refused");
					continue;
				}
				report.Expect(ok, id + ": decodes");
				JsonValue reencoded;
				std::string error;
				report.Expect(ok && ParseJson(decoded.Encode(), reencoded, error) && JsonEquals(reencoded, *expected), id + ": re-encodes as expected");
			}
			for (const JsonValue& c : reader.Arr(fixture, "openingSoldierLanes"))
			{
				std::vector<int> expected;
				for (const JsonValue& lane : reader.Arr(c, "lanes")) expected.push_back(static_cast<int>(lane.integer));
				const int streak = reader.Int(c, "streak");
				const bool vanguard = reader.Bool(c, "vanguard");
				report.Expect(OpeningSoldierLanes(streak, vanguard) == expected,
					"opening soldier lanes for streak " + std::to_string(streak) + (vanguard ? " with Vanguard" : ""));
			}
			const JsonValue& stats = reader.Obj(fixture, "openingSoldier", "mission_checkpoint_cases.json");
			const Combatant soldier = OpeningSoldier(2, 1);
			report.Expect(soldier.id == reader.Int(stats, "firstId") + 2 && soldier.faction == CombatFaction::Friendly && soldier.lane == 1 && soldier.positionMm == 0
				&& soldier.health == reader.Int(stats, "health") && soldier.maxHealth == soldier.health && soldier.armor == reader.Int(stats, "armor")
				&& soldier.damage == reader.Int(stats, "damage") && soldier.attackRangeMm == reader.Int(stats, "attackRangeMm")
				&& soldier.movementMmPerTick == reader.Int(stats, "movementMmPerTick") && soldier.attackIntervalTicks == reader.Int(stats, "attackIntervalTicks"),
				"opening soldier stats and IDs match the fixture");
			report.Expect(reader.Ok(), "mission_checkpoint_cases.json shape: " + reader.Error());

			MissionDefinition mission;
			std::vector<EnemyDefinition> enemies;
			std::string error;
			if (!LoadMission(missionText, mission, error) || !LoadEnemies(enemiesText, enemies, error) || mission.waves.empty()) { report.Expect(false, "mission_001 loads: " + error); return; }
			WaveDefinition wave;
			BuildWave(mission.waves[0], enemies, wave, error);
			auto Fresh = [&]()
			{
				GearBoard board = PressBoard({ 0, 2 });
				GearNetworkResult network = RebuildNetwork(board);
				return BattleSession(std::move(board), std::move(network), { wave, wave, wave });
			};

			BattleSession atIntermission = Fresh();
			const int heroMax = atIntermission.Combat().Find(atIntermission.HeroId())->maxHealth;
			report.Expect(atIntermission.RestoreCheckpoint(1, true, 82, 2, heroMax / 2, 500, 9), "an intermission checkpoint restores");
			const Combatant* hero = atIntermission.Combat().Find(atIntermission.HeroId());
			report.Expect(atIntermission.Phase() == BattlePhase::Intermission && atIntermission.WaveIndex() == 1 && atIntermission.Combat().FortressHealth() == 82
				&& hero->lane == 2 && hero->health == heroMax / 2 && atIntermission.HeroSp() == atIntermission.Special().spMax && atIntermission.ScrapReward() == 9,
				"restored values: intermission after wave 2, fortress 82, hero lane 2, SP clamped to the maximum, scrap 9");
			report.Expect(atIntermission.Start() && atIntermission.Phase() == BattlePhase::Combat && atIntermission.WaveIndex() == 2,
				"starting from a restored intermission fights the next wave");

			BattleSession midWave = Fresh();
			report.Expect(midWave.RestoreCheckpoint(2, false, 50, 0, 0, 10, 4) && midWave.Phase() == BattlePhase::Preparation && midWave.WaveIndex() == 2,
				"a mid-wave checkpoint returns to preparation for that wave");
			report.Expect(midWave.Combat().Find(midWave.HeroId())->state == CombatState::Dead && midWave.HeroRecoveryRemaining() == HeroRecovery::Rivet().ticks,
				"a checkpoint with the hero down keeps the hero down and restarts the recovery timer");
			report.Expect(midWave.Start() && midWave.WaveIndex() == 2, "the restored wave restarts");

			BattleSession refused = Fresh();
			report.Expect(!refused.RestoreCheckpoint(2, true, 50, 0, 1, 0, 0), "an intermission after the final wave is refused");
			report.Expect(!refused.RestoreCheckpoint(3, false, 50, 0, 1, 0, 0), "a wave index past the mission is refused");
			report.Expect(!refused.RestoreCheckpoint(0, false, 0, 0, 1, 0, 0), "a fortress at 0 is refused");
			report.Expect(!refused.RestoreCheckpoint(0, false, 50, 3, 1, 0, 0), "a hero lane outside 0-2 is refused");
			report.Expect(!refused.RestoreCheckpoint(0, false, 50, 0, heroMax + 1, 0, 0), "hero health above the maximum is refused");
			refused.Start();
			report.Expect(!refused.RestoreCheckpoint(0, false, 50, 0, 1, 0, 0), "a started session refuses a checkpoint");
		}

		const char* PhaseName(BattlePhase phase) { return mission_flow::PhaseName(phase); }

		/// Whole missions from mission_replay_cases.json (GB-088): the same seed, data and commands as Dart, through the
		/// mission_flow steps the Unreal client calls (FGearboundBattleState::StartWave and HandlePhaseChanges): hand the
		/// workshop board over, opening soldiers before wave 1, start; at an intermission pay the wave reward once.
		void CheckMissionReplay(const SharedFileReader& read, ParityReport& report)
		{
			WorkshopData data;
			JsonValue fixture;
			std::string rulesText, enemiesText, routeText, error;
			if (!LoadWorkshopData(read, data, report) || !LoadFixture(read, "test-fixtures/mission_replay_cases.json", fixture, report)
				|| !ReadShared(read, "configs/gear_rules.json", rulesText, report) || !ReadShared(read, "enemies/enemies.json", enemiesText, report)
				|| !ReadShared(read, "missions/campaign_route.json", routeText, report))
				return;
			CombatRules combatRules;
			std::vector<EnemyDefinition> enemies;
			JsonValue route;
			if (!LoadCombatRules(rulesText, combatRules, error) || !LoadEnemies(enemiesText, enemies, error) || !ParseJson(routeText, route, error))
			{
				report.Expect(false, "mission replay data loads: " + error);
				return;
			}
			JsonReader reader;
			auto WavesFor = [&](const std::string& nodeId, std::vector<WaveDefinition>& out) -> bool
			{
				for (const JsonValue& node : reader.Arr(route, "nodes"))
				{
					if (reader.Str(node, "id") != nodeId) continue;
					std::string missionText;
					MissionDefinition mission;
					if (!ReadShared(read, reader.Str(node, "mission"), missionText, report) || !LoadMission(missionText, mission, error)) return false;
					for (const JsonValue& waveId : reader.Arr(node, "waveIds"))
					{
						const AuthoredWave* authored = mission.FindWave(waveId.string);
						WaveDefinition wave;
						if (authored == nullptr || !BuildWave(*authored, enemies, wave, error)) return false;
						wave.id = RouteWaveId(nodeId, static_cast<int>(out.size()));
						out.push_back(std::move(wave));
					}
					return !out.empty();
				}
				return false;
			};
			auto ReplayCell = [&](const JsonValue& op, std::string_view key) -> Cell
			{
				const auto& xy = reader.Arr(op, key);
				if (xy.size() != 2) return { -1, -1 };
				return { static_cast<int>(xy[0].integer), static_cast<int>(xy[1].integer) };
			};

			const auto& cases = reader.Arr(fixture, "cases");
			report.Expect(cases.size() >= 4, "mission_replay_cases.json has at least four cases");
			for (const JsonValue& c : cases)
			{
				const std::string id = reader.Str(c, "id");
				std::vector<WaveDefinition> waves;
				if (!WavesFor(reader.Str(c, "node"), waves)) { report.Expect(false, id + ": route waves load: " + error); continue; }
				std::vector<std::string> waveIds;
				for (const JsonValue& v : reader.Arr(c, "waveIds")) waveIds.push_back(v.string);
				report.Expect(waveIds.size() == waves.size() && std::equal(waveIds.begin(), waveIds.end(), waves.begin(), [](const std::string& a, const WaveDefinition& w) { return a == w.id; }),
					id + ": route wave IDs match Dart");
				WorkshopController w;
				if (!WorkshopController::Create(data, static_cast<uint32_t>(reader.Long(c, "seed")), FixedClock, w, error)) { report.Expect(false, id + ": workshop starts: " + error); continue; }
				BattleSessionOptions options;
				options.combat = CombatSimulation(100, 10000, combatRules);
				BattleSession session(w.Board(), RebuildNetwork(w.Board()), waves, std::move(options));
				const int tickCap = 30 * 600 * static_cast<int>(waves.size());
				int intermissionsHandled = 0;
				bool ok = true;
				int opIndex = 0;
				for (const JsonValue& op : reader.Arr(c, "ops"))
				{
					const std::string name = reader.Str(op, "op");
					const std::string where = id + " op " + std::to_string(opIndex++) + " (" + name + ")";
					if (name != "wave")
					{
						WorkshopAction result = WorkshopAction::Ok;
						if (name == "buy") result = w.Buy(reader.Int(op, "slot"));
						else if (name == "tap") result = w.TapCell(reader.Int(op, "x"), reader.Int(op, "y"));
						else if (name == "drop") result = w.Drop(ReplayCell(op, "from"), ReplayCell(op, "to"));
						else if (name == "reroll") result = w.Reroll();
						else if (name == "cancel") result = w.CancelHand();
						else { report.Expect(false, where + ": unknown op"); ok = false; break; }
						const std::string expected = reader.Str(op, "result");
						if (std::string(WorkshopActionName(result)) != expected)
						{
							report.Expect(false, where + ": result " + std::string(WorkshopActionName(result)) + ", Dart " + expected);
							ok = false;
							break;
						}
						continue;
					}
					std::vector<int> opening;
					for (const JsonValue& lane : reader.Arr(op, "opening")) opening.push_back(static_cast<int>(lane.integer));
					if (!mission_flow::HandOverBoard(w, session)) { report.Expect(false, where + ": the board hand-over is refused"); ok = false; break; }
					if (mission_flow::DeployOpeningSoldiers(session, opening).size() != opening.size()) { report.Expect(false, where + ": opening soldiers refused"); ok = false; break; }
					const bool started = session.Start();
					if (started != reader.Bool(op, "started")) { report.Expect(false, where + ": start result differs"); ok = false; break; }
					const auto& commands = reader.Arr(op, "commands");
					size_t next = 0;
					while (session.Phase() == BattlePhase::Combat && session.ElapsedTicks() < tickCap)
					{
						for (; next < commands.size() && commands[next].Find("tick")->integer == session.ElapsedTicks(); ++next)
						{
							const JsonValue& command = commands[next];
							const bool applied = command.Find("special") != nullptr ? session.UseHeroSpecial() : session.MoveHeroToLane(reader.Int(command, "lane"));
							if (!applied) { report.Expect(false, where + ": command at tick " + std::to_string(session.ElapsedTicks()) + " refused"); ok = false; }
						}
						session.Tick();
					}
					if (next != commands.size()) { report.Expect(false, where + ": " + std::to_string(commands.size() - next) + " commands never reached their tick"); ok = false; }
					mission_flow::BeginIntermission(w, session, intermissionsHandled);
					const JsonValue state = mission_flow::WaveEndState(session, w);
					const JsonValue* expected = op.Find("expect");
					if (expected == nullptr || !JsonEquals(state, *expected))
					{
						report.Expect(false, where + ":\n      expected " + (expected ? WriteJson(*expected) : std::string("nothing")) + "\n      got      " + WriteJson(state));
						ok = false;
						break;
					}
				}
				if (!ok) continue;
				const JsonValue& result = reader.Obj(c, "result", "mission_replay_cases.json");
				const int stars = mission_flow::Stars(session.Phase(), session.Combat().FortressHealth());
				const std::vector<std::string> board = mission_flow::BoardRows(w.Board());
				std::vector<std::string> expectedBoard;
				for (const JsonValue& v : reader.Arr(result, "board")) expectedBoard.push_back(v.string);
				report.Expect(reader.Str(result, "phase") == PhaseName(session.Phase()) && reader.Int(result, "stars") == stars && reader.Int(result, "merges") == w.MergesThisMission()
					&& board == expectedBoard,
					id + ": " + PhaseName(session.Phase()) + ", " + std::to_string(stars) + " stars, " + std::to_string(w.MergesThisMission()) + " merges and the final board match Dart");
			}
			report.Expect(reader.Ok(), "mission_replay_cases.json shape: " + reader.Error());

			// The mission_flow rules themselves.
			report.Expect(mission_flow::Stars(BattlePhase::Victory, 75) == 3 && mission_flow::Stars(BattlePhase::Victory, 74) == 2 && mission_flow::Stars(BattlePhase::Victory, 40) == 2
				&& mission_flow::Stars(BattlePhase::Victory, 39) == 1 && mission_flow::Stars(BattlePhase::Defeat, 100) == 0, "stars: 75+ three, 40+ two, else one; none for a defeat");
			std::vector<WaveDefinition> waves;
			WorkshopController w;
			if (!WavesFor("copperwash-01", waves) || !WorkshopController::Create(data, 7, FixedClock, w, error)) { report.Expect(false, "mission_flow setup: " + error); return; }
			BattleSessionOptions options;
			options.combat = CombatSimulation(100, 10000, combatRules);
			BattleSession session(w.Board(), RebuildNetwork(w.Board()), waves, std::move(options));
			int handled = 0;
			report.Expect(!mission_flow::BeginIntermission(w, session, handled) && handled == 0, "no intermission is paid in preparation");
			report.Expect(mission_flow::HandOverBoard(w, session) && w.IsLocked() && mission_flow::DeployOpeningSoldiers(session, { 1, 0 }).size() == 2, "wave 1: board handed over, workshop locked, two soldiers deployed");
			report.Expect(session.Start() && mission_flow::DeployOpeningSoldiers(session, { 2 }).empty() && !mission_flow::HandOverBoard(w, session),
				"in combat no soldier is deployed and the board is not handed over");
			while (session.Phase() == BattlePhase::Combat && session.ElapsedTicks() < 30 * 600) session.Tick();
			if (session.Phase() == BattlePhase::Intermission)
			{
				const int before = w.BattleScrapBalance();
				report.Expect(mission_flow::BeginIntermission(w, session, handled) && handled == 1 && !w.IsLocked() && w.BattleScrapBalance() == before + session.LastWaveReward(),
					"the first intermission pays the wave reward and reopens the workshop");
				report.Expect(!mission_flow::BeginIntermission(w, session, handled) && w.BattleScrapBalance() == before + session.LastWaveReward(), "it is paid once");
			}
			else
			{
				const int before = w.BattleScrapBalance();
				report.Expect(session.Phase() == BattlePhase::Defeat && !mission_flow::BeginIntermission(w, session, handled) && handled == 0 && w.IsLocked()
					&& w.BattleScrapBalance() == before, "a lost wave pays nothing and the workshop stays locked (paid intermissions are covered by the replay cases)");
			}
		}

		void CheckUiTokens(const SharedFileReader& read, ParityReport& report)
		{
			std::string text;
			if (!ReadShared(read, "art/ui_tokens.json", text, report)) return;
			UiTokens tokens;
			std::string error;
			report.Expect(UiTokens::Load(text, tokens, error), "ui_tokens.json loads: " + error);
			for (const std::string& name : UiTokens::RequiredColors()) report.Expect(tokens.HasColor(name), "ui_tokens.json has " + name);
			const UiColor primary = tokens.Color("hud.textPrimary");
			report.Expect(primary.r == 0xFF && primary.g == 0xE8 && primary.b == 0xC8 && primary.a == 0xFF, "hud.textPrimary reads #FFE8C8 as opaque");
			const UiColor shadow = tokens.Color("hud.textShadow");
			report.Expect(shadow.r == 0 && shadow.a == 0x99, "hud.textShadow keeps its alpha byte");
			const UiColor unknown = tokens.Color("hud.noSuchToken");
			report.Expect(unknown.r == 255 && unknown.g == 0 && unknown.b == 255, "an unknown token shows magenta");
			report.Expect(tokens.TypeSize("title") > tokens.TypeSize("minimum") && tokens.minTargetDp >= 48, "type scale and touch target hold");
			UiColor parsed;
			for (const char* bad : { "#12345", "#ffe8c8", "FFE8C8", "#FFE8C8A", "#GGGGGG", "" })
				report.Expect(!ParseUiColor(bad, parsed), std::string("color '") + bad + "' is rejected");
			report.Expect(ParseUiColor("#0A0B0C0D", parsed) && parsed.r == 10 && parsed.g == 11 && parsed.b == 12 && parsed.a == 13, "#0A0B0C0D parses");
		}
	}

	const std::vector<ParityCheck>& AllParityChecks()
	{
		static const std::vector<ParityCheck> checks = {
			{ "RandomVectors", &CheckRandomVectors },
			{ "JsonStrictness", &CheckJsonStrictness },
			{ "GearNetworkRules", &CheckGearNetworkRules },
			{ "WaveSchedules", &CheckWaveSchedules },
			{ "SharedWaveOne", &CheckSharedWaveOne },
			{ "CombatTraces", &CheckCombatTraces },
			{ "ShopRolls", &CheckShopRolls },
			{ "WorkshopCases", &CheckWorkshopCases },
			{ "RewardTransactions", &CheckRewardTransactions },
			{ "AdPolicy", &CheckAdPolicy },
			{ "SaveMigration", &CheckSaveMigration },
			{ "ProgressionCases", &CheckProgressionCases },
			{ "ProjectionCases", &CheckProjectionCases },
			{ "UiTokens", &CheckUiTokens },
			{ "CampaignStore", &CheckCampaignStore },
			{ "MissionCheckpoint", &CheckMissionCheckpoint },
			{ "MissionReplay", &CheckMissionReplay },
		};
		return checks;
	}
}

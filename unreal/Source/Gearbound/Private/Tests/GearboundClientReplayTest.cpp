// Gearbound.Client.MissionReplay (GB-088): plays shared/test-fixtures/mission_replay_cases.json through the Unreal
// client class itself, FGearboundBattleState, instead of the core alone. The workshop commands go through the
// methods the HUD calls, waves start with StartWave (Vanguard spent through the ledger, opening soldiers from the
// win streak), combat runs through Advance one 30 Hz tick at a time, and the hero commands use CommandHeroLane and
// CommandSpecial at the fixture's ticks. Every wave end and the result must match what Flutter recorded.
//
// The campaign runs in memory (bInMemoryOnly): no save slot or checkpoint is read or written. Each case's win
// streak and Vanguard Drop are set in its save so the client derives the fixture's opening soldiers itself, and
// the week's rule is one that allows Vanguard (weekly rules never change combat).
// Run headless: UnrealEditor-Cmd Gearbound.uproject -ExecCmds="Automation RunTests Gearbound.Client; Quit" -unattended -nullrhi
#include "GearboundBattleState.h"

#include "GearboundCore/MissionFlow.h"
#include "GearboundCore/Progression.h"
#include "GearboundCore/SharedJson.h"
#include "GearboundCore/Wallet.h"

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace gearbound::core;

namespace
{
	int64 TestNowUtcMs() { return (FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond; }

	FString Utf8(const std::string& Text) { return UTF8_TO_TCHAR(Text.c_str()); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearboundClientMissionReplayTest, "Gearbound.Client.MissionReplay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGearboundClientMissionReplayTest::RunTest(const FString& Parameters)
{
	const FString FixturePath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(), TEXT(".."), TEXT("shared"), TEXT("test-fixtures"), TEXT("mission_replay_cases.json")));
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FixturePath))
	{
		AddError(FString::Printf(TEXT("Cannot read %s"), *FixturePath));
		return false;
	}
	JsonValue Fixture;
	std::string Error;
	if (!ParseJson(std::string_view(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()), Fixture, Error))
	{
		AddError(Utf8("mission_replay_cases.json: " + Error));
		return false;
	}
	JsonReader Reader;
	int Replayed = 0;
	for (const JsonValue& Case : Reader.Arr(Fixture, "cases"))
	{
		const std::string Id = Reader.Str(Case, "id");
		const std::string Node = Reader.Str(Case, "node");
		FGearboundBattleState State;
		State.bInMemoryOnly = true;
		State.MissionSeed = static_cast<uint32_t>(Reader.Long(Case, "seed"));
		if (!State.Load(Error))
		{
			AddError(Utf8(Id + ": the client does not load: " + Error));
			return false;
		}
		int Level = -1;
		for (int I = 0; I < static_cast<int>(State.Levels.size()); ++I)
			if (State.Levels[I].Id == Node) Level = I;
		if (Level < 0)
		{
			AddError(Utf8(Id + ": no route node " + Node));
			continue;
		}

		// The streak and Vanguard choice that give this case's opening soldiers.
		std::vector<int> Opening;
		for (const JsonValue& Op : Reader.Arr(Case, "ops"))
			if (Reader.Str(Op, "op") == "wave")
			{
				for (const JsonValue& Lane : Reader.Arr(Op, "opening")) Opening.push_back(static_cast<int>(Lane.integer));
				break;
			}
		int64_t Streak = -1;
		bool bVanguard = false;
		for (int V = 0; V < 2 && Streak < 0; ++V)
			for (int64_t S = 0; S <= CampaignSave::WinStreakMaxLevel && Streak < 0; ++S)
				if (OpeningSoldierLanes(S, V == 1) == Opening)
				{
					Streak = S;
					bVanguard = V == 1;
				}
		if (Streak < 0)
		{
			AddError(Utf8(Id + ": no streak and Vanguard choice gives the fixture's opening soldiers"));
			continue;
		}

		const int64 Now = TestNowUtcMs();
		State.Progress->WeeklyRule(Now);
		CampaignSave Save = State.Progress->Save();
		Save.winStreak = Streak;
		for (int I = 0; I < Level; ++I) Save.bestStars.emplace_back(State.ProgressRules.levelIds[I], 3);
		for (const WeeklyRuleSetDefinition& Rule : State.ProgressRules.weeklyRuleSets)
			if (Rule.effect != "no_vanguard") Save.activeWeeklyRuleSetId = Rule.id;
		if (bVanguard)
		{
			TxnRequest Grant;
			Grant.idempotencyKey = "client_replay:vanguard";
			Grant.type = "grant";
			Grant.source = "client_replay";
			Grant.deltas = { { VanguardBoosterId, 1 } };
			if (Save.wallet.Apply(Grant, TCHAR_TO_UTF8(*FDateTime::UtcNow().ToIso8601())).status != TxnStatus::Applied)
			{
				AddError(Utf8(Id + ": the test Vanguard Drop is not granted"));
				continue;
			}
		}
		State.Progress = std::make_unique<CampaignProgress>(State.ProgressRules, std::move(Save));

		if (!State.StartMission(Level))
		{
			AddError(Utf8(Id + ": the mission does not start: ") + State.Notice);
			continue;
		}
		if (bVanguard && !State.ToggleVanguard())
		{
			AddError(Utf8(Id + ": Vanguard cannot be equipped"));
			continue;
		}

		const int TickCap = 30 * 600 * static_cast<int>(State.Levels[Level].Waves.size());
		bool bOk = true;
		int OpIndex = 0;
		for (const JsonValue& Op : Reader.Arr(Case, "ops"))
		{
			const std::string Name = Reader.Str(Op, "op");
			const std::string Where = Id + " op " + std::to_string(OpIndex++) + " (" + Name + ")";
			if (Name != "wave")
			{
				auto CellOf = [&](std::string_view Key, int Axis) { const auto& XY = Reader.Arr(Op, Key); return XY.size() == 2 ? static_cast<int>(XY[Axis].integer) : -1; };
				WorkshopAction Result;
				if (Name == "buy") Result = State.Buy(Reader.Int(Op, "slot"));
				else if (Name == "tap") Result = State.TapCell(Reader.Int(Op, "x"), Reader.Int(Op, "y"));
				else if (Name == "drop") Result = State.DropCell(CellOf("from", 0), CellOf("from", 1), CellOf("to", 0), CellOf("to", 1));
				else if (Name == "reroll") Result = State.Reroll();
				else if (Name == "cancel") Result = State.CancelHand();
				else
				{
					AddError(Utf8(Where + ": unknown op"));
					bOk = false;
					break;
				}
				if (std::string(WorkshopActionName(Result)) != Reader.Str(Op, "result"))
				{
					AddError(Utf8(Where + ": result " + std::string(WorkshopActionName(Result)) + ", Dart " + Reader.Str(Op, "result")));
					bOk = false;
					break;
				}
				continue;
			}

			const bool bFirstWave = State.Session->Phase() == BattlePhase::Preparation;
			if (State.StartWave() != Reader.Bool(Op, "started"))
			{
				AddError(Utf8(Where + ": the start result differs"));
				bOk = false;
				break;
			}
			if (bFirstWave && State.OpeningSoldiers() != static_cast<int>(Opening.size()))
			{
				AddError(Utf8(Where + ": " + std::to_string(State.OpeningSoldiers()) + " opening soldiers, Dart " + std::to_string(Opening.size())));
				bOk = false;
				break;
			}
			const auto& Commands = Reader.Arr(Op, "commands");
			size_t Next = 0;
			while (State.Session->Phase() == BattlePhase::Combat && State.Session->ElapsedTicks() < TickCap)
			{
				const int Tick = State.Session->ElapsedTicks();
				for (; Next < Commands.size() && Commands[Next].Find("tick")->integer == Tick; ++Next)
				{
					const JsonValue& Command = Commands[Next];
					const bool bApplied = Command.Find("special") != nullptr ? State.CommandSpecial() : State.CommandHeroLane(Reader.Int(Command, "lane"));
					if (!bApplied)
					{
						AddError(Utf8(Where + ": command at tick " + std::to_string(Tick) + " refused"));
						bOk = false;
					}
				}
				// One frame of exactly one tick, through the client's own frame loop.
				State.Advance(1.0 / FGearboundBattleState::TicksPerSecond);
				if (State.Session->ElapsedTicks() != Tick + 1)
				{
					AddError(Utf8(Where + ": a one-tick frame stepped " + std::to_string(State.Session->ElapsedTicks() - Tick) + " ticks"));
					bOk = false;
					break;
				}
			}
			if (!bOk) break;
			if (Next != Commands.size())
			{
				AddError(Utf8(Where + ": " + std::to_string(Commands.size() - Next) + " commands never reached their tick"));
				bOk = false;
				break;
			}
			const JsonValue Got = mission_flow::WaveEndState(*State.Session, *State.Workshop);
			const JsonValue* Expected = Op.Find("expect");
			if (Expected == nullptr || !JsonEquals(Got, *Expected))
			{
				AddError(Utf8(Where + ": expected " + (Expected ? WriteJson(*Expected) : std::string("nothing")) + ", got " + WriteJson(Got)));
				bOk = false;
				break;
			}
		}
		if (!bOk) continue;

		const JsonValue& Result = Reader.Obj(Case, "result", "mission_replay_cases.json");
		std::vector<std::string> ExpectedBoard;
		for (const JsonValue& Row : Reader.Arr(Result, "board")) ExpectedBoard.push_back(Row.string);
		const std::string Phase = mission_flow::PhaseName(State.Session->Phase());
		const bool bMatches = Reader.Str(Result, "phase") == Phase && Reader.Int(Result, "stars") == State.ResultStars
			&& Reader.Int(Result, "merges") == State.Workshop->MergesThisMission() && mission_flow::BoardRows(State.Workshop->Board()) == ExpectedBoard;
		if (!bMatches)
		{
			AddError(Utf8(Id + ": the result differs: " + Phase + ", " + std::to_string(State.ResultStars) + " stars, " + std::to_string(State.Workshop->MergesThisMission()) + " merges"));
			continue;
		}
		// The client recorded the result in the campaign: a win raises the streak and the node's stars, a loss resets it.
		const bool bWon = State.Session->Phase() == BattlePhase::Victory;
		TestEqual(Utf8(Id + ": win streak after the result"), State.WinStreak(), bWon ? std::min<int64_t>(Streak + 1, CampaignSave::WinStreakMaxLevel) : int64_t(0));
		TestEqual(Utf8(Id + ": the node's best stars"), State.BestStars(Level), bWon ? State.ResultStars : 0);
		if (bVanguard) TestEqual(Utf8(Id + ": the Vanguard Drop was spent"), State.VanguardOwned(), int64(0));
		++Replayed;
		AddInfo(Utf8(Id + ": " + Phase + ", " + std::to_string(State.ResultStars) + " stars, matches Flutter"));
	}
	if (!Reader.Ok()) AddError(Utf8("mission_replay_cases.json shape: " + Reader.Error()));
	TestTrue(TEXT("at least four missions replayed through the client"), Replayed >= 4);
	return !HasAnyErrors();
}

#endif

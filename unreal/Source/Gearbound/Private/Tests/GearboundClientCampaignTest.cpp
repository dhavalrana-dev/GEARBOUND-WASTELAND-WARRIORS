// Gearbound.Client.CampaignClaims and Gearbound.Client.Vanguard (GB-089): the campaign claims and the Vanguard Drop
// through the Unreal client class, FGearboundBattleState, in an in-memory campaign (no save slot is read or
// written). They cover what a Windows autoplay save cannot reach this week: opening a star chest and spending a
// Vanguard Drop while the weekly rule allows it, as well as the refusals.
// Run headless: UnrealEditor-Cmd Gearbound.uproject -ExecCmds="Automation RunTests Gearbound.Client; Quit" -unattended -nullrhi
#include "GearboundBattleState.h"

#include "GearboundCore/Progression.h"
#include "GearboundCore/Wallet.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace gearbound::core;

namespace
{
	int64 CampaignTestNowUtcMs() { return (FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond; }

	/// Rebuilds the state's progress from an edited copy of its save; a non-empty effect picks this week's rule.
	void EditSave(FGearboundBattleState& State, const std::string& WeeklyEffect, const TFunctionRef<void(CampaignSave&)>& Edit)
	{
		State.Progress->WeeklyRule(CampaignTestNowUtcMs());
		CampaignSave Save = State.Progress->Save();
		for (const WeeklyRuleSetDefinition& Rule : State.ProgressRules.weeklyRuleSets)
			if (!WeeklyEffect.empty() && Rule.effect == WeeklyEffect) Save.activeWeeklyRuleSetId = Rule.id;
		Edit(Save);
		State.Progress = std::make_unique<CampaignProgress>(State.ProgressRules, std::move(Save));
	}

	bool GrantVanguard(CampaignSave& Save, int64_t Count)
	{
		TxnRequest Grant;
		Grant.idempotencyKey = "client_test:vanguard";
		Grant.type = "grant";
		Grant.source = "client_test";
		Grant.deltas = { { VanguardBoosterId, Count } };
		return Save.wallet.Apply(Grant, TCHAR_TO_UTF8(*FDateTime::UtcNow().ToIso8601())).status == TxnStatus::Applied;
	}

	bool LoadInMemory(FAutomationTestBase& Test, FGearboundBattleState& State)
	{
		State.bInMemoryOnly = true;
		State.MissionSeed = 7;
		std::string Error;
		if (State.Load(Error) && State.Progress) return true;
		Test.AddError(FString(TEXT("The client does not load: ")) + UTF8_TO_TCHAR(Error.c_str()));
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearboundClientCampaignClaimsTest, "Gearbound.Client.CampaignClaims",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGearboundClientCampaignClaimsTest::RunTest(const FString& Parameters)
{
	using EClaim = FGearboundBattleState::EClaim;
	FGearboundBattleState State;
	if (!LoadInMemory(*this, State)) return false;
	TestTrue(TEXT("the campaign starts on the campaign screen"), State.Screen == EGearboundScreen::Campaign);

	// No stars: the first chest (6 stars) is locked and opening it pays nothing.
	const int64 ScrapBefore = State.Progress->Save().Scrap();
	TestFalse(TEXT("the first star chest is locked with 0 stars"), State.ClaimRow(EClaim::StarChest).bReady);
	TestTrue(TEXT("the locked chest says LOCKED"), State.ClaimRow(EClaim::StarChest).Label.Contains(TEXT("0/6")) && State.ClaimRow(EClaim::StarChest).Label.EndsWith(TEXT("LOCKED")));
	TestFalse(TEXT("a locked star chest cannot be opened"), State.ClaimReward(EClaim::StarChest));
	TestEqual(TEXT("a refused claim pays nothing"), State.Progress->Save().Scrap(), ScrapBefore);

	// Six stars (two nodes at three): the chest opens once and pays 10 scrap and a Vanguard Drop.
	EditSave(State, "", [&](CampaignSave& Save)
	{
		Save.bestStars.emplace_back(State.ProgressRules.levelIds[0], 3);
		Save.bestStars.emplace_back(State.ProgressRules.levelIds[1], 3);
	});
	const int64 Scrap = State.Progress->Save().Scrap();
	const int64 Vanguard = State.VanguardOwned();
	TestTrue(TEXT("the chest is ready at 6 stars"), State.ClaimRow(EClaim::StarChest).bReady && State.ClaimRow(EClaim::StarChest).Label.EndsWith(TEXT("OPEN")));
	TestTrue(TEXT("the star chest opens"), State.ClaimReward(EClaim::StarChest));
	TestEqual(TEXT("the chest pays 10 scrap"), State.Progress->Save().Scrap(), Scrap + 10);
	TestEqual(TEXT("the chest pays one Vanguard Drop"), State.VanguardOwned(), Vanguard + 1);
	TestTrue(TEXT("the notice names the reward"), State.Notice.StartsWith(TEXT("CLAIMED +10 SCRAP")));
	TestTrue(TEXT("an in-memory campaign says the claim was not saved"), State.Notice.EndsWith(TEXT("NOT SAVED")));
	TestFalse(TEXT("the next chest (12 stars) is locked"), State.ClaimRow(EClaim::StarChest).bReady);
	TestTrue(TEXT("the row moves on to the 12-star chest"), State.ClaimRow(EClaim::StarChest).Label.Contains(TEXT("6/12")));
	TestFalse(TEXT("the opened chest is not paid again"), State.ClaimReward(EClaim::StarChest));
	TestEqual(TEXT("still 10 scrap more after a second tap"), State.Progress->Save().Scrap(), Scrap + 10);

	// The Supply Log pays once a day.
	if (State.ClaimRow(EClaim::Login).bReady)
	{
		TestTrue(TEXT("the Supply Log pays"), State.ClaimReward(EClaim::Login));
		TestFalse(TEXT("the Supply Log waits for tomorrow"), State.ClaimRow(EClaim::Login).bReady);
		TestFalse(TEXT("the Supply Log is not paid twice in a day"), State.ClaimReward(EClaim::Login));
	}
	else
		AddError(TEXT("a fresh campaign should be able to claim the Supply Log"));

	// Nothing can be claimed from a mission.
	EditSave(State, "", [&](CampaignSave& Save) { Save.bestStars.emplace_back(State.ProgressRules.levelIds[2], 3); Save.bestStars.emplace_back(State.ProgressRules.levelIds[3], 3); });
	TestTrue(TEXT("the 12-star chest is ready"), State.ClaimRow(EClaim::StarChest).bReady);
	TestTrue(TEXT("a mission starts"), State.StartMission(0));
	TestFalse(TEXT("a ready chest cannot be opened during a mission"), State.ClaimReward(EClaim::StarChest));
	State.ReturnToCampaign();
	TestTrue(TEXT("back on the campaign the chest opens"), State.ClaimReward(EClaim::StarChest));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearboundClientVanguardTest, "Gearbound.Client.Vanguard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGearboundClientVanguardTest::RunTest(const FString& Parameters)
{
	FGearboundBattleState State;
	if (!LoadInMemory(*this, State)) return false;

	// None owned: it cannot be equipped.
	EditSave(State, "powered_gear_minimum", [](CampaignSave&) {});
	TestTrue(TEXT("a mission starts"), State.StartMission(0));
	TestFalse(TEXT("Vanguard cannot be equipped without a Drop"), State.ToggleVanguard());
	State.ReturnToCampaign();

	// Owned, but this week's rule bans it.
	EditSave(State, "no_vanguard", [&](CampaignSave& Save) { TestTrue(TEXT("a Drop is granted"), GrantVanguard(Save, 1)); });
	TestTrue(TEXT("a mission starts under the ban"), State.StartMission(0));
	TestFalse(TEXT("the weekly rule bans Vanguard"), State.VanguardAllowed());
	TestFalse(TEXT("a banned Vanguard cannot be equipped"), State.ToggleVanguard());
	TestTrue(TEXT("the first wave starts"), State.StartWave());
	TestEqual(TEXT("no Drop is spent under the ban"), State.VanguardOwned(), int64(1));
	TestEqual(TEXT("no opening soldiers at streak 0 without Vanguard"), State.OpeningSoldiers(), 0);
	State.ReturnToCampaign();

	// Owned and allowed: equipped, spent once at wave 1, one soldier per lane.
	EditSave(State, "powered_gear_minimum", [](CampaignSave& Save) { Save.winStreak = 0; });
	TestTrue(TEXT("a mission starts"), State.StartMission(0));
	TestTrue(TEXT("Vanguard is allowed this week"), State.VanguardAllowed());
	TestTrue(TEXT("Vanguard is equipped"), State.ToggleVanguard() && State.bUseVanguard);
	TestTrue(TEXT("and can be taken off again"), State.ToggleVanguard() && !State.bUseVanguard);
	TestTrue(TEXT("and equipped again"), State.ToggleVanguard());
	TestTrue(TEXT("the first wave starts with Vanguard"), State.StartWave());
	TestEqual(TEXT("the Drop is spent"), State.VanguardOwned(), int64(0));
	TestEqual(TEXT("one Vanguard soldier per lane"), State.OpeningSoldiers(), 3);
	TestFalse(TEXT("Vanguard cannot be changed once the wave has started"), State.ToggleVanguard());
	return !HasAnyErrors();
}

#endif

// Unreal automation tests for the deterministic core. Each test runs one engine-independent parity check
// from ParityChecks.cpp against the repository's shared/ fixtures, which sit beside the unreal/ folder.
// Run headless: UnrealEditor-Cmd Gearbound.uproject -ExecCmds="Automation RunTests Gearbound.Core; Quit" -unattended -nullrhi
#include "GearboundCore/ParityChecks.h"

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FString SharedFolder()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT(".."), TEXT("shared")));
	}

	bool RunGearboundParityCheck(FAutomationTestBase& Test, const char* CheckName)
	{
		const FString Shared = SharedFolder();
		const gearbound::core::SharedFileReader Read = [&Shared](const std::string& Relative, std::string& Text)
		{
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *FPaths::Combine(Shared, UTF8_TO_TCHAR(Relative.c_str())))) return false;
			Text.assign(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
			return true;
		};

		for (const gearbound::core::ParityCheck& Check : gearbound::core::AllParityChecks())
		{
			if (FCStringAnsi::Strcmp(Check.name, CheckName) != 0) continue;
			gearbound::core::ParityReport Report;
			Check.run(Read, Report);
			for (const std::string& Failure : Report.failures) Test.AddError(UTF8_TO_TCHAR(Failure.c_str()));
			Test.AddInfo(FString::Printf(TEXT("%hs: %d checks against %s"), CheckName, Report.checks, *Shared));
			return Report.Passed();
		}
		Test.AddError(FString::Printf(TEXT("No parity check named %hs."), CheckName));
		return false;
	}
}

#define GEARBOUND_PARITY_TEST(Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearboundCore##Name##Test, "Gearbound.Core." #Name, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool FGearboundCore##Name##Test::RunTest(const FString& Parameters) { return RunGearboundParityCheck(*this, #Name); }

GEARBOUND_PARITY_TEST(RandomVectors)
GEARBOUND_PARITY_TEST(JsonStrictness)
GEARBOUND_PARITY_TEST(GearNetworkRules)
GEARBOUND_PARITY_TEST(WaveSchedules)
GEARBOUND_PARITY_TEST(SharedWaveOne)
GEARBOUND_PARITY_TEST(CombatTraces)
GEARBOUND_PARITY_TEST(ShopRolls)
GEARBOUND_PARITY_TEST(WorkshopCases)
GEARBOUND_PARITY_TEST(RewardTransactions)
GEARBOUND_PARITY_TEST(AdPolicy)
GEARBOUND_PARITY_TEST(SaveMigration)
GEARBOUND_PARITY_TEST(ProgressionCases)
GEARBOUND_PARITY_TEST(ProjectionCases)
GEARBOUND_PARITY_TEST(UiTokens)
GEARBOUND_PARITY_TEST(CampaignStore)
GEARBOUND_PARITY_TEST(MissionCheckpoint)
GEARBOUND_PARITY_TEST(MissionReplay)

#undef GEARBOUND_PARITY_TEST

#endif

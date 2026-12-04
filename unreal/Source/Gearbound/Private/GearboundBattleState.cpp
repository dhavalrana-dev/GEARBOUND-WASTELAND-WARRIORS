#include "GearboundBattleState.h"

#include "GearboundArt.h"
#include "GearboundCore/CampaignStore.h"
#include "GearboundCore/MissionFlow.h"
#include "GearboundCore/SharedJson.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"

#include <algorithm>

using namespace gearbound::core;

namespace
{
	/// The benchmark board: every review gear family powered from the Wayfarer core, with outputs on all three
	/// lanes (rows map to lanes through gear_rules.json "outputLaneByRow").
	struct FBoardEntry
	{
		const char* DefinitionId;
		int X;
		int Y;
		int Tier;
	};

	constexpr FBoardEntry BenchmarkBoard[] = {
		{ "core.wayfarer", 0, 2, 1 },
		{ "boost.ratchet", 1, 2, 1 },
		{ "unit.rivetguard", 2, 2, 1 },
		{ "turret.spark", 1, 1, 2 },
		{ "drive.coupler", 1, 3, 1 },
		{ "turret.spark", 1, 4, 1 },
		{ "unit.rivetguard", 2, 1, 1 },
	};

	const GearDefinition* FindGear(const std::vector<GearDefinition>& Gears, const std::string& Id)
	{
		for (const GearDefinition& Gear : Gears)
			if (Gear.id == Id) return &Gear;
		return nullptr;
	}

	int64 NowUtcMs() { return (FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond; }

	/// Ledger timestamps: UTC ISO-8601 with milliseconds, as the workshop fixtures use.
	std::string LedgerNow() { return TCHAR_TO_UTF8(*FDateTime::UtcNow().ToIso8601()); }

	FString ActionNotice(WorkshopAction Action)
	{
		switch (Action)
		{
		case WorkshopAction::Ok: return FString();
		case WorkshopAction::Locked: return TEXT("The workshop is locked during a wave.");
		case WorkshopAction::NoOffer: return TEXT("That shop slot is empty.");
		case WorkshopAction::HandFull: return TEXT("Place or cancel the gear in hand first.");
		case WorkshopAction::InsufficientScrap: return TEXT("Not enough battle scrap.");
		case WorkshopAction::Occupied: return TEXT("That cell is taken by a gear that cannot merge.");
		case WorkshopAction::NothingToPlace: return TEXT("Buy a gear first, or select one on the board.");
		case WorkshopAction::NotMergeable: return TEXT("Only identical gears of the same tier merge.");
		case WorkshopAction::MaxTier: return TEXT("That gear is already at the top tier.");
		case WorkshopAction::CannotSellCore: return TEXT("The power core cannot be sold.");
		case WorkshopAction::NothingSelected: return TEXT("Select a gear on the board first.");
		case WorkshopAction::NothingToUndo: return TEXT("Nothing to undo.");
		case WorkshopAction::AllHeld: return TEXT("Every offer is held; release one to reroll.");
		}
		return FString();
	}
}

bool FGearboundBattleState::Load(std::string& Error)
{
	bDemo = FParse::Param(FCommandLine::Get(), TEXT("GearboundDemo"));
	std::string GearsJson, RulesJson, EnemiesJson, MissionJson, ProjectionJson;
	if (!UGearboundArt::LoadShared(TEXT("art/projection.json"), ProjectionJson)
		|| !UGearboundArt::LoadShared(TEXT("gears/starter_gears.json"), GearsJson)
		|| !UGearboundArt::LoadShared(TEXT("configs/gear_rules.json"), RulesJson)
		|| !UGearboundArt::LoadShared(TEXT("enemies/enemies.json"), EnemiesJson)
		|| !UGearboundArt::LoadShared(TEXT("waves/copperwash_01.json"), MissionJson))
	{
		Error = "Runtime data is missing; run tools/build/sync_unreal_runtime.py and rebuild.";
		return false;
	}
	std::vector<EnemyDefinition> Enemies;
	MissionDefinition Mission;
	if (!gearbound::core::LaneProjection::Load(ProjectionJson, Projection, Error) || !LoadGears(GearsJson, Gears, Error) || !WorkshopRules::Load(RulesJson, Rules, Error)
		|| !LoadCombatRules(RulesJson, CombatRules, Error) || !LoadEnemies(EnemiesJson, Enemies, Error)
		|| !LoadMission(MissionJson, Mission, Error))
		return false;
	MissionId = Mission.missionId;
	Waves.clear();
	for (const AuthoredWave& Authored : Mission.waves)
	{
		WaveDefinition Wave;
		if (!BuildWave(Authored, Enemies, Wave, Error)) return false;
		Waves.push_back(std::move(Wave));
	}
	if (Waves.empty())
	{
		Error = "The mission has no waves.";
		return false;
	}
	if (Projection.LaneCount() < 3)
	{
		Error = "projection.json needs a lane for every combat lane.";
		return false;
	}

	// The campaign: every route node with its mission waves, the shop and the progression rules.
	std::string RouteJson, ShopJson, RewardsJson, CurrenciesJson;
	if (!UGearboundArt::LoadShared(TEXT("missions/campaign_route.json"), RouteJson) || !UGearboundArt::LoadShared(TEXT("economy/shop.json"), ShopJson)
		|| !UGearboundArt::LoadShared(TEXT("events/progression_rewards.json"), RewardsJson)
		|| !UGearboundArt::LoadShared(TEXT("economy/currencies.json"), CurrenciesJson))
	{
		Error = "Campaign data is missing; run tools/build/sync_unreal_runtime.py and rebuild.";
		return false;
	}
	WorkshopSetup.catalog = Gears;
	WorkshopSetup.rules = Rules;
	if (!LoadShop(ShopJson, WorkshopSetup.shop, Error) || !ProgressionRules::Load(RewardsJson, RouteJson, ProgressRules, Error)
		|| !LoadAssetRules(CurrenciesJson, ProgressRules.BoosterMaxStackMap(), ProgressAssets, Error))
		return false;
	JsonValue Route;
	if (!ParseJson(RouteJson, Route, Error)) return false;
	JsonReader Reader;
	Levels.clear();
	for (const JsonValue& Node : Reader.Arr(Route, "nodes"))
	{
		FGearboundLevel Level;
		Level.Id = Reader.Str(Node, "id");
		const std::string MissionPath = Reader.Str(Node, "mission");
		if (!Reader.Ok()) break;
		std::string LevelMissionJson;
		MissionDefinition LevelMission;
		if (!UGearboundArt::LoadShared(UTF8_TO_TCHAR(MissionPath.c_str()), LevelMissionJson) || !LoadMission(LevelMissionJson, LevelMission, Error))
		{
			Error = "Route node " + Level.Id + " cannot load " + MissionPath + (Error.empty() ? std::string() : ": " + Error);
			return false;
		}
		for (const JsonValue& WaveId : Reader.Arr(Node, "waveIds"))
		{
			const AuthoredWave* Authored = LevelMission.FindWave(WaveId.string);
			WaveDefinition Wave;
			if (Authored == nullptr || !BuildWave(*Authored, Enemies, Wave, Error))
			{
				Error = "Route node " + Level.Id + " has an unknown or invalid wave " + WaveId.string;
				return false;
			}
			// Route missions use Flutter's wave IDs: combat seeds its random rolls from them.
			Wave.id = RouteWaveId(Level.Id, static_cast<int>(Level.Waves.size()));
			Level.Waves.push_back(std::move(Wave));
		}
		Levels.push_back(std::move(Level));
	}
	if (!Reader.Ok())
	{
		Error = Reader.Error();
		return false;
	}
	if (Levels.empty() || Levels.size() != ProgressRules.levelIds.size())
	{
		Error = "campaign_route.json and the progression levels disagree.";
		return false;
	}
	Progress = std::make_unique<CampaignProgress>(CampaignProgress::Fresh(ProgressRules, ProgressAssets));
	if (!bDemo && !bInMemoryOnly)
	{
		// Autoplay runs keep their own slots so they never touch a player's save.
		const bool bAutoplay = FParse::Param(FCommandLine::Get(), TEXT("GearboundAutoplay"));
		SaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (bAutoplay ? TEXT("Autoplay") : TEXT("Campaign"));
		if (bAutoplay && FParse::Param(FCommandLine::Get(), TEXT("GearboundFreshSave"))) IFileManager::Get().DeleteDirectory(*SaveDir, false, true);
		auto ReadSlot = [this](const char* Slot) -> std::optional<std::string>
		{
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *(SaveDir / (FString(UTF8_TO_TCHAR(Slot)) + TEXT(".json"))))) return std::nullopt;
			return std::string(TCHAR_TO_UTF8(*Text));
		};
		CampaignSlotLoad Loaded = CampaignStore::Load(ReadSlot(CampaignStore::PrimarySlot), ReadSlot(CampaignStore::BackupSlot), ProgressAssets);
		SaveSequence = Loaded.sequence;
		bSaveBlocked = Loaded.persistenceBlocked;
		if (Loaded.save) Progress = std::make_unique<CampaignProgress>(ProgressRules, std::move(*Loaded.save));
		Progress->RefreshPeriods(NowUtcMs());
		SaveLoadNote = Loaded.source == SaveLoadSource::Primary ? TEXT("primary") : Loaded.source == SaveLoadSource::Backup ? TEXT("backup") : TEXT("fresh");
		for (const std::string& Slot : Loaded.corruptSlots) SaveLoadNote += FString::Printf(TEXT(", corrupt %s"), UTF8_TO_TCHAR(Slot.c_str()));
		if (bSaveBlocked) SaveLoadNote += TEXT(", blocked by a newer save version");
		PersistProgress();
		// A checkpoint that fails to decode is ignored, never an error: it must not block the route.
		FString CheckpointText;
		MissionCheckpoint Saved;
		if (FFileHelper::LoadFileToString(CheckpointText, *(SaveDir / TEXT("mission.json"))) && MissionCheckpoint::TryDecode(TCHAR_TO_UTF8(*CheckpointText), Saved))
			Checkpoint = std::move(Saved);
	}
	Screen = bDemo ? EGearboundScreen::Mission : EGearboundScreen::Campaign;
	return true;
}

bool FGearboundBattleState::WriteSaveFile(const FString& Name, const FString& Text) const
{
	const FString Path = SaveDir / Name;
	const FString Temp = Path + TEXT(".tmp");
	if (FFileHelper::SaveStringToFile(Text, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && IFileManager::Get().Move(*Path, *Temp, true, true)) return true;
	UE_LOG(LogTemp, Warning, TEXT("Campaign save: could not write %s"), *Path);
	return false;
}

bool FGearboundBattleState::PersistProgress()
{
	if (bDemo || bSaveBlocked || !Progress || SaveDir.IsEmpty()) return false;
	const FString Text = UTF8_TO_TCHAR(CampaignStore::Encode(SaveSequence + 1, Progress->Save()).c_str());
	// Backup first, then primary, each written whole (temporary file and move), so one slot always stays complete.
	for (const char* Slot : { CampaignStore::BackupSlot, CampaignStore::PrimarySlot })
		if (!WriteSaveFile(FString(UTF8_TO_TCHAR(Slot)) + TEXT(".json"), Text)) return false;
	++SaveSequence;
	return true;
}

void FGearboundBattleState::SaveCheckpoint(bool bAtIntermission, int WaveIndex)
{
	if (bDemo || bSaveBlocked || SaveDir.IsEmpty() || !Session || !Workshop || LevelIndex < 0) return;
	const Combatant* Hero = Session->Combat().Find(Session->HeroId());
	if (Hero == nullptr) return;
	MissionCheckpoint Snapshot;
	Snapshot.levelId = Levels[LevelIndex].Id;
	Snapshot.levelIndex = LevelIndex;
	Snapshot.waveIndex = WaveIndex;
	Snapshot.waveCount = static_cast<int>(Session->Waves().size());
	Snapshot.atIntermission = bAtIntermission;
	Snapshot.fortressHealth = Session->Combat().FortressHealth();
	Snapshot.heroLane = Hero->lane;
	Snapshot.heroHealth = Hero->health;
	Snapshot.heroSp = Session->HeroSp();
	Snapshot.scrapReward = Session->ScrapReward();
	Snapshot.openingLanes = OpeningLanes;
	Snapshot.usedVanguard = bUsedVanguard;
	Snapshot.poweredGearCount = PoweredGearCount;
	Snapshot.board = Workshop->Board().Nodes();
	Snapshot.workshop = Workshop->ToJson();
	if (WriteSaveFile(TEXT("mission.json"), UTF8_TO_TCHAR(Snapshot.Encode().c_str()))) Checkpoint = std::move(Snapshot);
}

void FGearboundBattleState::ClearCheckpoint()
{
	Checkpoint.reset();
	if (!bDemo && !bSaveBlocked && !SaveDir.IsEmpty()) IFileManager::Get().Delete(*(SaveDir / TEXT("mission.json")), false, true, true);
}

void FGearboundBattleState::AbandonCheckpoint()
{
	if (!Checkpoint) return;
	if (Progress)
	{
		Progress->RecordAbandon();
		PersistProgress();
	}
	ClearCheckpoint();
}

bool FGearboundBattleState::ResumeMission()
{
	if (!Checkpoint) return false;
	const MissionCheckpoint Snapshot = *Checkpoint;
	auto Reject = [this](const TCHAR* Why)
	{
		// An unusable checkpoint (data changed, another level) is dropped; the player starts fresh.
		UE_LOG(LogTemp, Warning, TEXT("Mission checkpoint dropped: %s"), Why);
		ClearCheckpoint();
		Notice = TEXT("The interrupted mission could not be resumed.");
		return false;
	};
	const int Index = Snapshot.levelIndex;
	if (Index < 0 || Index >= static_cast<int>(Levels.size()) || Levels[Index].Id != Snapshot.levelId || !IsUnlocked(Index)) return Reject(TEXT("level"));
	if (Snapshot.waveCount != static_cast<int>(Levels[Index].Waves.size()) || Snapshot.waveIndex < 0 || Snapshot.waveIndex >= Snapshot.waveCount) return Reject(TEXT("waves"));
	if (!Snapshot.workshop) return Reject(TEXT("no workshop"));
	GearBoard Board;
	for (const GearNode& Node : Snapshot.board)
	{
		const bool bKnown = std::any_of(WorkshopSetup.catalog.begin(), WorkshopSetup.catalog.end(), [&Node](const GearDefinition& Gear) { return Gear.id == Node.definitionId; });
		if (!bKnown || !Board.TryPlace(Node)) return Reject(TEXT("board"));
	}
	std::string Error;
	auto Restored = std::make_unique<WorkshopController>();
	if (!WorkshopController::Restore(Board, WorkshopSetup, *Snapshot.workshop, &LedgerNow, *Restored, Error)) return Reject(TEXT("workshop"));
	BattleSessionOptions Options;
	Options.combat = CombatSimulation(100, WorldLengthMm, CombatRules);
	auto Restarted = std::make_unique<BattleSession>(Board, RebuildNetwork(Board), Levels[Index].Waves, std::move(Options));
	if (!Restarted->RestoreCheckpoint(Snapshot.waveIndex, Snapshot.atIntermission, Snapshot.fortressHealth, Snapshot.heroLane, Snapshot.heroHealth, Snapshot.heroSp, Snapshot.scrapReward))
		return Reject(TEXT("session"));

	Workshop = std::move(Restored);
	Session = std::move(Restarted);
	MissionWalletSequence = Progress ? Progress->Save().wallet.Sequence() : 0;
	ResultGrants.Reset();
	ResumePlay();
	LevelIndex = Index;
	Screen = EGearboundScreen::Mission;
	bResultRecorded = false;
	bWaveStarted = true;
	ResultStars = 0;
	PoweredGearCount = Snapshot.poweredGearCount;
	// An older checkpoint without the flag: more opening soldiers than the streak gives means a Vanguard was used.
	bUsedVanguard = Snapshot.usedVanguard || static_cast<int64>(Snapshot.openingLanes.size()) > WinStreak();
	bUseVanguard = bUsedVanguard;
	OpeningLanes.clear();
	ResetPresentation();
	++Attempt;
	if (Snapshot.atIntermission)
	{
		OpeningLanes = Snapshot.openingLanes;
		IntermissionsHandled = Snapshot.waveIndex + 1;
		Notice = FString::Printf(TEXT("Mission resumed. Rebuild, then start wave %d."), Snapshot.waveIndex + 2);
	}
	else
	{
		// The app closed mid-wave: that wave restarts on the same locked board, paused so the player can get
		// their bearings (Flutter _applyResume).
		IntermissionsHandled = Snapshot.waveIndex;
		Workshop->Lock();
		if (Snapshot.waveIndex == 0) DeployOpeningSoldiers(Snapshot.openingLanes);
		else OpeningLanes = Snapshot.openingLanes;
		Session->Start();
		Pause();
		Notice = FString::Printf(TEXT("Mission resumed: wave %d restarts."), Snapshot.waveIndex + 1);
	}
	RefreshDisplayNetwork();
	return true;
}

bool FGearboundBattleState::Restart(std::string& Error)
{
	GearBoard Board;
	int Number = 1;
	for (const FBoardEntry& Entry : BenchmarkBoard)
	{
		const GearDefinition* Gear = FindGear(Gears, Entry.DefinitionId);
		if (Gear == nullptr)
		{
			Error = std::string("Unknown gear ") + Entry.DefinitionId;
			return false;
		}
		GearOptions Options;
		Options.baseIntervalTicks = Gear->baseIntervalTicks == 0 ? 0 : Rules.IntervalFor(Gear->baseIntervalTicks, Entry.Tier);
		Options.definitionId = Gear->id;
		Options.tier = Entry.Tier;
		Options.outputKind = Gear->OutputKind();
		Options.targetLane = Rules.LaneForRow(Entry.Y);
		Options.projectileDamage = Gear->projectileDamage;
		Options.projectileSpeedMmPerTick = Gear->projectileSpeedMmPerTick;
		GearNode Node;
		if (!MakeGear(Gear->id + "#" + std::to_string(Number++), Gear->Kind(), Entry.X, Entry.Y, Gear->ports, Options, Node, Error)
			|| !Board.TryPlace(Node, Error))
			return false;
	}
	GearNetworkResult Network = RebuildNetwork(Board);
	BattleSessionOptions Options;
	Options.combat = CombatSimulation(100, WorldLengthMm, CombatRules);
	Session = std::make_unique<BattleSession>(std::move(Board), std::move(Network), Waves, std::move(Options));
	ResetPresentation();
	DisplayNetwork = Session->Network();
	++Attempt;
	return true;
}

void FGearboundBattleState::ResetPresentation()
{
	Remainder = 0;
	PreviousPositionMm.clear();
	Effects.clear();
	PhaseSeconds = 0;
	ManualHoldTicks = 0;
}

int FGearboundBattleState::BestStars(int Index) const
{
	if (!Progress || Index < 0 || Index >= static_cast<int>(Levels.size())) return 0;
	for (const auto& [Id, Stars] : Progress->Save().bestStars)
		if (Id == Levels[Index].Id) return static_cast<int>(Stars);
	return 0;
}

bool FGearboundBattleState::StartMission(int Index)
{
	if (Index < 0 || Index >= static_cast<int>(Levels.size()) || !IsUnlocked(Index))
	{
		Notice = TEXT("Clear the previous node to unlock this one.");
		return false;
	}
	// Starting another mission abandons the interrupted one.
	AbandonCheckpoint();
	std::string Error;
	auto Created = std::make_unique<WorkshopController>();
	const uint32_t Seed = MissionSeed ? *MissionSeed : static_cast<uint32_t>(FDateTime::UtcNow().GetTicks() & 0x7FFFFFFF);
	if (!WorkshopController::Create(WorkshopSetup, Seed, &LedgerNow, *Created, Error))
	{
		Notice = FString(TEXT("The workshop failed to open: ")) + UTF8_TO_TCHAR(Error.c_str());
		return false;
	}
	Workshop = std::move(Created);
	BattleSessionOptions Options;
	Options.combat = CombatSimulation(100, WorldLengthMm, CombatRules);
	Session = std::make_unique<BattleSession>(Workshop->Board(), RebuildNetwork(Workshop->Board()), Levels[Index].Waves, std::move(Options));
	LevelIndex = Index;
	Screen = EGearboundScreen::Mission;
	IntermissionsHandled = 0;
	PoweredGearCount = 0;
	OpeningLanes.clear();
	bUsedVanguard = false;
	bUseVanguard = false;
	MissionWalletSequence = Progress ? Progress->Save().wallet.Sequence() : 0;
	ResultGrants.Reset();
	ResumePlay();
	bResultRecorded = false;
	bWaveStarted = false;
	ResultStars = 0;
	ResetPresentation();
	++Attempt;
	Notice = TEXT("Buy gears, place them on the board, then start the wave.");
	RefreshDisplayNetwork();
	return true;
}

void FGearboundBattleState::ReturnToCampaign()
{
	if (Progress && bWaveStarted && !bResultRecorded)
	{
		Progress->RecordAbandon();
		PersistProgress();
	}
	if (bWaveStarted && !bResultRecorded) ClearCheckpoint();
	ResumePlay();
	Session.reset();
	Workshop.reset();
	Screen = EGearboundScreen::Campaign;
	Notice.Reset();
	ResetPresentation();
}

void FGearboundBattleState::CollectResultGrants()
{
	ResultGrants.Reset();
	if (!Progress) return;
	const std::vector<LedgerEntry>& Ledger = Progress->Save().wallet.Ledger();
	for (const LedgerEntry& Entry : Ledger)
	{
		// Transaction IDs are "txn-<wallet sequence>" (Wallet.cpp).
		const int64 Number = Entry.transactionId.rfind("txn-", 0) == 0 ? FCString::Atoi64(UTF8_TO_TCHAR(Entry.transactionId.c_str() + 4)) : 0;
		if (Number <= MissionWalletSequence || Entry.type != "grant" || Entry.amount <= 0) continue;
		const FString Asset = UTF8_TO_TCHAR(Entry.asset.c_str());
		const FString Source = UTF8_TO_TCHAR(Entry.source.c_str());
		FGrant* Same = ResultGrants.FindByPredicate([&](const FGrant& G) { return G.Asset == Asset && G.Source == Source; });
		if (Same != nullptr) Same->Amount += Entry.amount;
		else ResultGrants.Add({ Asset, Source, Entry.amount });
	}
}

FString FGearboundBattleState::DescribeReward(const RewardBundle& Reward)
{
	TArray<FString> Parts;
	if (Reward.scrap > 0) Parts.Add(FString::Printf(TEXT("+%lld SCRAP"), static_cast<long long>(Reward.scrap)));
	for (const auto& [Id, Count] : Reward.boosters)
		if (Count > 0)
			Parts.Add(FString::Printf(TEXT("+%lld %s"), static_cast<long long>(Count), Id == VanguardBoosterId ? TEXT("VANGUARD DROP") : *FString(UTF8_TO_TCHAR(Id.c_str())).ToUpper()));
	return Parts.IsEmpty() ? FString(TEXT("NOTHING")) : FString::Join(Parts, TEXT(" "));
}

namespace
{
	const std::pair<int64_t, RewardBundle>* NextStarChest(const CampaignProgress& Progress, const ProgressionRules& Rules)
	{
		for (const auto& Chest : Rules.starChests)
			if (!Progress.Save().claimedStarChests.contains(Chest.first)) return &Chest;
		return nullptr;
	}

	const EventRewardTier* NextEventTier(const CampaignProgress& Progress, const ProgressionRules& Rules)
	{
		const EventRewardTier* Next = nullptr;
		for (const EventRewardTier& Tier : Rules.eventTiers)
			if (!Progress.Save().claimedEventTiers.contains(Tier.points) && (Next == nullptr || Tier.points < Next->points)) Next = &Tier;
		return Next;
	}
}

FGearboundBattleState::FClaimRow FGearboundBattleState::ClaimRow(EClaim Claim)
{
	FClaimRow Row;
	if (!Progress || bDemo) return Row;
	const int64 Now = NowUtcMs();
	const TCHAR* Dot = TEXT("  ·  ");
	switch (Claim)
	{
	case EClaim::Login:
	{
		Row.bReady = Progress->CanClaimLogin(Now);
		const int64 Days = static_cast<int64>(ProgressRules.loginTrackDays.size());
		const int64 Day = Days > 0 ? Progress->Save().loginStep % Days + 1 : 1;
		Row.Label = FString::Printf(TEXT("SUPPLY LOG DAY %lld: %s%s%s"), Day, *DescribeReward(Progress->NextLoginReward()), Dot, Row.bReady ? TEXT("CLAIM") : TEXT("TOMORROW"));
		break;
	}
	case EClaim::StarChest:
	{
		const auto* Chest = NextStarChest(*Progress, ProgressRules);
		if (Chest == nullptr) { Row.Label = TEXT("ALL STAR CHESTS OPENED"); break; }
		Row.bReady = Progress->CanClaimStarChest(Chest->first);
		Row.Label = FString::Printf(TEXT("STAR CHEST %lld/%lld: %s%s%s"), static_cast<int64>(Progress->TotalStars()), static_cast<int64>(Chest->first), *DescribeReward(Chest->second), Dot,
			Row.bReady ? TEXT("OPEN") : TEXT("LOCKED"));
		break;
	}
	case EClaim::EventTier:
	{
		Progress->RefreshPeriods(Now);
		const EventRewardTier* Tier = NextEventTier(*Progress, ProgressRules);
		const int64 Points = Progress->Save().eventPoints;
		if (Tier == nullptr) { Row.Label = FString::Printf(TEXT("SCRAPSTORM %lld PTS%sALL TIERS CLAIMED"), Points, Dot); break; }
		Row.bReady = Points >= Tier->points;
		Row.Label = FString::Printf(TEXT("SCRAPSTORM %lld/%lld PTS: +%lld SCRAP%s%s"), Points, static_cast<int64>(Tier->points), static_cast<int64>(Tier->scrap), Dot, Row.bReady ? TEXT("CLAIM") : TEXT("LOCKED"));
		break;
	}
	case EClaim::WeeklyChest:
	{
		const bool bClaimed = Progress->Save().weeklyCompletionChestClaimed;
		Row.bReady = !bClaimed && Progress->CanClaimWeeklyCompletionChest(Now);
		Row.Label = FString::Printf(TEXT("WEEKLY CHEST: %s%s%s"), *DescribeReward(ProgressRules.weeklyCompletionChest), Dot,
			bClaimed ? TEXT("CLAIMED") : Row.bReady ? TEXT("CLAIM") : TEXT("FINISH WEEKLY CONTRACTS"));
		break;
	}
	}
	return Row;
}

bool FGearboundBattleState::ClaimReward(EClaim Claim)
{
	if (!Progress || bDemo || Screen != EGearboundScreen::Campaign) return false;
	const int64 Now = NowUtcMs();
	bool bPaid = false;
	FString What;
	switch (Claim)
	{
	case EClaim::Login:
		What = DescribeReward(Progress->NextLoginReward());
		bPaid = Progress->CanClaimLogin(Now) && Progress->ClaimLogin(Now);
		break;
	case EClaim::StarChest:
		if (const auto* Chest = NextStarChest(*Progress, ProgressRules))
		{
			What = DescribeReward(Chest->second);
			bPaid = Progress->CanClaimStarChest(Chest->first) && Progress->ClaimStarChest(Chest->first, Now);
		}
		break;
	case EClaim::EventTier:
		if (const EventRewardTier* Tier = NextEventTier(*Progress, ProgressRules))
		{
			What = FString::Printf(TEXT("+%lld SCRAP"), static_cast<long long>(Tier->scrap));
			bPaid = Progress->ClaimEventTier(Tier->points, Now);
		}
		break;
	case EClaim::WeeklyChest:
		What = DescribeReward(ProgressRules.weeklyCompletionChest);
		bPaid = Progress->CanClaimWeeklyCompletionChest(Now) && Progress->ClaimWeeklyCompletionChest(Now);
		break;
	}
	if (!bPaid) return false;
	Notice = FString::Printf(TEXT("CLAIMED %s"), *What);
	if (!PersistProgress()) Notice += TEXT("  ·  NOT SAVED");
	return true;
}

bool FGearboundBattleState::MissionActive() const
{
	return Session && !bDemo && (Session->Phase() == BattlePhase::Combat || Session->Phase() == BattlePhase::Intermission);
}

bool FGearboundBattleState::Pause()
{
	if (!MissionActive()) return false;
	bPaused = true;
	bConfirmAbandon = false;
	return true;
}

void FGearboundBattleState::PauseIfCombat()
{
	if (Session && !bDemo && Session->Phase() == BattlePhase::Combat) Pause();
}

void FGearboundBattleState::ResumePlay()
{
	bPaused = false;
	bConfirmAbandon = false;
}

void FGearboundBattleState::AbandonMission()
{
	ResumePlay();
	ReturnToCampaign();
}

bool FGearboundBattleState::CanEdit() const
{
	return !bPaused && Workshop && Session && (Session->Phase() == BattlePhase::Preparation || Session->Phase() == BattlePhase::Intermission);
}

WorkshopAction FGearboundBattleState::Report(WorkshopAction Action)
{
	Notice = ActionNotice(Action);
	if (Action == WorkshopAction::Ok && Workshop && Workshop->Hand())
		Notice = TEXT("Tap an empty cell to place it, or a matching gear to merge.");
	RefreshDisplayNetwork();
	return Action;
}

void FGearboundBattleState::RefreshDisplayNetwork()
{
	if (const GearBoard* Board = DisplayBoard()) DisplayNetwork = RebuildNetwork(*Board);
}

const GearBoard* FGearboundBattleState::DisplayBoard() const
{
	if (CanEdit()) return &Workshop->Board();
	return Session ? &Session->Board() : nullptr;
}

int64 FGearboundBattleState::VanguardOwned() const
{
	if (!Progress) return 0;
	for (const auto& [Id, Count] : Progress->Boosters())
		if (Id == VanguardBoosterId) return Count;
	return 0;
}

bool FGearboundBattleState::VanguardAllowed()
{
	if (!Progress) return false;
	const WeeklyRuleSetDefinition* Rule = Progress->WeeklyRule(NowUtcMs());
	return Rule == nullptr || Rule->effect != "no_vanguard";
}

bool FGearboundBattleState::ToggleVanguard()
{
	if (!CanEdit() || Session->Phase() != BattlePhase::Preparation) return false;
	if (!bUseVanguard && (VanguardOwned() <= 0 || !VanguardAllowed())) return false;
	bUseVanguard = !bUseVanguard;
	return true;
}

void FGearboundBattleState::DeployOpeningSoldiers(const std::vector<int>& Lanes)
{
	for (const Combatant& Soldier : mission_flow::DeployOpeningSoldiers(*Session, Lanes)) AddEffect("unit_deploy", Soldier.lane, Soldier.positionMm);
	OpeningLanes = Lanes;
}

bool FGearboundBattleState::StartWave()
{
	if (!CanEdit()) return false;
	const bool bFirst = Session->Phase() == BattlePhase::Preparation;
	if (!mission_flow::HandOverBoard(*Workshop, *Session)) return false;
	if (bFirst)
	{
		PoweredGearCount = 0;
		for (const auto& [Id, Result] : Session->Network().nodes)
			if (Result.state == NetworkState::Powered) ++PoweredGearCount;
		// The booster is spent through the ledger before the wave, and only when it can apply (Flutter _startWave).
		bUsedVanguard = Progress && bUseVanguard && VanguardAllowed() && Progress->ConsumeBooster(VanguardBoosterId, std::nullopt, NowUtcMs());
		bUseVanguard = bUsedVanguard;
		DeployOpeningSoldiers(OpeningSoldierLanes(WinStreak(), bUsedVanguard));
	}
	// The checkpoint names the wave about to start, so closing the app mid-wave restarts it on this locked board.
	SaveCheckpoint(false, bFirst ? Session->WaveIndex() : Session->WaveIndex() + 1);
	if (!Session->Start()) return false;
	if (bFirst && Progress)
	{
		Progress->RecordSetup(PoweredGearCount, NowUtcMs());
		PersistProgress();
	}
	bWaveStarted = true;
	Remainder = 0;
	Notice.Reset();
	RefreshDisplayNetwork();
	return true;
}

void FGearboundBattleState::HandlePhaseChanges()
{
	if (!Session || bDemo) return;
	const BattlePhase Phase = Session->Phase();
	if (Workshop && mission_flow::BeginIntermission(*Workshop, *Session, IntermissionsHandled))
	{
		Notice = FString::Printf(TEXT("Wave %d cleared: +%d battle scrap. Rebuild, then start the next wave."), Session->WaveIndex() + 1, Session->LastWaveReward());
		SaveCheckpoint(true, Session->WaveIndex());
		RefreshDisplayNetwork();
	}
	if ((Phase == BattlePhase::Victory || Phase == BattlePhase::Defeat) && !bResultRecorded)
	{
		bResultRecorded = true;
		ClearCheckpoint();
		if (Phase == BattlePhase::Victory)
		{
			ResultStars = mission_flow::Stars(Phase, Session->Combat().FortressHealth());
			// The powered count from the first wave start, like Flutter's _poweredGearCountForMission.
			if (Progress)
				Progress->RecordVictory(Levels[LevelIndex].Id, ResultStars, NowUtcMs(), PoweredGearCount, bUsedVanguard, Workshop ? Workshop->MergesThisMission() : 0);
		}
		else
		{
			ResultStars = 0;
			if (Progress) Progress->RecordDefeat();
		}
		CollectResultGrants();
		PersistProgress();
	}
}

void FGearboundBattleState::Advance(double DeltaSeconds)
{
	if (!Session || bPaused) return;
	for (FGearboundEffect& Effect : Effects) Effect.AgeSeconds += static_cast<float>(DeltaSeconds);
	Effects.erase(std::remove_if(Effects.begin(), Effects.end(), [](const FGearboundEffect& E) { return E.Progress() >= 1.f; }), Effects.end());

	const BattlePhase Phase = Session->Phase();
	if (Phase != BattlePhase::Combat && !bDemo) return;
	if (Phase != BattlePhase::Combat)
	{
		PhaseSeconds += DeltaSeconds;
		const double Wait = Phase == BattlePhase::Preparation ? 1.5 : Phase == BattlePhase::Intermission ? 2.5 : 4.0;
		if (PhaseSeconds < Wait) return;
		if (Phase == BattlePhase::Victory || Phase == BattlePhase::Defeat)
		{
			std::string Error;
			Restart(Error);
			return;
		}
		Session->Start();
		PhaseSeconds = 0;
		Remainder = 0;
		return;
	}

	// At most a quarter second of catch-up per frame, as in the Flutter client.
	Remainder = FMath::Min(Remainder + DeltaSeconds, 0.25);
	const double Step = 1.0 / TicksPerSecond;
	while (Remainder >= Step && Session->Phase() == BattlePhase::Combat)
	{
		StepTick();
		Remainder -= Step;
	}
	if (Session->Phase() != BattlePhase::Combat) Remainder = 0;
	HandlePhaseChanges();
}

void FGearboundBattleState::StepTick()
{
	CombatSimulation& Combat = Session->Combat();
	std::map<int, int> HealthBefore;
	PreviousPositionMm.clear();
	for (const Combatant& Unit : Combat.Combatants())
	{
		HealthBefore[Unit.id] = Unit.health;
		PreviousPositionMm[Unit.id] = Unit.positionMm;
	}
	std::vector<Projectile> ProjectilesBefore = Combat.Projectiles();

	if (bDemo) DriveHero();
	Session->Tick();

	// Same effect rules as flutter/lib/game/gearbound_game.dart.
	for (const Projectile& Shot : ProjectilesBefore)
	{
		const bool Alive = std::any_of(Combat.Projectiles().begin(), Combat.Projectiles().end(), [&](const Projectile& P) { return P.id == Shot.id; });
		if (!Alive && Shot.positionMm + Shot.speedMmPerTick < Combat.WorldLengthMm())
			AddEffect("projectile_impact", Shot.lane, Shot.positionMm + Shot.speedMmPerTick);
	}
	for (const Combatant& Unit : Combat.Combatants())
	{
		const auto Before = HealthBefore.find(Unit.id);
		if (Before == HealthBefore.end()) AddEffect("unit_deploy", Unit.lane, Unit.positionMm);
		else if (Unit.health < Before->second) AddEffect(Unit.IsAlive() ? "melee_hit" : "enemy_defeat", Unit.lane, Unit.positionMm);
	}
}

void FGearboundBattleState::DriveHero()
{
	if (ManualHoldTicks > 0)
	{
		--ManualHoldTicks;
		return;
	}
	const CombatSimulation& Combat = Session->Combat();
	if (Session->SpecialReady()) Session->UseHeroSpecial();
	if (Session->ElapsedTicks() % TicksPerSecond != 0) return;
	// Demo driver: follow the living enemy closest to the fortress.
	const Combatant* Target = nullptr;
	for (const Combatant& Unit : Combat.Combatants())
		if (Unit.faction == CombatFaction::Enemy && Unit.IsAlive() && (Target == nullptr || Unit.positionMm < Target->positionMm))
			Target = &Unit;
	const Combatant* Hero = Combat.Find(Session->HeroId());
	if (Target != nullptr && Hero != nullptr && Hero->IsAlive() && Hero->lane != Target->lane)
		Session->MoveHeroToLane(Target->lane);
}

bool FGearboundBattleState::CommandHeroLane(int Lane)
{
	if (bPaused || !Session || Session->Phase() != BattlePhase::Combat) return false;
	ManualHoldTicks = 5 * TicksPerSecond;
	const bool bMoved = Session->MoveHeroToLane(Lane);
	if (bMoved && Progress && !bDemo) Progress->RecordLaneCommand(NowUtcMs());
	return bMoved;
}

bool FGearboundBattleState::CommandSpecial()
{
	return !bPaused && Session && Session->UseHeroSpecial();
}

void FGearboundBattleState::AddEffect(const char* Kind, int Lane, int PositionMm)
{
	Effects.push_back({ Kind, Lane, PositionMm, 0.f });
	if (Effects.size() > 24) Effects.erase(Effects.begin(), Effects.end() - 24);
}

double FGearboundBattleState::InterpolatedPositionMm(const Combatant& Unit) const
{
	const auto Previous = PreviousPositionMm.find(Unit.id);
	if (Previous == PreviousPositionMm.end() || !Session || Session->Phase() != BattlePhase::Combat) return Unit.positionMm;
	return FMath::Lerp(static_cast<double>(Previous->second), static_cast<double>(Unit.positionMm), FMath::Clamp(Alpha(), 0.0, 1.0));
}

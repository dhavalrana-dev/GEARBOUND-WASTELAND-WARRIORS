// The Unreal mission client model (GB-087): the campaign route, a mission's workshop (shop, place, merge, sell,
// undo) and its GearboundCore::BattleSession stepped at the fixed 30 Hz tick, with in-memory campaign progress.
// Plain C++ so the reflected headers stay free of core types. The HUD only calls the command methods; balances
// change only inside the core workshop and progress ledgers.
//
// With -GearboundDemo on the command line it runs the unattended ART-B benchmark instead: a fixed board, the
// copperwash_01 waves, an automatic hero driver and a restart after each result (used for device readings).
#pragma once

#include "CoreMinimal.h"
#include "GearboundCore/BattleSession.h"
#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/MissionCheckpoint.h"
#include "GearboundCore/Progression.h"
#include "GearboundCore/Projection.h"
#include "GearboundCore/SharedData.h"
#include "GearboundCore/Wallet.h"
#include "GearboundCore/Workshop.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct FGearboundEffect
{
	/// fx_<Kind>_v001: melee_hit, projectile_impact, enemy_defeat or unit_deploy.
	std::string Kind;
	int Lane = 0;
	int PositionMm = 0;
	float AgeSeconds = 0;

	static constexpr float LifetimeSeconds = 0.3f;
	float Progress() const { return FMath::Clamp(AgeSeconds / LifetimeSeconds, 0.f, 1.f); }
};

enum class EGearboundScreen
{
	Campaign,
	Mission,
};

/// A campaign route node and the waves it plays (shared/missions/campaign_route.json).
struct FGearboundLevel
{
	std::string Id;
	std::vector<gearbound::core::WaveDefinition> Waves;
};

struct FGearboundBattleState
{
	static constexpr int TicksPerSecond = 30;
	static constexpr int WorldLengthMm = 10000;

	std::vector<gearbound::core::GearDefinition> Gears;
	gearbound::core::WorkshopRules Rules;
	gearbound::core::CombatRules CombatRules;
	/// The benchmark mission's waves (copperwash_01), used by the demo.
	std::vector<gearbound::core::WaveDefinition> Waves;
	std::string MissionId;
	/// Lane projection from shared/art/projection.json, the same contract Flutter uses.
	gearbound::core::LaneProjection Projection;
	std::unique_ptr<gearbound::core::BattleSession> Session;

	bool bDemo = false;
	/// Set before Load for tests: the campaign starts fresh in memory, and no save slot or checkpoint is read or written.
	bool bInMemoryOnly = false;
	/// Set for tests: the workshop seed of every mission started (otherwise the clock picks one).
	std::optional<uint32_t> MissionSeed;
	EGearboundScreen Screen = EGearboundScreen::Campaign;
	std::vector<FGearboundLevel> Levels;
	int LevelIndex = -1;
	gearbound::core::ProgressionRules ProgressRules;
	gearbound::core::AssetRules ProgressAssets;
	/// Loaded from and written to the local save slots (core CampaignStore); in memory only in demo mode.
	std::unique_ptr<gearbound::core::CampaignProgress> Progress;
	/// Folder of the two save slots: Saved/SaveGames/Campaign, or Saved/SaveGames/Autoplay under -GearboundAutoplay.
	FString SaveDir;
	/// The last written slot sequence; each write uses the next one.
	int64_t SaveSequence = 0;
	/// Set when a slot holds a newer save version: nothing is written this session.
	bool bSaveBlocked = false;
	/// How the save loaded ("fresh", "primary", "backup") and any corrupt slots, for the log.
	FString SaveLoadNote;
	std::optional<gearbound::core::MissionCheckpoint> Checkpoint;
	/// Saves a wave-boundary checkpoint of the current mission (never mid-wave), or clears it.
	void SaveCheckpoint(bool bAtIntermission, int WaveIndex);
	void ClearCheckpoint();
	/// Writes Text to a file in SaveDir through a temporary file and a move.
	bool WriteSaveFile(const FString& Name, const FString& Text) const;
	/// Writes the progress to the backup slot, then the primary slot. False when blocked, in demo mode or on an I/O error.
	bool PersistProgress();
	gearbound::core::WorkshopData WorkshopSetup;
	std::unique_ptr<gearbound::core::WorkshopController> Workshop;
	/// Network of the board on screen: the workshop's while building, the session's during a wave.
	gearbound::core::GearNetworkResult DisplayNetwork;
	/// The last workshop or mission message for the HUD; empty when there is nothing to say.
	FString Notice;
	/// Stars from the finished mission (0 for a defeat), valid once the result is recorded.
	int ResultStars = 0;
	/// Ledger grants this mission paid (first clear, contracts, weekly bonuses), read from the wallet ledger at the
	/// result, so the result screen shows only what was actually granted. Battle scrap is spent in the mission
	/// and is never shown as a reward.
	struct FGrant
	{
		FString Asset;
		FString Source;
		int64 Amount = 0;
	};
	TArray<FGrant> ResultGrants;

	/// Seconds of simulation not yet stepped; also the interpolation alpha between the last two ticks.
	double Remainder = 0;
	/// Positions before the last tick, for interpolating movement between 30 Hz ticks.
	std::map<int, int> PreviousPositionMm;
	std::vector<FGearboundEffect> Effects;
	/// Real seconds spent in the current preparation, intermission or result screen (demo pacing).
	double PhaseSeconds = 0;
	int Attempt = 0;
	/// Ticks left before the demo driver steers the hero again after a player lane command.
	int ManualHoldTicks = 0;

	/// Loads shared data from RuntimeData/shared. False with an error when a file is missing or invalid.
	bool Load(std::string& Error);
	/// Demo only: starts a fresh session on the benchmark board.
	bool Restart(std::string& Error);
	/// Advances real time: steps ticks at 30 Hz during combat, records effects and handles wave and mission ends.
	void Advance(double DeltaSeconds);

	// Campaign.
	bool IsUnlocked(int Index) const { return Progress && Progress->IsUnlocked(Index); }
	int BestStars(int Index) const;
	/// Opens the workshop for a route node; false (with a notice) when it is locked or fails to build. Starting a
	/// node while a mission checkpoint is waiting abandons that mission first, as in the Flutter campaign hub.
	bool StartMission(int Index);
	/// Leaves the mission for the campaign. Leaving after the first wave started counts as an abandon and clears the checkpoint.
	void ReturnToCampaign();
	/// The interrupted mission saved at the last wave boundary, if any (Saved/SaveGames/.../mission.json).
	const std::optional<gearbound::core::MissionCheckpoint>& PendingCheckpoint() const { return Checkpoint; }
	/// Reopens the interrupted mission: the rebuild phase after a cleared wave, or the wave that was in progress
	/// restarted on its locked board. False (and the checkpoint is dropped) when it no longer fits the shared data.
	bool ResumeMission();
	/// Ends the interrupted mission without playing it: it counts as an abandon; nothing else is lost.
	void AbandonCheckpoint();

	// Campaign rewards the player claims (Flutter _RewardsCard, _EventCard and the weekly chest): every claim is
	// paid by the core progress through the wallet ledger with an idempotency key, then saved.
	enum class EClaim
	{
		/// Supply Log: one reward per day.
		Login,
		/// The next unopened star chest.
		StarChest,
		/// The lowest unclaimed Scrapstorm tier.
		EventTier,
		/// Weekly completion chest, once every weekly contract is done.
		WeeklyChest,
	};
	static constexpr int ClaimCount = 4;
	struct FClaimRow
	{
		FString Label;
		bool bReady = false;
	};
	FClaimRow ClaimRow(EClaim Claim);
	/// Pays the claim, saves and sets a notice; false when it is not ready.
	bool ClaimReward(EClaim Claim);
	/// "+3 SCRAP", "+1 VANGUARD DROP" (Dart describeReward).
	static FString DescribeReward(const gearbound::core::RewardBundle& Reward);

	// Pause menu (Flutter _PausePanel): opened from MAP during a mission, after a mid-wave resume and when the app
	// is sent to the background in combat. While paused no tick runs and no command is accepted.
	bool bPaused = false;
	/// The pause menu is asking to confirm an abandon.
	bool bConfirmAbandon = false;
	/// A wave has run and the mission has no result: combat or an intermission (Flutter _missionActive).
	bool MissionActive() const;
	/// Opens the pause menu; false when no mission is active.
	bool Pause();
	/// Pauses only during combat, for the app losing focus (Flutter onAppBackgrounded).
	void PauseIfCombat();
	void ResumePlay();
	/// Leaves through the pause menu: counts as an abandon and clears the checkpoint.
	void AbandonMission();
	bool RetryMission() { return StartMission(LevelIndex); }

	// Opening soldiers (Flutter _deployOpeningSoldiers): at wave 1 the Overclock Streak sends one free soldier per
	// level, and an equipped Vanguard Drop (one booster, spent at wave start) one per lane.
	/// The player's choice for this mission's wave 1; off for every new mission.
	bool bUseVanguard = false;
	int64 VanguardOwned() const;
	int64 WinStreak() const { return Progress ? Progress->Save().winStreak : 0; }
	/// False under the weekly rule that bans Vanguard.
	bool VanguardAllowed();
	/// Flips the choice; refused after wave 1 starts, without a booster or under the weekly ban.
	bool ToggleVanguard();
	/// Soldiers deployed at this mission's wave 1 (0 before it starts).
	int OpeningSoldiers() const { return static_cast<int>(OpeningLanes.size()); }

	// Workshop, while building (preparation or intermission).
	bool CanEdit() const;
	gearbound::core::WorkshopAction Buy(int Slot) { return Report(Workshop ? Workshop->Buy(Slot) : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction ToggleHold(int Slot) { return Report(Workshop ? Workshop->ToggleHold(Slot) : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction Reroll() { return Report(Workshop ? Workshop->Reroll() : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction TapCell(int X, int Y) { return Report(Workshop ? Workshop->TapCell(X, Y) : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction DropCell(int FromX, int FromY, int ToX, int ToY)
	{
		return Report(Workshop ? Workshop->Drop({FromX, FromY}, {ToX, ToY}) : gearbound::core::WorkshopAction::Locked);
	}
	gearbound::core::WorkshopAction SellSelected() { return Report(Workshop ? Workshop->SellSelected() : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction Undo() { return Report(Workshop ? Workshop->Undo() : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction CancelHand() { return Report(Workshop ? Workshop->CancelHand() : gearbound::core::WorkshopAction::Locked); }
	gearbound::core::WorkshopAction RotateSelected() { return Report(Workshop ? Workshop->RotateSelectedClockwise() : gearbound::core::WorkshopAction::Locked); }
	/// Locks the workshop, hands its board to the session and starts the next wave.
	bool StartWave();
	/// The board on screen: the workshop's while building, otherwise the session's.
	const gearbound::core::GearBoard* DisplayBoard() const;

	/// Player commands from the HUD. Both go through the session's own validation.
	bool CommandHeroLane(int Lane);
	bool CommandSpecial();

	double Alpha() const { return Remainder * TicksPerSecond; }
	double InterpolatedPositionMm(const gearbound::core::Combatant& Unit) const;

private:
	void StepTick();
	void DriveHero();
	void AddEffect(const char* Kind, int Lane, int PositionMm);
	void ResetPresentation();
	/// Sets the notice for a workshop action and returns it.
	gearbound::core::WorkshopAction Report(gearbound::core::WorkshopAction Action);
	void RefreshDisplayNetwork();
	void HandlePhaseChanges();

	/// Lanes of this mission's opening soldiers, kept so a restarted wave 1 redeploys the same ones.
	std::vector<int> OpeningLanes;
	/// A Vanguard Drop was spent on this mission (a weekly rule bonus can require that it was not).
	bool bUsedVanguard = false;
	void DeployOpeningSoldiers(const std::vector<int>& Lanes);
	int IntermissionsHandled = 0;
	/// Powered gears when the first wave started; carried by checkpoints for the victory record.
	int PoweredGearCount = 0;
	/// Wallet sequence when this mission (or its resume) began; ledger entries numbered after it are this
	/// mission's grants (the ledger keeps its newest 500 entries, so positions are not stable).
	int64_t MissionWalletSequence = 0;
	void CollectResultGrants();
	bool bResultRecorded = false;
	bool bWaveStarted = false;
};

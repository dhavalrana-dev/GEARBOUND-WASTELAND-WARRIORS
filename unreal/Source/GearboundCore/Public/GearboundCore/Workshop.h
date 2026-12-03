// Preparation-phase workshop for one mission attempt, ported from unity/Assets/Game/Workshop/WorkshopController.cs
// (same rules as flutter/lib/features/workshop/workshop_controller.dart). Checked step by step by
// shared/test-fixtures/workshop_cases.json, including checkpoints that each engine must save and resume identically.
// Battle scrap is a mission-scoped wallet that is never saved with the campaign; every spend and refund goes
// through the ledger. Buys and rerolls are not undoable: Cancel refunds an unplaced buy.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/GearShop.h"
#include "GearboundCore/SeededRandom.h"
#include "GearboundCore/SharedData.h"
#include "GearboundCore/SharedJson.h"
#include "GearboundCore/Wallet.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API StarterGear
	{
		std::string definitionId;
		int x = 0;
		int y = 0;
	};

	/// Workshop tuning from shared/configs/gear_rules.json ("merge" and "workshop").
	struct GEARBOUNDCORE_API WorkshopRules
	{
		int maxTier = 1;
		std::vector<int> intervalPercentByTier;
		std::vector<int> outputLaneByRow;
		std::vector<StarterGear> starterGears;
		std::vector<std::string> shopCategories;

		static bool Load(std::string_view gearRulesJson, WorkshopRules& out, std::string& error);

		/// Output interval for a gear tier: base x percent / 100, rounded up.
		int IntervalFor(int baseIntervalTicks, int tier) const { return (baseIntervalTicks * intervalPercentByTier[tier - 1] + 99) / 100; }
		int LaneForRow(int row) const { return outputLaneByRow[row]; }
	};

	enum class WorkshopAction
	{
		Ok, Locked, NoOffer, HandFull, InsufficientScrap, Occupied, NothingToPlace,
		NotMergeable, MaxTier, CannotSellCore, NothingSelected, NothingToUndo, AllHeld,
	};

	/// camelCase name used by the shared fixtures ("ok", "insufficientScrap", ...).
	GEARBOUNDCORE_API std::string_view WorkshopActionName(WorkshopAction action);

	/// What would happen if a gear were placed or moved to a cell.
	struct GEARBOUNDCORE_API PlacementPreview
	{
		/// False when the cell is occupied by a gear that cannot merge.
		bool valid = false;
		std::optional<NetworkState> state;
		/// Effective output interval after boosters; 0 for non-output gears.
		int intervalTicks = 0;
		std::optional<int> lane;
	};

	using Cell = std::pair<int, int>;

	/// Supplies the ledger timestamp (UTC ISO-8601 with milliseconds) for each wallet transaction.
	using WorkshopClock = std::function<std::string()>;

	struct GEARBOUNDCORE_API WorkshopData
	{
		std::vector<GearDefinition> catalog;
		ShopConfig shop;
		WorkshopRules rules;
	};

	class GEARBOUNDCORE_API WorkshopController
	{
	public:
		static constexpr const char* BattleScrap = "battle_scrap";

		/// The mission wallet caps battle scrap like the Dart default asset rules.
		static AssetRules MissionAssetRules();

		/// Starts a mission workshop: places the starter gears, grants the starting scrap and rolls the first offers.
		/// Returns false when a starter gear is unknown or cannot be placed.
		static bool Create(WorkshopData data, uint32_t seed, WorkshopClock clock, WorkshopController& out, std::string& error);

		/// Rebuilds a controller from ToJson output (or Flutter's toJson) at a wave boundary. Starter gears are not
		/// placed again; the board comes from the caller. Selection and undo history are not saved, and a checkpoint
		/// without "held" restores with no holds.
		static bool Restore(GearBoard board, WorkshopData data, const JsonValue& json, WorkshopClock clock, WorkshopController& out, std::string& error);

		/// Checkpoint state in the Flutter toJson format.
		JsonValue ToJson() const;

		const GearBoard& Board() const { return board; }
		const Wallet& MissionWallet() const { return wallet; }
		const SeededRandom& Random() const { return rng; }
		const std::vector<ShopOffer>& Offers() const { return offers; }
		/// Offers the player is holding: a reroll and a new wave's shop keep them.
		const std::vector<bool>& Held() const { return held; }
		int RerollsTaken() const { return rerollsTaken; }
		/// Merges made this mission; undo restores it and checkpoints carry it.
		int MergesThisMission() const { return mergesThisMission; }
		bool IsLocked() const { return locked; }
		/// Definition ID bought but not yet placed.
		const std::optional<std::string>& Hand() const { return hand; }
		const std::optional<Cell>& Selected() const { return selected; }
		bool CanUndo() const { return !locked && !undo.empty(); }
		int BattleScrapBalance() const { return static_cast<int>(wallet.Balance(BattleScrap)); }
		int RerollPrice() const { return RerollCost(data.shop, rerollsTaken); }
		/// True when every slot is held, so a reroll could not change anything.
		bool AllHeld() const;
		/// Battle scrap returned when selling the selected gear: the refund share of every tier-1 copy merged into it.
		int SelectedSellValue() const;
		const GearDefinition* Definition(const std::string& id) const;

		WorkshopAction Buy(int slot);
		/// Holds or releases an offer. Free; a held offer survives rerolls and the next wave's shop until bought or released.
		WorkshopAction ToggleHold(int slot);
		/// Undoes an unplaced purchase for a full refund.
		WorkshopAction CancelHand();
		WorkshopAction Reroll();
		/// Places the gear in hand, selects or deselects a gear, or merges the selected gear into a matching one.
		WorkshopAction TapCell(int x, int y);
		WorkshopAction SellSelected();
		/// Rotates the selected gear one quarter-turn clockwise. The edit can be undone.
		WorkshopAction RotateSelectedClockwise();
		/// Called when the wave starts; returns any unplaced purchase as scrap.
		void Lock();
		/// Reopens the workshop between waves: pays the cleared wave's reward once per wave number, resets the reroll
		/// price and rolls fresh offers around any held ones. The board is kept as built.
		WorkshopAction BeginIntermission(int clearedWave, int rewardScrap);
		/// Moves a dragged gear to an empty cell, merges it into an identical gear, or refuses.
		WorkshopAction Drop(Cell from, Cell to);
		/// Reverts the most recent place, move, merge or sell.
		WorkshopAction Undo();
		/// Network outcome of putting the hand gear, or the gear at from, on (x, y), computed on a copy of the board.
		PlacementPreview PreviewAt(int x, int y, std::optional<Cell> from = std::nullopt) const;

	private:
		struct UndoEntry
		{
			std::vector<GearNode> board;
			std::optional<std::string> hand;
			int scrapGained = 0;
			int mergeCount = 0;
		};

		void PushUndo(int scrapGained = 0);
		void Place(const GearNode& node);
		GearNode Moved(const GearNode& node, int x, int y) const;
		GearNode NewNode(const GearDefinition& gear, int x, int y, int tier);
		void RollOffers();
		bool Spend(int amount, const std::string& type, const std::string& reference);
		void Grant(int amount, const std::string& type, const std::string& reference);
		std::string Now() const { return clock ? clock() : std::string(); }

		WorkshopData data;
		GearBoard board;
		Wallet wallet{ MissionAssetRules(), "mission" };
		SeededRandom rng;
		WorkshopClock clock;
		uint32_t seed = 0;
		std::vector<ShopOffer> offers;
		std::vector<bool> held;
		std::vector<UndoEntry> undo;
		std::optional<std::string> hand;
		std::optional<Cell> selected;
		int rerollsTaken = 0;
		int mergesThisMission = 0;
		bool locked = false;
		int nextGearNumber = 1;
		int nextTxn = 1;
	};
}

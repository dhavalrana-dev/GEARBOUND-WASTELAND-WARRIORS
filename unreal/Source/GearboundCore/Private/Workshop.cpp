#include "GearboundCore/Workshop.h"

#include <algorithm>
#include <unordered_set>

namespace gearbound::core
{
	std::string_view WorkshopActionName(WorkshopAction action)
	{
		switch (action)
		{
		case WorkshopAction::Ok: return "ok";
		case WorkshopAction::Locked: return "locked";
		case WorkshopAction::NoOffer: return "noOffer";
		case WorkshopAction::HandFull: return "handFull";
		case WorkshopAction::InsufficientScrap: return "insufficientScrap";
		case WorkshopAction::Occupied: return "occupied";
		case WorkshopAction::NothingToPlace: return "nothingToPlace";
		case WorkshopAction::NotMergeable: return "notMergeable";
		case WorkshopAction::MaxTier: return "maxTier";
		case WorkshopAction::CannotSellCore: return "cannotSellCore";
		case WorkshopAction::NothingSelected: return "nothingSelected";
		case WorkshopAction::NothingToUndo: return "nothingToUndo";
		case WorkshopAction::AllHeld: return "allHeld";
		}
		return "unknown";
	}

	bool WorkshopRules::Load(std::string_view gearRulesJson, WorkshopRules& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(gearRulesJson, root, error)) { error = "gear_rules: " + error; return false; }
		JsonReader reader;
		const JsonValue& merge = reader.Obj(root, "merge", "merge");
		const JsonValue& workshop = reader.Obj(root, "workshop", "workshop");
		WorkshopRules rules;
		rules.maxTier = reader.Int(merge, "maxTier");
		for (const JsonValue& v : reader.Arr(merge, "intervalPercentByTier")) rules.intervalPercentByTier.push_back(static_cast<int>(v.integer));
		for (const JsonValue& v : reader.Arr(workshop, "outputLaneByRow")) rules.outputLaneByRow.push_back(static_cast<int>(v.integer));
		for (const JsonValue& item : reader.Arr(workshop, "starterGears"))
		{
			const JsonValue& g = reader.Obj(item, "starterGear");
			rules.starterGears.push_back({ reader.Str(g, "definitionId"), reader.Int(g, "x"), reader.Int(g, "y") });
		}
		for (const JsonValue& v : reader.Arr(workshop, "shopCategories"))
			if (v.type == JsonValue::Type::String) rules.shopCategories.push_back(v.string);
		if (reader.Ok() && (rules.maxTier < 1 || static_cast<int>(rules.intervalPercentByTier.size()) < rules.maxTier))
			reader.Fail("merge.intervalPercentByTier must cover every tier up to maxTier.");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(rules);
		return true;
	}

	AssetRules WorkshopController::MissionAssetRules()
	{
		AssetRules rules;
		rules.currencyMax[BattleScrap] = 100000;
		return rules;
	}

	bool WorkshopController::Create(WorkshopData inData, uint32_t inSeed, WorkshopClock inClock, WorkshopController& out, std::string& error)
	{
		WorkshopController w;
		w.data = std::move(inData);
		w.clock = std::move(inClock);
		w.seed = inSeed;
		w.rng = SeededRandom(SeededRandom::MixSeed32(inSeed));
		for (const StarterGear& starter : w.data.rules.starterGears)
		{
			const GearDefinition* gear = w.Definition(starter.definitionId);
			if (gear == nullptr) { error = "Unknown starter gear '" + starter.definitionId + "'."; return false; }
			if (!w.board.TryPlace(w.NewNode(*gear, starter.x, starter.y, 1), error))
			{
				error = "Starter gear could not be placed: " + error;
				return false;
			}
		}
		TxnRequest start;
		start.idempotencyKey = "mission_start";
		start.type = "grant";
		start.source = "mission_start";
		start.deltas.push_back({ BattleScrap, w.data.shop.startingScrap });
		w.wallet.Apply(start, w.Now());
		w.RollOffers();
		out = std::move(w);
		return true;
	}

	bool WorkshopController::Restore(GearBoard inBoard, WorkshopData inData, const JsonValue& json, WorkshopClock inClock, WorkshopController& out, std::string& error)
	{
		JsonReader reader;
		WorkshopController w;
		w.data = std::move(inData);
		w.board = std::move(inBoard);
		w.clock = std::move(inClock);
		const int64_t seed = reader.Long(json, "seed");
		const int64_t rngState = reader.Long(json, "rngState");
		const int rngDraws = reader.Int(json, "rngDraws");
		w.wallet = Wallet::FromJson(reader.Obj(json, "wallet", "wallet"), MissionAssetRules());
		for (const JsonValue& offer : reader.Arr(json, "offers"))
			w.offers.push_back(offer.type == JsonValue::Type::String ? ShopOffer(offer.string) : std::nullopt);
		if (const JsonValue* holds = json.Find("held"); holds != nullptr && holds->IsArray())
			for (const JsonValue& h : holds->items) w.held.push_back(h.type == JsonValue::Type::Bool && h.boolean);
		else w.held.assign(w.offers.size(), false);
		w.rerollsTaken = reader.Int(json, "rerollsTaken");
		w.locked = reader.Bool(json, "locked");
		if (const JsonValue* handId = json.Find("hand"); handId != nullptr && handId->type == JsonValue::Type::String)
		{
			if (w.Definition(handId->string) == nullptr) reader.Fail("Checkpoint hand '" + handId->string + "' is not in the catalog.");
			w.hand = handId->string;
		}
		w.nextGearNumber = reader.Int(json, "nextGearNumber");
		w.nextTxn = reader.Int(json, "nextTxn");
		// Checkpoints written before the merge counter restore with zero merges.
		if (const JsonValue* merges = json.Find("mergesThisMission"); merges != nullptr && merges->type == JsonValue::Type::Integer)
			w.mergesThisMission = static_cast<int>(std::max<int64_t>(0, std::min<int64_t>(100000, merges->integer)));
		if (reader.Ok() && (seed < 0 || seed > UINT32_MAX || rngState <= 0 || rngState > UINT32_MAX)) reader.Fail("Checkpoint seed or RNG state is out of range.");
		if (reader.Ok() && !SeededRandom::FromState(static_cast<uint32_t>(rngState), rngDraws, w.rng)) reader.Fail("Checkpoint RNG state is invalid.");
		if (!reader.Ok()) { error = reader.Error(); return false; }
		w.seed = static_cast<uint32_t>(seed);
		out = std::move(w);
		return true;
	}

	JsonValue WorkshopController::ToJson() const
	{
		JsonValue offerList = JsonValue::MakeArray();
		for (const ShopOffer& offer : offers) offerList.Push(offer.has_value() ? JsonValue::Str(*offer) : JsonValue::Null());
		JsonValue heldList = JsonValue::MakeArray();
		for (const bool h : held) heldList.Push(JsonValue::Boolean(h));
		JsonValue json = JsonValue::MakeObject();
		json.Set("seed", JsonValue::Int(seed))
			.Set("rngState", JsonValue::Int(rng.State()))
			.Set("rngDraws", JsonValue::Int(rng.Draws()))
			.Set("wallet", wallet.ToJson())
			.Set("offers", std::move(offerList))
			.Set("held", std::move(heldList))
			.Set("rerollsTaken", JsonValue::Int(rerollsTaken))
			.Set("locked", JsonValue::Boolean(locked))
			.Set("hand", hand.has_value() ? JsonValue::Str(*hand) : JsonValue::Null())
			.Set("nextGearNumber", JsonValue::Int(nextGearNumber))
			.Set("nextTxn", JsonValue::Int(nextTxn))
			.Set("mergesThisMission", JsonValue::Int(mergesThisMission));
		return json;
	}

	const GearDefinition* WorkshopController::Definition(const std::string& id) const
	{
		for (const GearDefinition& gear : data.catalog)
			if (gear.id == id) return &gear;
		return nullptr;
	}

	bool WorkshopController::AllHeld() const
	{
		return !held.empty() && std::all_of(held.begin(), held.end(), [](bool h) { return h; });
	}

	int WorkshopController::SelectedSellValue() const
	{
		const GearNode* node = selected.has_value() ? board.At(selected->first, selected->second) : nullptr;
		if (node == nullptr) return 0;
		const GearDefinition* gear = Definition(node->definitionId);
		return gear == nullptr ? 0 : SellValue(data.shop, *gear) * (1 << (node->tier - 1));
	}

	WorkshopAction WorkshopController::Buy(int slot)
	{
		if (locked) return WorkshopAction::Locked;
		if (hand.has_value()) return WorkshopAction::HandFull;
		if (slot < 0 || slot >= static_cast<int>(offers.size()) || !offers[slot].has_value()) return WorkshopAction::NoOffer;
		const std::string id = *offers[slot];
		const GearDefinition* gear = Definition(id);
		if (gear == nullptr) return WorkshopAction::NoOffer;
		if (!Spend(gear->cost, "buy", id)) return WorkshopAction::InsufficientScrap;
		hand = id;
		selected.reset();
		offers[slot].reset();
		held[slot] = false;
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::ToggleHold(int slot)
	{
		if (locked) return WorkshopAction::Locked;
		if (slot < 0 || slot >= static_cast<int>(offers.size()) || !offers[slot].has_value()) return WorkshopAction::NoOffer;
		held[slot] = !held[slot];
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::CancelHand()
	{
		if (!hand.has_value()) return WorkshopAction::NothingToPlace;
		const GearDefinition* gear = Definition(*hand);
		Grant(gear == nullptr ? 0 : gear->cost, "undo_buy", *hand);
		hand.reset();
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::Reroll()
	{
		if (locked) return WorkshopAction::Locked;
		if (AllHeld()) return WorkshopAction::AllHeld;
		if (!Spend(RerollPrice(), "reroll", "shop")) return WorkshopAction::InsufficientScrap;
		++rerollsTaken;
		RollOffers();
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::TapCell(int x, int y)
	{
		if (locked) return WorkshopAction::Locked;
		if (x < 0 || y < 0 || x >= board.Width() || y >= board.Height()) return WorkshopAction::Occupied;
		const GearNode* node = board.At(x, y);
		if (hand.has_value())
		{
			if (node != nullptr) return WorkshopAction::Occupied;
			PushUndo();
			Place(NewNode(*Definition(*hand), x, y, 1));
			hand.reset();
			return WorkshopAction::Ok;
		}
		if (node == nullptr || node->kind == GearKind::Core)
		{
			selected.reset();
			return node == nullptr ? WorkshopAction::NothingSelected : WorkshopAction::Ok;
		}
		const std::optional<Cell> current = selected;
		if (!current.has_value() || (current->first == x && current->second == y))
		{
			if (!current.has_value()) selected = Cell(x, y);
			else selected.reset();
			return WorkshopAction::Ok;
		}
		const GearNode* other = board.At(current->first, current->second);
		if (other->definitionId != node->definitionId || other->tier != node->tier)
		{
			selected = Cell(x, y);
			return WorkshopAction::NotMergeable;
		}
		if (node->tier >= data.rules.maxTier) return WorkshopAction::MaxTier;
		const GearDefinition* definition = Definition(node->definitionId);
		const int nextInterval = definition == nullptr || definition->baseIntervalTicks == 0 ? 0
			: data.rules.IntervalFor(definition->baseIntervalTicks, node->tier + 1);
		PushUndo();
		// The merged gear keeps the top-left cell, so its lane still follows its row.
		GearNode merged;
		std::string error;
		if (!board.TryMerge(current->first, current->second, x, y, data.rules.maxTier, nextInterval, merged, error))
		{
			undo.pop_back();
			return WorkshopAction::NotMergeable;
		}
		++mergesThisMission;
		selected = Cell(merged.x, merged.y);
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::SellSelected()
	{
		if (locked) return WorkshopAction::Locked;
		const GearNode* node = selected.has_value() ? board.At(selected->first, selected->second) : nullptr;
		if (node == nullptr) return WorkshopAction::NothingSelected;
		if (node->kind == GearKind::Core) return WorkshopAction::CannotSellCore;
		const int refund = SelectedSellValue();
		const std::string id = node->id;
		const int x = node->x;
		const int y = node->y;
		PushUndo(refund);
		board.RemoveAt(x, y);
		if (refund > 0) Grant(refund, "sell", id);
		selected.reset();
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::RotateSelectedClockwise()
	{
		if (locked) return WorkshopAction::Locked;
		if (!selected.has_value() || board.At(selected->first, selected->second) == nullptr) return WorkshopAction::NothingSelected;
		PushUndo();
		board.At(selected->first, selected->second)->RotateClockwise();
		return WorkshopAction::Ok;
	}

	void WorkshopController::Lock()
	{
		if (hand.has_value()) CancelHand();
		selected.reset();
		undo.clear();
		locked = true;
	}

	WorkshopAction WorkshopController::BeginIntermission(int clearedWave, int rewardScrap)
	{
		if (!locked) return WorkshopAction::Ok;
		if (rewardScrap > 0)
		{
			TxnRequest reward;
			reward.idempotencyKey = "wave_reward:" + std::to_string(clearedWave);
			reward.type = "grant";
			reward.source = "wave_reward";
			reward.referenceId = "wave " + std::to_string(clearedWave);
			reward.deltas.push_back({ BattleScrap, rewardScrap });
			wallet.Apply(reward, Now());
		}
		locked = false;
		rerollsTaken = 0;
		RollOffers();
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::Drop(Cell from, Cell to)
	{
		if (locked) return WorkshopAction::Locked;
		if (hand.has_value()) return WorkshopAction::HandFull;
		const GearNode* node = board.At(from.first, from.second);
		if (node == nullptr) return WorkshopAction::NothingSelected;
		if (to.first < 0 || to.second < 0 || to.first >= board.Width() || to.second >= board.Height()) return WorkshopAction::Occupied;
		if (from == to) return WorkshopAction::Ok;
		const GearNode* target = board.At(to.first, to.second);
		if (target != nullptr)
		{
			if (target->kind == GearKind::Core) return WorkshopAction::Occupied;
			selected = from;
			return TapCell(to.first, to.second);
		}
		const GearNode moved = Moved(*node, to.first, to.second);
		PushUndo();
		board.RemoveAt(from.first, from.second);
		Place(moved);
		selected = to;
		return WorkshopAction::Ok;
	}

	WorkshopAction WorkshopController::Undo()
	{
		if (locked) return WorkshopAction::Locked;
		if (undo.empty()) return WorkshopAction::NothingToUndo;
		const UndoEntry& entry = undo.back();
		if (entry.hand.has_value() && hand.has_value()) return WorkshopAction::HandFull;
		if (entry.scrapGained > BattleScrapBalance()) return WorkshopAction::InsufficientScrap;
		if (entry.scrapGained > 0 && !Spend(entry.scrapGained, "undo_sell", "undo")) return WorkshopAction::InsufficientScrap;
		UndoEntry restored = std::move(undo.back());
		undo.pop_back();
		board = GearBoard(board.Width(), board.Height(), board.MaxCores());
		for (const GearNode& node : restored.board) Place(Moved(node, node.x, node.y));
		if (restored.hand.has_value()) hand = restored.hand;
		mergesThisMission = restored.mergeCount;
		selected.reset();
		return WorkshopAction::Ok;
	}

	PlacementPreview WorkshopController::PreviewAt(int x, int y, std::optional<Cell> from) const
	{
		GearBoard trial(board.Width(), board.Height());
		for (const GearNode& node : board.Nodes())
		{
			if (from.has_value() && node.x == from->first && node.y == from->second) continue;
			trial.TryPlace(Moved(node, node.x, node.y));
		}
		const GearNode* moving = from.has_value() ? board.At(from->first, from->second) : nullptr;
		std::optional<GearNode> candidate;
		if (moving != nullptr) candidate = Moved(*moving, x, y);
		else if (hand.has_value())
		{
			const GearDefinition& gear = *Definition(*hand);
			GearOptions options;
			options.baseIntervalTicks = gear.baseIntervalTicks;
			options.definitionId = gear.id;
			options.outputKind = gear.OutputKind();
			options.targetLane = y >= 0 && y < static_cast<int>(data.rules.outputLaneByRow.size()) ? data.rules.LaneForRow(y) : 1;
			options.projectileDamage = gear.projectileDamage;
			options.projectileSpeedMmPerTick = gear.projectileSpeedMmPerTick;
			GearNode node;
			std::string error;
			if (MakeGear("__preview__", gear.Kind(), x, y, gear.ports, options, node, error)) candidate = node;
		}
		if (!candidate.has_value()) return {};
		if (const GearNode* occupant = trial.At(x, y))
		{
			PlacementPreview preview;
			preview.valid = occupant->definitionId == candidate->definitionId && occupant->tier == candidate->tier && occupant->tier < data.rules.maxTier;
			return preview;
		}
		trial.TryPlace(*candidate);
		PlacementPreview preview;
		preview.valid = true;
		const GearNetworkResult network = RebuildNetwork(trial);
		if (const GearNodeResult* result = network.Find(candidate->id))
		{
			preview.state = result->state;
			preview.intervalTicks = result->effectiveIntervalTicks;
		}
		if (candidate->outputKind != GearOutputKind::None) preview.lane = candidate->targetLane;
		return preview;
	}

	void WorkshopController::PushUndo(int scrapGained)
	{
		UndoEntry entry;
		for (const GearNode& node : board.Nodes()) entry.board.push_back(Moved(node, node.x, node.y));
		entry.hand = hand;
		entry.scrapGained = scrapGained;
		entry.mergeCount = mergesThisMission;
		undo.push_back(std::move(entry));
	}

	void WorkshopController::Place(const GearNode& node)
	{
		std::string error;
		board.TryPlace(node, error);
	}

	GearNode WorkshopController::Moved(const GearNode& node, int x, int y) const
	{
		GearNode moved = node;
		moved.x = x;
		moved.y = y;
		if (node.outputKind != GearOutputKind::None && y >= 0 && y < static_cast<int>(data.rules.outputLaneByRow.size()))
			moved.targetLane = data.rules.LaneForRow(y);
		return moved;
	}

	GearNode WorkshopController::NewNode(const GearDefinition& gear, int x, int y, int tier)
	{
		GearOptions options;
		options.baseIntervalTicks = gear.baseIntervalTicks == 0 ? 0 : data.rules.IntervalFor(gear.baseIntervalTicks, tier);
		options.definitionId = gear.id;
		options.tier = tier;
		options.outputKind = gear.OutputKind();
		options.targetLane = y >= 0 && y < static_cast<int>(data.rules.outputLaneByRow.size()) ? data.rules.LaneForRow(y) : 1;
		options.projectileDamage = gear.projectileDamage;
		options.projectileSpeedMmPerTick = gear.projectileSpeedMmPerTick;
		GearNode node;
		std::string error;
		MakeGear(gear.id + "#" + std::to_string(nextGearNumber++), gear.Kind(), x, y, gear.ports, options, node, error);
		return node;
	}

	void WorkshopController::RollOffers()
	{
		std::unordered_set<std::string> pool;
		for (const GearDefinition& gear : data.catalog)
			if (std::find(data.rules.shopCategories.begin(), data.rules.shopCategories.end(), gear.category) != data.rules.shopCategories.end())
				pool.insert(gear.id);
		if (static_cast<int>(held.size()) != data.shop.offerCount) held.assign(data.shop.offerCount, false);
		std::vector<ShopOffer> keep;
		const bool anyHeld = std::any_of(held.begin(), held.end(), [](bool h) { return h; });
		if (anyHeld)
		{
			keep.resize(held.size());
			for (size_t i = 0; i < held.size(); ++i)
				if (held[i] && i < offers.size()) keep[i] = offers[i];
		}
		const bool hasTransmission = std::any_of(board.Nodes().begin(), board.Nodes().end(), [](const GearNode& n) { return n.kind == GearKind::Transmission; });
		offers = RollShop(rng, data.catalog, data.shop, &pool, anyHeld ? &keep : nullptr, hasTransmission);
	}

	bool WorkshopController::Spend(int amount, const std::string& type, const std::string& reference)
	{
		if (amount <= 0) return true;
		TxnRequest request;
		request.idempotencyKey = type + ":" + std::to_string(nextTxn++);
		request.type = "spend";
		request.source = type;
		request.referenceId = reference;
		request.deltas.push_back({ BattleScrap, -amount });
		return wallet.Apply(request, Now()).status == TxnStatus::Applied;
	}

	void WorkshopController::Grant(int amount, const std::string& type, const std::string& reference)
	{
		TxnRequest request;
		request.idempotencyKey = type + ":" + std::to_string(nextTxn++);
		request.type = "refund";
		request.source = type;
		request.referenceId = reference;
		request.deltas.push_back({ BattleScrap, amount });
		wallet.Apply(request, Now());
	}
}

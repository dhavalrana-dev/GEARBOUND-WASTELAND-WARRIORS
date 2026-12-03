// Seeded preparation-phase shop, ported from unity/Assets/Game/Core/GearShop.cs.
// Pool = catalog minus excluded categories, filtered by unlocks and positive rarity weight, ordered by ID.
// Each unlocked slot draws once (weighted by rarity) from pool entries below the per-offer copy cap.
// If the board lacks the guaranteed category and no offer has it, the last unlocked slot becomes the
// cheapest gear of that category; the guarantee consumes no randomness.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/SeededRandom.h"
#include "GearboundCore/SharedData.h"

#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace gearbound::core
{
	/// An offer slot: a gear definition ID, or empty when the slot has nothing (bought, or no candidates).
	using ShopOffer = std::optional<std::string>;

	/// Rolls offers. unlockedIds == nullptr means every gear is unlocked; lockedOffers, when given, must hold
	/// config.offerCount slots and its non-empty slots are kept as they are.
	GEARBOUNDCORE_API std::vector<ShopOffer> RollShop(SeededRandom& rng, const std::vector<GearDefinition>& catalog, const ShopConfig& config,
		const std::unordered_set<std::string>* unlockedIds = nullptr, const std::vector<ShopOffer>* lockedOffers = nullptr,
		bool boardHasGuaranteedCategory = true);

	/// Price of the next reroll after rerollsTaken rerolls this shop.
	GEARBOUNDCORE_API int RerollCost(const ShopConfig& config, int rerollsTaken);

	/// Sale value of one tier-1 copy; rounds down.
	inline int SellValue(const ShopConfig& config, const GearDefinition& gear) { return gear.cost * config.sellRefundPercent / 100; }
}

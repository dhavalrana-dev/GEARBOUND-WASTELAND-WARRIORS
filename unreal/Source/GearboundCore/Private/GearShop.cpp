#include "GearboundCore/GearShop.h"

#include <algorithm>

namespace gearbound::core
{
	std::vector<ShopOffer> RollShop(SeededRandom& rng, const std::vector<GearDefinition>& catalog, const ShopConfig& config,
		const std::unordered_set<std::string>* unlockedIds, const std::vector<ShopOffer>* lockedOffers, bool boardHasGuaranteedCategory)
	{
		const int count = config.offerCount;
		auto locked = [&](int slot) { return lockedOffers != nullptr && slot < static_cast<int>(lockedOffers->size()) && (*lockedOffers)[slot].has_value(); };

		std::vector<const GearDefinition*> pool;
		for (const GearDefinition& gear : catalog)
		{
			const bool excluded = std::find(config.excludedCategories.begin(), config.excludedCategories.end(), gear.category) != config.excludedCategories.end();
			if (!excluded && (unlockedIds == nullptr || unlockedIds->count(gear.id) > 0) && config.WeightOf(gear.rarity) > 0) pool.push_back(&gear);
		}
		std::stable_sort(pool.begin(), pool.end(), [](const GearDefinition* a, const GearDefinition* b) { return a->id < b->id; });

		std::vector<ShopOffer> offers(count);
		for (int i = 0; i < count; ++i)
			if (locked(i)) offers[i] = (*lockedOffers)[i];

		for (int slot = 0; slot < count; ++slot)
		{
			if (locked(slot)) continue;
			std::vector<const GearDefinition*> candidates;
			int totalWeight = 0;
			for (const GearDefinition* gear : pool)
			{
				const auto copies = std::count_if(offers.begin(), offers.end(), [gear](const ShopOffer& offer) { return offer.has_value() && *offer == gear->id; });
				if (copies < config.maxCopiesPerOffer)
				{
					candidates.push_back(gear);
					totalWeight += config.WeightOf(gear->rarity);
				}
			}
			if (candidates.empty()) { offers[slot].reset(); continue; }
			int roll = rng.NextInt(totalWeight);
			for (const GearDefinition* gear : candidates)
			{
				roll -= config.WeightOf(gear->rarity);
				if (roll < 0) { offers[slot] = gear->id; break; }
			}
		}

		const std::string& category = config.guaranteedCategory;
		if (!category.empty() && !boardHasGuaranteedCategory)
		{
			const bool offered = std::any_of(offers.begin(), offers.end(), [&](const ShopOffer& offer)
			{
				if (!offer.has_value()) return false;
				const auto gear = std::find_if(catalog.begin(), catalog.end(), [&](const GearDefinition& g) { return g.id == *offer; });
				return gear != catalog.end() && gear->category == category;
			});
			if (!offered)
			{
				int lastUnlocked = -1;
				for (int i = 0; i < count; ++i)
					if (!locked(i)) lastUnlocked = i;
				const GearDefinition* option = nullptr;
				for (const GearDefinition* gear : pool)
				{
					if (gear->category != category) continue;
					if (option == nullptr || gear->cost < option->cost) option = gear;
				}
				if (lastUnlocked >= 0 && option != nullptr) offers[lastUnlocked] = option->id;
			}
		}
		return offers;
	}

	int RerollCost(const ShopConfig& config, int rerollsTaken)
	{
		return std::min(config.rerollCostCap, config.rerollBaseCost + config.rerollCostStep * std::max(0, rerollsTaken));
	}
}

// Pure ad placement rules from shared/monetization/ad_policy.json, ported from
// flutter/lib/services/ads/ad_policy.dart (and the legacy unity/Assets/Game/Economy/AdPolicy.cs).
// Checked by shared/test-fixtures/ad_policy_cases.json. These rules only decide eligibility; they never
// show an ad, and they never touch combat.
#pragma once

#include "GearboundCore/Export.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API AdDecision
	{
		bool allowed = false;
		/// eligible, context_not_allowed, no_ads_entitlement, consent_not_ready, ad_free_onboarding, session_cap,
		/// mission_spacing, time_spacing, recent_rewarded, unknown_placement, placement_disabled, daily_cap, mission_cap or cooldown.
		std::string reason;
	};

	struct GEARBOUNDCORE_API InterstitialState
	{
		std::string context;
		int nowSeconds = 0;
		int missionsCompleted = 0;
		int missionsSinceLastInterstitial = 0;
		std::optional<int> lastInterstitialSeconds;
		int interstitialsThisSession = 0;
		std::optional<int> lastRewardedSeconds;
		bool noAds = false;
		bool consentReady = false;
	};

	struct GEARBOUNDCORE_API RewardedState
	{
		int usedToday = 0;
		int usedThisMission = 0;
		std::optional<int> lastUsedSeconds;
		int nowSeconds = 0;
		bool consentReady = false;
	};

	class GEARBOUNDCORE_API AdPolicy
	{
	public:
		/// Parses ad_policy.json; false with an error for malformed data or an unknown schema version.
		static bool Load(std::string_view json, AdPolicy& out, std::string& error);

		/// Master switch from the policy file; ads ship disabled until a real provider and consent flow exist.
		bool Enabled() const { return enabled; }
		AdDecision Interstitial(const InterstitialState& state) const;
		AdDecision Rewarded(const std::string& placementId, const RewardedState& state) const;

	private:
		struct Placement
		{
			bool enabled = false;
			int dailyCap = 0;
			int perMissionCap = 0;
			int cooldownSeconds = 0;
		};

		bool enabled = false;
		std::set<std::string> allowedContexts;
		int adFreeFirstMissions = 0;
		int minMissionsBetween = 0;
		int minSecondsBetween = 0;
		int maxPerSession = 0;
		int suppressAfterRewarded = 0;
		std::map<std::string, Placement> placements;
	};
}

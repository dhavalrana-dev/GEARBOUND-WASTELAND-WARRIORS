#include "GearboundCore/AdPolicy.h"

#include "GearboundCore/SharedJson.h"

#include <utility>

namespace gearbound::core
{
	bool AdPolicy::Load(std::string_view json, AdPolicy& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(json, root, error)) { error = "ad_policy: " + error; return false; }
		JsonReader reader;
		reader.Obj(root, "ad_policy");
		if (reader.Ok() && reader.Int(root, "schemaVersion") != 1) reader.Fail("ad_policy: unsupported schemaVersion.");
		AdPolicy policy;
		policy.enabled = reader.Bool(root, "enabled");
		const JsonValue& interstitial = reader.Obj(root, "interstitial", "interstitial");
		for (const JsonValue& context : reader.Arr(interstitial, "allowedContexts"))
			if (context.type == JsonValue::Type::String) policy.allowedContexts.insert(context.string);
		policy.adFreeFirstMissions = reader.Int(interstitial, "adFreeFirstMissions");
		policy.minMissionsBetween = reader.Int(interstitial, "minMissionsBetween");
		policy.minSecondsBetween = reader.Int(interstitial, "minSecondsBetween");
		policy.maxPerSession = reader.Int(interstitial, "maxPerSession");
		policy.suppressAfterRewarded = reader.Int(interstitial, "suppressSecondsAfterRewarded");
		for (const JsonValue& item : reader.Arr(root, "rewardedPlacements"))
		{
			const JsonValue& p = reader.Obj(item, "placement");
			Placement placement;
			placement.enabled = reader.Bool(p, "enabled");
			placement.dailyCap = reader.Int(p, "dailyCap");
			placement.perMissionCap = reader.Int(p, "perMissionCap");
			placement.cooldownSeconds = reader.Int(p, "cooldownSeconds");
			const std::string id = reader.Str(p, "id");
			if (reader.Ok() && !policy.placements.emplace(id, placement).second) reader.Fail("Duplicate rewarded placement '" + id + "'.");
		}
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(policy);
		return true;
	}

	AdDecision AdPolicy::Interstitial(const InterstitialState& s) const
	{
		if (allowedContexts.count(s.context) == 0) return { false, "context_not_allowed" };
		if (s.noAds) return { false, "no_ads_entitlement" };
		if (!s.consentReady) return { false, "consent_not_ready" };
		if (s.missionsCompleted <= adFreeFirstMissions) return { false, "ad_free_onboarding" };
		if (s.interstitialsThisSession >= maxPerSession) return { false, "session_cap" };
		if (s.lastInterstitialSeconds.has_value() && s.missionsSinceLastInterstitial < minMissionsBetween) return { false, "mission_spacing" };
		if (s.lastInterstitialSeconds.has_value() && s.nowSeconds - *s.lastInterstitialSeconds < minSecondsBetween) return { false, "time_spacing" };
		if (s.lastRewardedSeconds.has_value() && s.nowSeconds - *s.lastRewardedSeconds < suppressAfterRewarded) return { false, "recent_rewarded" };
		return { true, "eligible" };
	}

	AdDecision AdPolicy::Rewarded(const std::string& placementId, const RewardedState& s) const
	{
		const auto found = placements.find(placementId);
		if (found == placements.end()) return { false, "unknown_placement" };
		const Placement& p = found->second;
		if (!p.enabled) return { false, "placement_disabled" };
		if (!s.consentReady) return { false, "consent_not_ready" };
		if (p.dailyCap > 0 && s.usedToday >= p.dailyCap) return { false, "daily_cap" };
		if (p.perMissionCap > 0 && s.usedThisMission >= p.perMissionCap) return { false, "mission_cap" };
		if (p.cooldownSeconds > 0 && s.lastUsedSeconds.has_value() && s.nowSeconds - *s.lastUsedSeconds < p.cooldownSeconds) return { false, "cooldown" };
		return { true, "eligible" };
	}
}

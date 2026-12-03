// Idempotent all-or-nothing wallet ledger, ported from flutter/lib/economy/wallet.dart (and the legacy
// unity/Assets/Game/Economy/Wallet.cs). Checked by shared/test-fixtures/reward_transaction_cases.json.
// Order of checks: duplicate, invalid, unverified premium, insufficient, overflow. Boosters clamp at their stack cap.
// Every balance change in the game goes through Apply with an idempotency key; UI code never edits balances.
#pragma once

#include "GearboundCore/Export.h"

#include "GearboundCore/SharedJson.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace gearbound::core
{
	enum class TxnStatus { Applied, Duplicate, Rejected };
	enum class TxnVerification { Local, Verified };

	GEARBOUNDCORE_API std::string_view TxnStatusName(TxnStatus status);

	struct GEARBOUNDCORE_API AssetRules
	{
		std::map<std::string, int64_t> currencyMax;
		std::set<std::string> premiumCurrencies;
		std::map<std::string, int64_t> boosterMaxStack;

		bool IsKnown(const std::string& asset) const { return currencyMax.count(asset) > 0 || boosterMaxStack.count(asset) > 0; }
	};

	/// Currency caps and premium flags from shared/economy/currencies.json, with the given booster stack caps.
	GEARBOUNDCORE_API bool LoadAssetRules(std::string_view currenciesJson, const std::map<std::string, int64_t>& boosterMaxStack, AssetRules& out, std::string& error);

	struct GEARBOUNDCORE_API TxnDelta
	{
		std::string asset;
		int64_t amount = 0;
	};

	struct GEARBOUNDCORE_API TxnRequest
	{
		std::string idempotencyKey;
		std::string type;
		std::string source;
		std::string referenceId;
		TxnVerification verification = TxnVerification::Local;
		std::vector<TxnDelta> deltas;
	};

	struct GEARBOUNDCORE_API LedgerEntry
	{
		std::string transactionId;
		std::string idempotencyKey;
		std::string profileId;
		std::string asset;
		int64_t amount = 0;
		std::string type;
		std::string source;
		std::string referenceId;
		TxnVerification verification = TxnVerification::Local;
		/// UTC ISO-8601 with milliseconds, e.g. 2026-01-01T00:00:00.000Z.
		std::string createdAtUtc;
	};

	struct GEARBOUNDCORE_API TxnResult
	{
		TxnStatus status = TxnStatus::Rejected;
		std::string reason;
		std::vector<LedgerEntry> entries;
	};

	class GEARBOUNDCORE_API Wallet
	{
	public:
		/// Ledger entries kept in the save; balances and processed keys are kept in full,
		/// so trimming old entries never re-enables a duplicate claim.
		static constexpr size_t LedgerRetention = 500;

		explicit Wallet(AssetRules inRules, std::string inProfileId = "local") : rules(std::move(inRules)), profileId(std::move(inProfileId)) {}

		const AssetRules& Rules() const { return rules; }
		const std::string& ProfileId() const { return profileId; }
		int64_t Sequence() const { return sequence; }
		int64_t Balance(const std::string& asset) const;
		/// Non-zero balances in first-credited order, as Dart keeps them.
		const std::vector<std::pair<std::string, int64_t>>& Balances() const { return balances; }
		const std::vector<LedgerEntry>& Ledger() const { return ledger; }
		bool HasProcessed(const std::string& key) const { return processed.count(key) > 0; }

		/// Records keys whose rewards were paid before the ledger existed (save migration).
		void MarkProcessed(const std::vector<std::string>& keys) { processed.insert(keys.begin(), keys.end()); }

		/// Applies a request at the given UTC ISO-8601 time.
		TxnResult Apply(const TxnRequest& request, const std::string& nowUtcIso);

		/// Same shape as Dart Wallet.toJson: profileId, sequence, balances, sorted processedKeys and the ledger.
		JsonValue ToJson() const;
		/// Reads Wallet.toJson output with Dart's defaults; non-positive balances are dropped.
		static Wallet FromJson(const JsonValue& json, AssetRules rules);

	private:
		void SetBalance(const std::string& asset, int64_t value);

		AssetRules rules;
		std::string profileId;
		int64_t sequence = 0;
		std::vector<std::pair<std::string, int64_t>> balances;
		std::vector<LedgerEntry> ledger;
		std::set<std::string> processed;
	};
}

#include "GearboundCore/Wallet.h"

#include <algorithm>
#include <utility>

namespace gearbound::core
{
	std::string_view TxnStatusName(TxnStatus status)
	{
		switch (status)
		{
		case TxnStatus::Applied: return "applied";
		case TxnStatus::Duplicate: return "duplicate";
		case TxnStatus::Rejected: return "rejected";
		}
		return "unknown";
	}

	bool LoadAssetRules(std::string_view currenciesJson, const std::map<std::string, int64_t>& boosterMaxStack, AssetRules& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(currenciesJson, root, error)) { error = "currencies: " + error; return false; }
		JsonReader reader;
		reader.Obj(root, "currencies");
		if (reader.Ok() && reader.Int(root, "schemaVersion") != 1) reader.Fail("currencies: unsupported schemaVersion.");
		AssetRules rules;
		for (const JsonValue& item : reader.Arr(root, "currencies"))
		{
			const JsonValue& currency = reader.Obj(item, "currency");
			const std::string id = reader.Str(currency, "id");
			rules.currencyMax[id] = reader.Long(currency, "max");
			if (reader.Bool(currency, "premium")) rules.premiumCurrencies.insert(id);
		}
		rules.boosterMaxStack = boosterMaxStack;
		if (!reader.Ok()) { error = reader.Error(); return false; }
		out = std::move(rules);
		return true;
	}

	int64_t Wallet::Balance(const std::string& asset) const
	{
		for (const auto& entry : balances)
			if (entry.first == asset) return entry.second;
		return 0;
	}

	void Wallet::SetBalance(const std::string& asset, int64_t value)
	{
		const auto it = std::find_if(balances.begin(), balances.end(), [&](const auto& entry) { return entry.first == asset; });
		if (value == 0)
		{
			if (it != balances.end()) balances.erase(it);
		}
		else if (it != balances.end()) it->second = value;
		else balances.emplace_back(asset, value);
	}

	TxnResult Wallet::Apply(const TxnRequest& request, const std::string& nowUtcIso)
	{
		TxnResult result;
		if (processed.count(request.idempotencyKey) > 0)
		{
			result.status = TxnStatus::Duplicate;
			for (const LedgerEntry& entry : ledger)
				if (entry.idempotencyKey == request.idempotencyKey) result.entries.push_back(entry);
			return result;
		}

		auto reject = [&result](const char* reason)
		{
			result.status = TxnStatus::Rejected;
			result.reason = reason;
			return result;
		};

		std::set<std::string> seen;
		if (request.idempotencyKey.empty() || request.deltas.empty()) return reject("invalid");
		for (const TxnDelta& delta : request.deltas)
			if (delta.amount == 0 || !rules.IsKnown(delta.asset) || !seen.insert(delta.asset).second) return reject("invalid");
		if (request.verification != TxnVerification::Verified)
			for (const TxnDelta& delta : request.deltas)
				if (delta.amount > 0 && rules.premiumCurrencies.count(delta.asset) > 0) return reject("unverified_premium");

		std::vector<std::pair<std::string, int64_t>> next;
		for (const TxnDelta& delta : request.deltas)
		{
			const int64_t total = Balance(delta.asset) + delta.amount;
			if (total < 0) return reject("insufficient");
			const auto max = rules.currencyMax.find(delta.asset);
			if (max != rules.currencyMax.end() && total > max->second) return reject("overflow");
			const auto stack = rules.boosterMaxStack.find(delta.asset);
			next.emplace_back(delta.asset, stack != rules.boosterMaxStack.end() && total > stack->second ? stack->second : total);
		}

		for (size_t i = 0; i < request.deltas.size(); ++i)
		{
			++sequence;
			LedgerEntry entry;
			entry.transactionId = "txn-" + std::to_string(sequence);
			entry.idempotencyKey = request.idempotencyKey;
			entry.profileId = profileId;
			entry.asset = request.deltas[i].asset;
			entry.amount = next[i].second - Balance(entry.asset);
			entry.type = request.type;
			entry.source = request.source;
			entry.referenceId = request.referenceId;
			entry.verification = request.verification;
			entry.createdAtUtc = nowUtcIso;
			result.entries.push_back(std::move(entry));
		}
		for (const auto& entry : next) SetBalance(entry.first, entry.second);
		processed.insert(request.idempotencyKey);
		ledger.insert(ledger.end(), result.entries.begin(), result.entries.end());
		if (ledger.size() > LedgerRetention) ledger.erase(ledger.begin(), ledger.end() - LedgerRetention);
		result.status = TxnStatus::Applied;
		return result;
	}

	JsonValue Wallet::ToJson() const
	{
		JsonValue balanceMap = JsonValue::MakeObject();
		for (const auto& entry : balances) balanceMap.Set(entry.first, JsonValue::Int(entry.second));
		JsonValue keys = JsonValue::MakeArray();
		for (const std::string& key : processed) keys.Push(JsonValue::Str(key));
		JsonValue entries = JsonValue::MakeArray();
		for (const LedgerEntry& e : ledger)
		{
			JsonValue item = JsonValue::MakeObject();
			item.Set("txn", JsonValue::Str(e.transactionId))
				.Set("key", JsonValue::Str(e.idempotencyKey))
				.Set("profile", JsonValue::Str(e.profileId))
				.Set("asset", JsonValue::Str(e.asset))
				.Set("amount", JsonValue::Int(e.amount))
				.Set("type", JsonValue::Str(e.type))
				.Set("source", JsonValue::Str(e.source))
				.Set("ref", JsonValue::Str(e.referenceId))
				.Set("verification", JsonValue::Str(e.verification == TxnVerification::Verified ? "verified" : "local"))
				.Set("at", JsonValue::Str(e.createdAtUtc));
			entries.Push(std::move(item));
		}
		JsonValue json = JsonValue::MakeObject();
		json.Set("profileId", JsonValue::Str(profileId))
			.Set("sequence", JsonValue::Int(sequence))
			.Set("balances", std::move(balanceMap))
			.Set("processedKeys", std::move(keys))
			.Set("ledger", std::move(entries));
		return json;
	}

	Wallet Wallet::FromJson(const JsonValue& json, AssetRules rules)
	{
		auto text = [](const JsonValue& obj, std::string_view key, const char* fallback)
		{
			const JsonValue* value = obj.Find(key);
			return value != nullptr && value->type == JsonValue::Type::String ? value->string : std::string(fallback);
		};
		Wallet wallet(std::move(rules), text(json, "profileId", "local"));
		if (const JsonValue* sequence = json.Find("sequence"); sequence != nullptr && sequence->type == JsonValue::Type::Integer)
			wallet.sequence = sequence->integer;
		if (const JsonValue* balances = json.Find("balances"); balances != nullptr && balances->IsObject())
			for (const auto& member : balances->members)
				if (member.second.type == JsonValue::Type::Integer && member.second.integer > 0) wallet.balances.emplace_back(member.first, member.second.integer);
		if (const JsonValue* keys = json.Find("processedKeys"); keys != nullptr && keys->IsArray())
			for (const JsonValue& key : keys->items)
				if (key.type == JsonValue::Type::String) wallet.processed.insert(key.string);
		if (const JsonValue* entries = json.Find("ledger"); entries != nullptr && entries->IsArray())
		{
			for (const JsonValue& item : entries->items)
			{
				if (!item.IsObject()) continue;
				LedgerEntry entry;
				entry.transactionId = text(item, "txn", "");
				entry.idempotencyKey = text(item, "key", "");
				entry.profileId = text(item, "profile", "");
				entry.asset = text(item, "asset", "");
				if (const JsonValue* amount = item.Find("amount"); amount != nullptr && amount->type == JsonValue::Type::Integer) entry.amount = amount->integer;
				entry.type = text(item, "type", "");
				entry.source = text(item, "source", "");
				entry.referenceId = text(item, "ref", "");
				entry.verification = text(item, "verification", "local") == "verified" ? TxnVerification::Verified : TxnVerification::Local;
				entry.createdAtUtc = text(item, "at", "");
				wallet.ledger.push_back(std::move(entry));
			}
		}
		return wallet;
	}
}

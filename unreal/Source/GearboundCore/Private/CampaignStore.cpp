#include "GearboundCore/CampaignStore.h"

#include "GearboundCore/SharedJson.h"

#include <utility>

namespace gearbound::core
{
	namespace
	{
		/// CampaignSave::FromJson reports a newer version with this prefix (CampaignSave.cpp).
		bool IsUnsupportedVersion(const std::string& error) { return error.rfind("Unsupported save version", 0) == 0; }
	}

	CampaignSlotLoad CampaignStore::Load(const std::optional<std::string>& primary, const std::optional<std::string>& backup, const AssetRules& rules)
	{
		CampaignSlotLoad result;
		const std::pair<const std::optional<std::string>*, std::pair<const char*, SaveLoadSource>> slots[] = {
			{ &primary, { PrimarySlot, SaveLoadSource::Primary } },
			{ &backup, { BackupSlot, SaveLoadSource::Backup } },
		};
		for (const auto& [text, slot] : slots)
		{
			if (!text->has_value()) continue;
			JsonValue envelope;
			std::string error;
			const JsonValue* sequence = nullptr;
			const JsonValue* body = nullptr;
			if (ParseJson(**text, envelope, error) && envelope.IsObject())
			{
				sequence = envelope.Find("sequence");
				body = envelope.Find("save");
			}
			if (sequence == nullptr || sequence->type != JsonValue::Type::Integer || body == nullptr || !body->IsObject())
			{
				result.corruptSlots.emplace_back(slot.first);
				continue;
			}
			CampaignSave save;
			if (!CampaignSave::FromJson(*body, rules, save, error))
			{
				if (IsUnsupportedVersion(error)) result.persistenceBlocked = true;
				else result.corruptSlots.emplace_back(slot.first);
				continue;
			}
			// Primary is read first and wins a tie.
			if (!result.save || sequence->integer > result.sequence)
			{
				result.save = std::move(save);
				result.sequence = sequence->integer;
				result.source = slot.second;
			}
		}
		return result;
	}

	std::string CampaignStore::Encode(int64_t sequence, const CampaignSave& save)
	{
		JsonValue envelope = JsonValue::MakeObject();
		envelope.Set("sequence", JsonValue::Int(sequence));
		envelope.Set("save", save.ToJson());
		return WriteJson(envelope);
	}
}

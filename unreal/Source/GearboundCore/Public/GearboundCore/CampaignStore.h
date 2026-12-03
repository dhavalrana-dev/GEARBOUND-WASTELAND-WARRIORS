// The local campaign save slots, ported from flutter/lib/progression/campaign_store.dart. Pure C++: the engine
// reads and writes the two slot strings; this decides which slot wins and encodes the next write.
//
// - Every save writes the backup slot first, then the primary slot, so a crash between writes leaves at least
//   one complete copy.
// - Load decodes both slots and keeps the valid one with the highest sequence.
// - A slot written by a newer save version is never overwritten: persistence is blocked for the session.
// - The slots are user-editable local files: premium balances still need verified grants (SAVE_MIGRATION.md).
#pragma once

#include "GearboundCore/CampaignSave.h"
#include "GearboundCore/Export.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gearbound::core
{
	enum class SaveLoadSource { Fresh, Primary, Backup };

	struct GEARBOUNDCORE_API CampaignSlotLoad
	{
		/// The winning save, or empty when neither slot holds a readable one.
		std::optional<CampaignSave> save;
		SaveLoadSource source = SaveLoadSource::Fresh;
		/// The winning slot's sequence; the next write uses sequence + 1.
		int64_t sequence = 0;
		/// True when a slot holds a newer save version; the caller must then never write either slot.
		bool persistenceBlocked = false;
		/// Slot names ("primary", "backup") that held unreadable data.
		std::vector<std::string> corruptSlots;
	};

	struct GEARBOUNDCORE_API CampaignStore
	{
		/// Slot file names, matching the Flutter keys gearbound.save.primary and gearbound.save.backup.
		static constexpr const char* PrimarySlot = "primary";
		static constexpr const char* BackupSlot = "backup";

		/// Chooses between the two slot texts (empty when a slot does not exist).
		static CampaignSlotLoad Load(const std::optional<std::string>& primary, const std::optional<std::string>& backup, const AssetRules& rules);

		/// The text written to both slots: {"sequence": n, "save": {...}} like the Flutter envelope.
		static std::string Encode(int64_t sequence, const CampaignSave& save);
	};
}

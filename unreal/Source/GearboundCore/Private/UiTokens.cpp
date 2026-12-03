#include "GearboundCore/UiTokens.h"

#include "GearboundCore/SharedJson.h"

namespace gearbound::core
{
	namespace
	{
		bool HexDigit(char c, int& value)
		{
			if (c >= '0' && c <= '9') value = c - '0';
			else if (c >= 'A' && c <= 'F') value = c - 'A' + 10;
			else return false;
			return true;
		}

		bool ReadIntMap(const JsonValue& doc, std::string_view key, std::map<std::string, int, std::less<>>& out, std::string& error)
		{
			const JsonValue* map = doc.Find(key);
			if (map == nullptr || !map->IsObject())
			{
				error = "ui_tokens.json: " + std::string(key) + " must be an object";
				return false;
			}
			for (const auto& [name, value] : map->members)
			{
				if (value.type != JsonValue::Type::Integer || value.integer < 0)
				{
					error = "ui_tokens.json: " + std::string(key) + "." + name + " must be a non-negative integer";
					return false;
				}
				out[name] = static_cast<int>(value.integer);
			}
			return true;
		}
	}

	bool ParseUiColor(std::string_view text, UiColor& color)
	{
		if ((text.size() != 7 && text.size() != 9) || text[0] != '#') return false;
		uint8_t bytes[4] = { 0, 0, 0, 255 };
		for (size_t i = 0; i + 1 < text.size(); i += 2)
		{
			int high = 0;
			int low = 0;
			if (!HexDigit(text[i + 1], high) || !HexDigit(text[i + 2], low)) return false;
			bytes[i / 2] = static_cast<uint8_t>(high * 16 + low);
		}
		color = { bytes[0], bytes[1], bytes[2], bytes[3] };
		return true;
	}

	const std::vector<std::string>& UiTokens::RequiredColors()
	{
		static const std::vector<std::string> names = {
			"hud.topBar", "hud.column", "hud.textPrimary", "hud.textMuted", "hud.textCurrency", "hud.textHero",
			"hud.textShadow", "hud.heroHealth", "hud.heroSp", "hud.buttonIdle", "hud.buttonSelected", "hud.buttonSpecial",
			"board.frame", "board.cell", "board.linkPowered", "board.linkIdle",
			"battle.barBack", "battle.barAlly", "battle.barHero", "battle.barEnemy", "battle.stunTint", "battle.projectile",
		};
		return names;
	}

	bool UiTokens::Load(std::string_view json, UiTokens& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(json, root, error)) return false;
		JsonReader reader;
		const JsonValue& doc = reader.Obj(root, "ui_tokens.json");
		UiTokens result;
		if (reader.Ok() && reader.Int(doc, "schemaVersion") != 1) reader.Fail("ui_tokens.json: unsupported schemaVersion");
		result.status = reader.Str(doc, "status");
		result.referenceColumnWidth = reader.Int(doc, "referenceColumnWidth");
		const JsonValue& touch = reader.Obj(doc, "touch", "ui_tokens.json touch");
		result.minTargetDp = reader.Int(touch, "minTargetDp");
		result.minGapDp = reader.Int(touch, "minGapDp");
		const JsonValue& buttons = reader.Obj(doc, "buttonStates", "ui_tokens.json buttonStates");
		result.pressedOffset = reader.Int(buttons, "pressedOffset");
		result.disabledOpacityPercent = reader.Int(buttons, "disabledOpacityPercent");
		const JsonValue& colors = reader.Obj(doc, "colors", "ui_tokens.json colors");
		if (!reader.Ok())
		{
			error = reader.Error();
			return false;
		}
		if (result.referenceColumnWidth < 1)
		{
			error = "ui_tokens.json: referenceColumnWidth must be positive";
			return false;
		}
		for (const auto& [name, value] : colors.members)
		{
			UiColor color;
			if (value.type != JsonValue::Type::String || !ParseUiColor(value.string, color))
			{
				error = "ui_tokens.json: colors." + name + " must be #RRGGBB or #RRGGBBAA";
				return false;
			}
			result.colors[name] = color;
		}
		for (const std::string& name : RequiredColors())
		{
			if (!result.HasColor(name))
			{
				error = "ui_tokens.json: missing color " + name;
				return false;
			}
		}
		if (!ReadIntMap(doc, "typeScale", result.typeScale, error) || !ReadIntMap(doc, "spacing", result.spacing, error)
			|| !ReadIntMap(doc, "chamfer", result.chamfer, error))
			return false;
		for (const char* name : { "title", "body", "label", "minimum" })
		{
			if (result.TypeSize(name) < 1)
			{
				error = std::string("ui_tokens.json: missing typeScale.") + name;
				return false;
			}
		}
		out = std::move(result);
		return true;
	}

	UiColor UiTokens::Color(std::string_view name) const
	{
		const auto found = colors.find(name);
		return found == colors.end() ? UiColor{ 255, 0, 255, 255 } : found->second;
	}

	int UiTokens::TypeSize(std::string_view name) const
	{
		const auto found = typeScale.find(name);
		return found == typeScale.end() ? 0 : found->second;
	}

	int UiTokens::Spacing(std::string_view name) const
	{
		const auto found = spacing.find(name);
		return found == spacing.end() ? 0 : found->second;
	}
}

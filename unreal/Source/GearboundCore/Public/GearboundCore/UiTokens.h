// UI tokens from shared/art/ui_tokens.json (UI_UX_SPECIFICATION.md §9): colors, the type scale, spacing,
// touch targets, chamfers and button states. Flutter generates constants from the same file
// (flutter/tool/ui_tokens.dart), so both engines draw from one set of values.
#pragma once

#include "GearboundCore/Export.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API UiColor
	{
		uint8_t r = 0;
		uint8_t g = 0;
		uint8_t b = 0;
		uint8_t a = 255;
	};

	/// Parses "#RRGGBB" or "#RRGGBBAA" with upper-case hex digits; false otherwise.
	GEARBOUNDCORE_API bool ParseUiColor(std::string_view text, UiColor& color);

	class GEARBOUNDCORE_API UiTokens
	{
	public:
		/// Reads ui_tokens.json text; false with a message when it does not hold or misses a required token.
		static bool Load(std::string_view json, UiTokens& out, std::string& error);

		/// Color tokens the benchmark HUD and battlefield read; Load fails when any is missing.
		static const std::vector<std::string>& RequiredColors();

		/// The color for a token, or magenta for an unknown one so a typo is visible on screen.
		UiColor Color(std::string_view name) const;
		bool HasColor(std::string_view name) const { return colors.count(std::string(name)) != 0; }
		/// A type size in reference-column units, or 0 for an unknown name.
		int TypeSize(std::string_view name) const;
		int Spacing(std::string_view name) const;

		int referenceColumnWidth = 1080;
		int minTargetDp = 48;
		int minGapDp = 8;
		int pressedOffset = 0;
		int disabledOpacityPercent = 100;
		std::string status;

	private:
		std::map<std::string, UiColor, std::less<>> colors;
		std::map<std::string, int, std::less<>> typeScale;
		std::map<std::string, int, std::less<>> spacing;
		std::map<std::string, int, std::less<>> chamfer;
	};
}

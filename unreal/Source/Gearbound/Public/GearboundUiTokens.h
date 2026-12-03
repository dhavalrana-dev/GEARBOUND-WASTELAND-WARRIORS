// Shared UI tokens (shared/art/ui_tokens.json) for the HUD and the battlefield, loaded once from RuntimeData.
#pragma once

#include "CoreMinimal.h"
#include "GearboundCore/UiTokens.h"

namespace GearboundUi
{
	/// The loaded tokens. When the file is missing or invalid the error is logged once and every color
	/// shows magenta, so the problem is visible instead of silently using stale values.
	const gearbound::core::UiTokens& Tokens();

	/// A color token as an sRGB-converted linear color, alpha included.
	FLinearColor Color(const char* Name);
}

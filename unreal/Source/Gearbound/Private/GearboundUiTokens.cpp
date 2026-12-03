#include "GearboundUiTokens.h"

#include "GearboundArt.h"

DEFINE_LOG_CATEGORY_STATIC(LogGearboundUi, Log, All);

namespace GearboundUi
{
	const gearbound::core::UiTokens& Tokens()
	{
		static const gearbound::core::UiTokens Loaded = []
		{
			gearbound::core::UiTokens Result;
			std::string Text;
			std::string Error = "Runtime data is missing art/ui_tokens.json; run tools/build/sync_unreal_runtime.py.";
			if (!UGearboundArt::LoadShared(TEXT("art/ui_tokens.json"), Text) || !gearbound::core::UiTokens::Load(Text, Result, Error))
				UE_LOG(LogGearboundUi, Error, TEXT("UI tokens failed to load: %s"), UTF8_TO_TCHAR(Error.c_str()));
			return Result;
		}();
		return Loaded;
	}

	FLinearColor Color(const char* Name)
	{
		const gearbound::core::UiColor C = Tokens().Color(Name);
		return FLinearColor(FColor(C.r, C.g, C.b, C.a));
	}
}

// Runtime files staged by tools/build/sync_unreal_runtime.py into Content/RuntimeData and packed as raw
// files (DirectoriesToAlwaysStageAsUFS). The ART-B review art is decoded here at run time, so review-only
// art never becomes a cooked asset (RENDERING_ARCHITECTURE.md 5a). The textures are uncompressed BGRA8
// with a CPU-built mip chain: fine for the benchmark, not the production texture path.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

#include <string>

#include "GearboundArt.generated.h"

class UTexture2D;

UCLASS()
class UGearboundArt : public UObject
{
	GENERATED_BODY()

public:
	/// Content/RuntimeData, as an absolute path that also works inside a pak.
	static FString RuntimeDataDir();

	/// Reads RuntimeData/shared/<RelativePath> as UTF-8 bytes. False when the file is missing.
	static bool LoadShared(const FString& RelativePath, std::string& OutText);

	/// RuntimeData/art/<Key>.png, for example "characters/raider_basic". Loaded once, then cached;
	/// nullptr (logged once) when the file is missing or cannot be decoded.
	UTexture2D* Get(const FString& Key);

	/// A small opaque white texture for tinted bars, lane markers and projectile streaks.
	UTexture2D* White();

private:
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> Textures;

	TSet<FString> Missing;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> WhiteTexture;
};

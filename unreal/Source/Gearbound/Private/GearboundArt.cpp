#include "GearboundArt.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TextureResource.h"

DEFINE_LOG_CATEGORY_STATIC(LogGearboundArt, Log, All);

namespace
{
	/// Halves a BGRA8 image (odd edges clamp). Colour is weighted by alpha so transparent pixels do not
	/// darken the painted outlines.
	void Downsample(const TArray64<uint8>& Source, int32 SourceX, int32 SourceY, TArray64<uint8>& Out, int32 OutX, int32 OutY)
	{
		Out.SetNumUninitialized(int64(OutX) * OutY * 4);
		for (int32 Y = 0; Y < OutY; ++Y)
		{
			for (int32 X = 0; X < OutX; ++X)
			{
				uint32 Sum[3] = { 0, 0, 0 };
				uint32 AlphaSum = 0;
				for (int32 Dy = 0; Dy < 2; ++Dy)
				{
					for (int32 Dx = 0; Dx < 2; ++Dx)
					{
						const int32 Sx = FMath::Min(X * 2 + Dx, SourceX - 1);
						const int32 Sy = FMath::Min(Y * 2 + Dy, SourceY - 1);
						const uint8* Pixel = &Source[(int64(Sy) * SourceX + Sx) * 4];
						for (int32 C = 0; C < 3; ++C) Sum[C] += uint32(Pixel[C]) * Pixel[3];
						AlphaSum += Pixel[3];
					}
				}
				uint8* Dest = &Out[(int64(Y) * OutX + X) * 4];
				for (int32 C = 0; C < 3; ++C) Dest[C] = AlphaSum == 0 ? 0 : uint8((Sum[C] + AlphaSum / 2) / AlphaSum);
				Dest[3] = uint8((AlphaSum + 2) / 4);
			}
		}
	}

	UTexture2D* MakeTexture(FImage& Image, const FString& Name)
	{
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		UTexture2D* Texture = UTexture2D::CreateTransient(Image.SizeX, Image.SizeY, PF_B8G8R8A8, FName(*Name),
			TConstArrayView64<uint8>(Image.RawData.GetData(), Image.RawData.Num()));
		if (Texture == nullptr) return nullptr;

		// Mips down to 4 px keep minified characters and props from shimmering.
		FTexturePlatformData* Data = Texture->GetPlatformData();
		TArray64<uint8> Previous = MoveTemp(Image.RawData);
		int32 Width = Image.SizeX;
		int32 Height = Image.SizeY;
		while (Width > 4 && Height > 4)
		{
			const int32 NextWidth = FMath::Max(1, Width / 2);
			const int32 NextHeight = FMath::Max(1, Height / 2);
			TArray64<uint8> Next;
			Downsample(Previous, Width, Height, Next, NextWidth, NextHeight);
			FTexture2DMipMap* Mip = new FTexture2DMipMap(NextWidth, NextHeight, 1);
			Data->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Mip->BulkData.Realloc(Next.Num()), Next.GetData(), Next.Num());
			Mip->BulkData.Unlock();
			Previous = MoveTemp(Next);
			Width = NextWidth;
			Height = NextHeight;
		}
		Texture->SRGB = true;
		Texture->Filter = TF_Trilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->UpdateResource();
		return Texture;
	}
}

FString UGearboundArt::RuntimeDataDir()
{
	return FPaths::ProjectContentDir() / TEXT("RuntimeData");
}

bool UGearboundArt::LoadShared(const FString& RelativePath, std::string& OutText)
{
	TArray<uint8> Bytes;
	const FString Path = RuntimeDataDir() / TEXT("shared") / RelativePath;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path))
	{
		UE_LOG(LogGearboundArt, Error, TEXT("Missing runtime data %s; run tools/build/sync_unreal_runtime.py"), *Path);
		return false;
	}
	OutText.assign(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
	return true;
}

UTexture2D* UGearboundArt::Get(const FString& Key)
{
	if (const TObjectPtr<UTexture2D>* Found = Textures.Find(Key)) return *Found;
	if (Missing.Contains(Key)) return nullptr;

	const FString Path = RuntimeDataDir() / TEXT("art") / (Key + TEXT(".png"));
	TArray<uint8> Bytes;
	FImage Image;
	UTexture2D* Texture = nullptr;
	if (FFileHelper::LoadFileToArray(Bytes, *Path) && FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Image))
		Texture = MakeTexture(Image, TEXT("Art_") + FPaths::GetCleanFilename(Key));
	if (Texture == nullptr)
	{
		UE_LOG(LogGearboundArt, Error, TEXT("Could not load review art %s; run tools/build/sync_unreal_runtime.py"), *Path);
		Missing.Add(Key);
		return nullptr;
	}
	Textures.Add(Key, Texture);
	return Texture;
}

UTexture2D* UGearboundArt::White()
{
	if (WhiteTexture == nullptr)
	{
		FImage Image(4, 4, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		FMemory::Memset(Image.RawData.GetData(), 0xFF, Image.RawData.Num());
		WhiteTexture = MakeTexture(Image, TEXT("Art_White"));
	}
	return WhiteTexture;
}

#include "GearboundBattlefield.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GearboundArt.h"
#include "GearboundBattleState.h"
#include "GearboundUiTokens.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreDelegates.h"
#include "ProceduralMeshComponent.h"

#include <cmath>

DEFINE_LOG_CATEGORY_STATIC(LogGearboundBattlefield, Log, All);

using namespace gearbound::core;

namespace
{
	constexpr double FieldWidth = 1600;
	constexpr double FieldHeight = 900;

	/// Art fractions (0..1 from the top-left of the 16:9 Copperwash composition) to world Y/Z.
	FVector2D ArtToWorld(double X, double Y) { return FVector2D(-FieldWidth / 2 + X * FieldWidth, FieldHeight / 2 - Y * FieldHeight); }

	/// A lane placement from the shared projection (shared/art/projection.json), in world units. Lane 0 is
	/// the furthest strip, so its actors are drawn smaller and behind lanes 1 and 2.
	struct FLanePlacement
	{
		FVector2D Feet = FVector2D::ZeroVector;
		double Scale = 1;
		int GroundY = 0;
		/// Card depth along X; the translucent sort priority from the sort key decides the real order.
		float Depth = 0;
	};

	FLanePlacement Place(const LaneProjection& Projection, int Lane, double PositionMm)
	{
		const int Clamped = FMath::Clamp(Lane, 0, Projection.LaneCount() - 1);
		const std::optional<ProjectedPoint> Point =
			Projection.Project(Clamped, FMath::RoundToInt64(PositionMm), FGearboundBattleState::WorldLengthMm);
		FLanePlacement Placement;
		if (!Point) return Placement;
		constexpr double Unit = 1.0 / LaneProjection::Denominator;
		Placement.Feet = ArtToWorld(Point->x * Unit, Point->y * Unit);
		Placement.Scale = Point->scale * Unit;
		Placement.GroundY = Point->groundY;
		Placement.Depth = 330.f - 70.f * Clamped;
		return Placement;
	}

	/// Frame K of an N-frame horizontal strip.
	FVector4 StripFrame(int K, int N) { return FVector4(1.0 / N, 1, double(K) / N, 0); }

	// Translucent sort order, back to front. Lane cards take SortLane + their rank by projection sort key.
	enum ESort : int32
	{
		SortEnvironment = 0,
		SortProps = 10,
		SortLane = 1000,
		SortForeground = 900000,
		SortBars = 900010,
	};
}

AGearboundBattlefield::AGearboundBattlefield()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AGearboundBattlefield::~AGearboundBattlefield() = default;

void AGearboundBattlefield::HandleAppBackground()
{
	if (BattleState) BattleState->PauseIfCombat();
}

void AGearboundBattlefield::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(BackgroundHandle);
	Super::EndPlay(EndPlayReason);
}

void AGearboundBattlefield::BeginPlay()
{
	Super::BeginPlay();
	BackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(this, &AGearboundBattlefield::HandleAppBackground);
	ArtLibrary = NewObject<UGearboundArt>(this);
	CardMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArtBenchmark/M_Card.M_Card"));
	if (CardMaterial == nullptr)
	{
		Error = TEXT("M_Card is missing (DirectoriesToAlwaysCook, create_card_material.py).");
		UE_LOG(LogGearboundBattlefield, Error, TEXT("%s"), *Error);
		return;
	}

	BattleState = MakeShared<FGearboundBattleState>();
	std::string LoadErrorText;
	if (!BattleState->Load(LoadErrorText) || (BattleState->bDemo && !BattleState->Restart(LoadErrorText)))
	{
		Error = UTF8_TO_TCHAR(LoadErrorText.c_str());
		UE_LOG(LogGearboundBattlefield, Error, TEXT("Gearbound data failed to load: %s"), *Error);
		BattleState.Reset();
	}

	// Fixed orthographic camera at the front, looking back along +X. The view rectangle is always 16:9
	// (UGearboundViewportClient), so the 1600-unit width shows the whole 900-unit height.
	FActorSpawnParameters Params;
	Params.Owner = this;
	Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(-200, 0, 0), FRotator::ZeroRotator, Params);
	UCameraComponent* View = Camera->GetCameraComponent();
	View->SetProjectionMode(ECameraProjectionMode::Orthographic);
	View->SetOrthoWidth(FieldWidth);
	View->SetAutoCalculateOrthoPlanes(false);
	View->SetOrthoNearClipPlane(1.f);
	View->SetOrthoFarClipPlane(5000.f);
	View->SetConstraintAspectRatio(false);
	// The look is painted into the cards: no filmic curve, eye adaptation or lens effects on top of it.
	FPostProcessSettings& Post = View->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = 0;
	Post.bOverride_ToneCurveAmount = true;
	Post.ToneCurveAmount = 0.f;
	Post.bOverride_ExpandGamut = true;
	Post.ExpandGamut = 0.f;
	Post.bOverride_BlueCorrection = true;
	Post.BlueCorrection = 0.f;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = 0.f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.f;
	Post.bOverride_SceneFringeIntensity = true;
	Post.SceneFringeIntensity = 0.f;
	Post.bOverride_FilmGrainIntensity = true;
	Post.FilmGrainIntensity = 0.f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_LensFlareIntensity = true;
	Post.LensFlareIntensity = 0.f;
	View->PostProcessBlendWeight = 1.f;

	BuildStaticCards();
}

void AGearboundBattlefield::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
		if (Camera != nullptr && Controller->GetViewTarget() != Camera) Controller->SetViewTarget(Camera);
	if (!BattleState) return;
	BattleState->Advance(DeltaSeconds);
	DrawDynamicCards();
}

UProceduralMeshComponent* AGearboundBattlefield::MakeCard()
{
	// A unit quad in the Y/Z plane facing the camera (-X): UV (0, 0) at the top-left, as in the art.
	static const TArray<FVector> Vertices = { FVector(0, -0.5, 0.5), FVector(0, 0.5, 0.5), FVector(0, 0.5, -0.5), FVector(0, -0.5, -0.5) };
	static const TArray<int32> Triangles = { 0, 2, 1, 0, 3, 2 };
	static const TArray<FVector> Normals = { FVector(-1, 0, 0), FVector(-1, 0, 0), FVector(-1, 0, 0), FVector(-1, 0, 0) };
	static const TArray<FVector2D> Uvs = { FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1) };
	UProceduralMeshComponent* Card = NewObject<UProceduralMeshComponent>(this);
	Card->SetMobility(EComponentMobility::Movable);
	Card->CreateMeshSection(0, Vertices, Triangles, Normals, Uvs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Card->SetCastShadow(false);
	Card->SetReceivesDecals(false);
	Card->SetupAttachment(RootComponent);
	Card->RegisterComponent();
	Card->SetMaterial(0, UMaterialInstanceDynamic::Create(CardMaterial, this));
	return Card;
}

void AGearboundBattlefield::ShowCard(int32 Index, const FCardSpec& Spec)
{
	while (DynamicCards.Num() <= Index)
	{
		UProceduralMeshComponent* Card = MakeCard();
		DynamicCards.Add(Card);
		DynamicMaterials.Add(Cast<UMaterialInstanceDynamic>(Card->GetMaterial(0)));
	}
	UProceduralMeshComponent* Card = DynamicCards[Index];
	UMaterialInstanceDynamic* Material = DynamicMaterials[Index];
	if (Spec.Texture == nullptr || Material == nullptr)
	{
		Card->SetVisibility(false);
		return;
	}
	Material->SetTextureParameterValue(TEXT("Card"), Spec.Texture);
	Material->SetVectorParameterValue(TEXT("Tint"), Spec.Tint);
	Material->SetVectorParameterValue(TEXT("Frame"), FLinearColor(Spec.Frame.X, Spec.Frame.Y, Spec.Frame.Z, Spec.Frame.W));
	Card->SetRelativeLocation(FVector(Spec.Depth, Spec.Center.X, Spec.Center.Y));
	Card->SetRelativeScale3D(FVector(1.0, FMath::Max(Spec.Size.X, 0.01), FMath::Max(Spec.Size.Y, 0.01)));
	Card->SetTranslucentSortPriority(Spec.Sort);
	Card->SetVisibility(true);
}

void AGearboundBattlefield::BuildStaticCards()
{
	// Environment layers back to front, then the props in the positions the Flutter prototype uses.
	static const TCHAR* LayerNames[] = { TEXT("sky"), TEXT("distant_silhouettes"), TEXT("far_architecture"),
		TEXT("mid_background"), TEXT("near_background"), TEXT("gameplay_ground") };
	struct FProp { const TCHAR* Name; double X; double Baseline; double Width; };
	static const FProp Props[] = {
		{ TEXT("water_tank"), .03, .57, .11 },
		{ TEXT("signpost"), .84, .61, .075 },
		{ TEXT("generator_husk"), .71, .66, .09 },
		{ TEXT("pipe_cluster"), .16, .79, .085 },
		{ TEXT("scrap_pile_b"), .85, .91, .11 },
		{ TEXT("rock_a"), .04, .94, .13 },
	};

	TArray<FCardSpec> Specs;
	for (int32 I = 0; I < UE_ARRAY_COUNT(LayerNames); ++I)
	{
		FCardSpec Spec;
		Spec.Texture = ArtLibrary->Get(FString(TEXT("copperwash/")) + LayerNames[I]);
		Spec.Size = FVector2D(FieldWidth, FieldHeight);
		Spec.Depth = 1000 - I * 100;
		Spec.Sort = SortEnvironment + I;
		Specs.Add(Spec);
	}
	for (const FProp& Prop : Props)
	{
		FCardSpec Spec;
		Spec.Texture = ArtLibrary->Get(FString(TEXT("copperwash/")) + Prop.Name);
		if (Spec.Texture == nullptr) continue;
		const double Width = FieldWidth * Prop.Width;
		const double Height = Width * Spec.Texture->GetSizeY() / Spec.Texture->GetSizeX();
		const FVector2D TopLeft = ArtToWorld(Prop.X, Prop.Baseline);
		Spec.Size = FVector2D(Width, Height);
		Spec.Center = FVector2D(TopLeft.X + Width / 2, TopLeft.Y + Height / 2);
		Spec.Depth = 360;
		Spec.Sort = SortProps;
		Specs.Add(Spec);
	}
	FCardSpec Foreground;
	Foreground.Texture = ArtLibrary->Get(TEXT("copperwash/foreground"));
	Foreground.Size = FVector2D(FieldWidth, FieldHeight);
	Foreground.Depth = 60;
	Foreground.Sort = SortForeground;
	Specs.Add(Foreground);

	for (const FCardSpec& Spec : Specs)
	{
		if (Spec.Texture == nullptr) continue;
		UProceduralMeshComponent* Card = MakeCard();
		StaticCards.Add(Card);
		// Reuse the dynamic path once, then keep the card.
		const int32 Slot = DynamicCards.Add(Card);
		DynamicMaterials.Add(Cast<UMaterialInstanceDynamic>(Card->GetMaterial(0)));
		ShowCard(Slot, Spec);
		DynamicCards.RemoveAt(Slot);
		DynamicMaterials.RemoveAt(Slot);
	}
}

void AGearboundBattlefield::DrawDynamicCards()
{
	if (!BattleState->Session)
	{
		// The campaign screen: an empty battlefield behind the route list.
		for (int32 I = 0; I < UsedDynamicCards; ++I) DynamicCards[I]->SetVisibility(false);
		UsedDynamicCards = 0;
		return;
	}
	const BattleSession& Session = *BattleState->Session;
	const CombatSimulation& Combat = Session.Combat();
	const LaneProjection& Projection = BattleState->Projection;
	int32 Next = 0;
	// Cards on the lanes, drawn back to front by the shared sort key (lane, ground y, role, entity id).
	LaneCards.Reset();
	auto AddLaneCard = [&](const FCardSpec& Spec, int Lane, int GroundY, RenderRole CardRole, int64 EntityId)
	{
		const std::optional<int64_t> Key = Projection.SortKey(FMath::Clamp(Lane, 0, Projection.LaneCount() - 1), GroundY, CardRole, EntityId);
		if (Key) LaneCards.Emplace(*Key, Spec);
	};

	for (const Combatant& Unit : Combat.Combatants())
	{
		if (!Unit.IsAlive()) continue;
		const FLanePlacement Lane = Place(Projection, Unit.lane, BattleState->InterpolatedPositionMm(Unit));
		const bool bHero = Unit.id == Session.HeroId();
		const bool bEnemy = Unit.faction == CombatFaction::Enemy;
		FString Key;
		double Height;
		if (bHero)
		{
			const bool bAttacking = Unit.windupRemaining > 0 || Unit.state == CombatState::Attacking;
			Key = bAttacking ? TEXT("rivet/attack") : Unit.state == CombatState::Moving ? TEXT("rivet/run") : TEXT("rivet/idle");
			Height = 132;
		}
		else if (!bEnemy)
		{
			Key = TEXT("characters/rivetguard");
			Height = 112;
		}
		else if (Unit.maxHealth >= 100)
		{
			Key = TEXT("characters/scrapmaw");
			Height = 122;
		}
		else if (Unit.maxHealth >= 50)
		{
			Key = TEXT("characters/raider_bruiser");
			Height = 136;
		}
		else
		{
			Key = TEXT("characters/raider_basic");
			Height = 120;
		}
		// Portrait shows the field at full width only, so actors are drawn larger than the Flutter prototype.
		Height *= Lane.Scale * 1.3;

		FCardSpec Actor;
		Actor.Texture = ArtLibrary->Get(Key);
		if (Actor.Texture == nullptr) continue;
		const double Width = Height * Actor.Texture->GetSizeX() / Actor.Texture->GetSizeY();
		const FVector2D Feet = Lane.Feet;
		Actor.Size = FVector2D(Width, Height);
		Actor.Center = FVector2D(Feet.X, Feet.Y + Height / 2);
		Actor.Depth = Lane.Depth;
		if (Unit.state == CombatState::Stunned) Actor.Tint = GearboundUi::Color("battle.stunTint");
		AddLaneCard(Actor, Unit.lane, Lane.GroundY, RenderRole::Body, Unit.id);

		// Telegraphed wind-up: the boss-warning strip over the attacker, advancing as the hit approaches.
		if (bEnemy && Unit.windupRemaining > 0 && Unit.windupTicks > 0)
		{
			FCardSpec Warning;
			Warning.Texture = ArtLibrary->Get(TEXT("fx_boss_warning_v001"));
			const int Frame = FMath::Clamp(int((1.0 - double(Unit.windupRemaining) / Unit.windupTicks) * 3), 0, 2);
			Warning.Frame = StripFrame(Frame, 3);
			Warning.Size = FVector2D(96, 96) * Lane.Scale;
			Warning.Center = FVector2D(Feet.X, Feet.Y + Height * 0.55);
			Warning.Depth = Lane.Depth - 5;
			AddLaneCard(Warning, Unit.lane, Lane.GroundY, RenderRole::AttachedVfx, Unit.id);
		}

		// Health bar above the head: green for the player's side, rust red for raiders.
		const double BarWidth = 64 * Lane.Scale;
		const double BarHeight = FMath::Max(5.0, 7 * Lane.Scale);
		const FVector2D BarCenter(Feet.X, Feet.Y + Height + 10);
		FCardSpec Back;
		Back.Texture = ArtLibrary->White();
		Back.Size = FVector2D(BarWidth + 4, BarHeight + 4);
		Back.Center = BarCenter;
		Back.Depth = 40;
		Back.Sort = SortBars;
		Back.Tint = GearboundUi::Color("battle.barBack");
		ShowCard(Next++, Back);
		const double Fill = FMath::Clamp(double(Unit.health) / FMath::Max(1, Unit.maxHealth), 0.0, 1.0);
		FCardSpec Bar = Back;
		Bar.Size = FVector2D(BarWidth * Fill, BarHeight);
		Bar.Center = FVector2D(BarCenter.X - BarWidth * (1 - Fill) / 2, BarCenter.Y);
		Bar.Depth = 39;
		Bar.Sort = SortBars + 1;
		Bar.Tint = GearboundUi::Color(bEnemy ? "battle.barEnemy" : bHero ? "battle.barHero" : "battle.barAlly");
		ShowCard(Next++, Bar);
	}

	// Turret projectiles: short bright streaks travelling toward the raiders.
	for (const Projectile& Shot : Combat.Projectiles())
	{
		const double Position = Shot.positionMm + Shot.speedMmPerTick * FMath::Clamp(BattleState->Alpha(), 0.0, 1.0);
		const FLanePlacement Lane = Place(Projection, Shot.lane, Position);
		const FVector2D Feet = Lane.Feet;
		FCardSpec Streak;
		Streak.Texture = ArtLibrary->White();
		Streak.Size = FVector2D(46, 7) * Lane.Scale;
		Streak.Center = FVector2D(Feet.X - Streak.Size.X / 2, Feet.Y + 52 * Lane.Scale);
		Streak.Depth = Lane.Depth - 10;
		Streak.Tint = GearboundUi::Color("battle.projectile");
		AddLaneCard(Streak, Shot.lane, Lane.GroundY, RenderRole::Projectile, Shot.id);
	}

	// Three-frame flipbook effects from the last ticks' hits, deploys and defeats.
	int64 EffectIndex = 0;
	for (const FGearboundEffect& Effect : BattleState->Effects)
	{
		const FLanePlacement Lane = Place(Projection, Effect.Lane, Effect.PositionMm);
		const FVector2D Feet = Lane.Feet;
		FCardSpec Flash;
		Flash.Texture = ArtLibrary->Get(TEXT("fx_") + FString(UTF8_TO_TCHAR(Effect.Kind.c_str())) + TEXT("_v001"));
		Flash.Frame = StripFrame(FMath::Clamp(int(Effect.Progress() * 3), 0, 2), 3);
		const double Side = (Effect.Kind == "unit_deploy" ? 140.0 : 96.0) * Lane.Scale;
		Flash.Size = FVector2D(Side, Side);
		Flash.Center = FVector2D(Feet.X, Feet.Y + 55 * Lane.Scale);
		Flash.Depth = Lane.Depth - 20;
		AddLaneCard(Flash, Effect.Lane, Lane.GroundY, RenderRole::Effect, EffectIndex++);
	}

	LaneCards.StableSort([](const TPair<int64, FCardSpec>& A, const TPair<int64, FCardSpec>& B) { return A.Key < B.Key; });
	for (int32 Rank = 0; Rank < LaneCards.Num(); ++Rank)
	{
		FCardSpec& Spec = LaneCards[Rank].Value;
		Spec.Sort = SortLane + Rank;
		ShowCard(Next++, Spec);
	}

	for (int32 I = Next; I < UsedDynamicCards; ++I) DynamicCards[I]->SetVisibility(false);
	UsedDynamicCards = Next;
}

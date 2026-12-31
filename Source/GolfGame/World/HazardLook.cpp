// HazardLook.cpp

#include "World/HazardLook.h"

#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Components/BoxComponent.h"
#include "Data/GolfSettings.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Systems/HazardSystem.h"
#include "UObject/UnrealType.h"

namespace HazardLookTuning
{
	constexpr float spotMargin = 260.0f;     // the shape reaches past the edge, so no clean rim is left
	constexpr float bankMargin = 750.0f;     // ponds have corners the boxes do not cover
	constexpr float sweepEdge = 170.0f;
	constexpr int32 circleSides = 48;
}

bool UHazardLookSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return Super::ShouldCreateSubsystem(outer) && world && world->IsGameWorld();
}

void UHazardLookSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	target = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/RT_Tended.RT_Tended"), nullptr, LOAD_NoWarn | LOAD_Quiet);

	for (TActorIterator<AActor> it(&inWorld); it; ++it)
	{
		// BP_HazardSpot is a Blueprint, so its two variables are read by name.
		const FIntProperty* holeProperty = it->GetClass()->GetName().StartsWith(TEXT("BP_HazardSpot")) ? FindFProperty<FIntProperty>(it->GetClass(), TEXT("HoleNumber")) : nullptr;
		const FBoolProperty* waterProperty = holeProperty ? FindFProperty<FBoolProperty>(it->GetClass(), TEXT("IsWater")) : nullptr;
		const UBoxComponent* box = waterProperty ? it->FindComponentByClass<UBoxComponent>() : nullptr;
		if (!box)
		{
			continue;
		}
		FSpot& spot = spots.AddDefaulted_GetRef();
		spot.holeNumber = holeProperty->GetPropertyValue_InContainer(*it);
		spot.isWater = waterProperty->GetPropertyValue_InContainer(*it);
		const FVector extent = box->GetScaledBoxExtent() + FVector(spot.isWater ? HazardLookTuning::bankMargin : HazardLookTuning::spotMargin);
		const FQuat turn = box->GetComponentQuat();
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector corner(i == 0 || i == 3 ? -extent.X : extent.X, i < 2 ? -extent.Y : extent.Y, 0.0);
			spot.corners[i] = FVector2D(box->GetComponentLocation() + turn.RotateVector(corner));
		}
	}

	if (UHazardSystem* system = inWorld.GetGameInstance() ? inWorld.GetGameInstance()->GetSubsystem<UHazardSystem>() : nullptr)
	{
		hazards = system;
		system->onHazardChanged.AddDynamic(this, &UHazardLookSubsystem::HandleHazardChanged);
		system->onHazardTended.AddDynamic(this, &UHazardLookSubsystem::HandleHazardTended);
	}
}

void UHazardLookSubsystem::Deinitialize()
{
	if (UHazardSystem* system = hazards.Get())
	{
		system->onHazardChanged.RemoveAll(this);
		system->onHazardTended.RemoveAll(this);
	}
	if (target && GetWorld())
	{
		UKismetRenderingLibrary::ClearRenderTarget2D(GetWorld(), target, FLinearColor::White);
	}
	Super::Deinitialize();
}

bool UHazardLookSubsystem::IsSand(const FVector2D& point, float marginCm) const
{
	for (const FSpot& spot : spots)
	{
		if (spot.isWater)
		{
			continue;
		}
		// The sand is the oval inside the box.
		const FVector2D center = (spot.corners[0] + spot.corners[2]) * 0.5;
		const FVector2D across = (spot.corners[1] - spot.corners[0]) * 0.5;
		const FVector2D along = (spot.corners[3] - spot.corners[0]) * 0.5;
		const double u = FVector2D::DotProduct(point - center, across.GetSafeNormal()) / (across.Size() + marginCm);
		const double v = FVector2D::DotProduct(point - center, along.GetSafeNormal()) / (along.Size() + marginCm);
		if (u * u + v * v < 1.0)
		{
			return true;
		}
	}
	return false;
}

float UHazardLookSubsystem::GetTended(int32 holeNumber, bool isWater) const
{
	const UHazardSystem* system = hazards.Get();
	if (!system)
	{
		return 1.0f;
	}
	return isWater ? FMath::Clamp(system->GetWaterCondition(holeNumber), 0.0f, 1.0f) : (system->NeedsRaking(holeNumber) ? 0.0f : 1.0f);
}

void UHazardLookSubsystem::HandleHazardChanged(int32 holeNumber)
{
	isStale = true;   // drawn on the next tick, so a day that changes all nine holes is one redraw
}

void UHazardLookSubsystem::HandleHazardTended(int32 holeNumber)
{
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* pawn = controller ? controller->GetPawn() : nullptr;
	if (!pawn)
	{
		return;
	}
	for (const bool isWater : { false, true })
	{
		const float* before = (isWater ? shownWater : shownSand).Find(holeNumber);
		if (!before || *before >= GetTended(holeNumber, isWater) - 0.01f)
		{
			continue;
		}
		FSweep sweep;
		sweep.holeNumber = holeNumber;
		sweep.isWater = isWater;
		sweep.before = *before;
		sweep.center = FVector2D(pawn->GetActorLocation() + pawn->GetActorForwardVector() * 180.0);
		float closest = MAX_flt;
		for (const FSpot& spot : spots)
		{
			if (spot.holeNumber == holeNumber && spot.isWater == isWater)
			{
				float nearest = MAX_flt;
				float farthest = 0.0f;
				for (const FVector2D& corner : spot.corners)
				{
					const float distance = static_cast<float>(FVector2D::Distance(corner, sweep.center));
					sweep.reach = FMath::Max(sweep.reach, distance);
					nearest = FMath::Min(nearest, distance);
					farthest = FMath::Max(farthest, distance);
				}
				if (nearest < closest)
				{
					closest = nearest;
					sweep.nearReach = isWater ? 0.0f : farthest;
				}
			}
		}
		sweeps.RemoveAll([&sweep](const FSweep& other) { return other.holeNumber == sweep.holeNumber && other.isWater == sweep.isWater; });
		sweeps.Add(sweep);
	}
}

void UHazardLookSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (!target || spots.Num() == 0 || (!isStale && sweeps.Num() == 0))
	{
		return;
	}
	for (FSweep& sweep : sweeps)
	{
		sweep.age += deltaTime;
	}
	sweeps.RemoveAll([](const FSweep& sweep) { return sweep.age >= sweepSeconds; });
	isStale = false;
	Redraw();
}

void UHazardLookSubsystem::Redraw()
{
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UWorld* world = GetWorld();
	UKismetRenderingLibrary::ClearRenderTarget2D(world, target, FLinearColor::White);

	UCanvas* canvas = nullptr;
	FVector2D size = FVector2D::ZeroVector;
	FDrawToRenderTargetContext context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(world, target, canvas, size, context);
	if (!canvas || !canvas->Canvas || settings->maskSize <= 1.0f)
	{
		return;
	}

	const auto toPixels = [settings, &size](const FVector2D& place) { return (place - settings->maskOrigin) / settings->maskSize * size.X; };
	const auto addTriangle = [](TArray<FCanvasUVTri>& out, const FVector2D& a, const FVector2D& b, const FVector2D& c, const FLinearColor& ca, const FLinearColor& cb, const FLinearColor& cc)
	{
		FCanvasUVTri& tri = out.AddDefaulted_GetRef();
		tri.V0_Pos = a;
		tri.V1_Pos = b;
		tri.V2_Pos = c;
		tri.V0_Color = ca;
		tri.V1_Color = cb;
		tri.V2_Color = cc;
	};
	const auto draw = [canvas](const TArray<FCanvasUVTri>& triangles, ESimpleElementBlendMode blend)
	{
		if (triangles.Num() > 0)
		{
			FCanvasTriangleItem item(triangles, GWhiteTexture);
			item.BlendMode = blend;
			canvas->Canvas->DrawItem(item);
		}
	};
	const auto addSpot = [&](TArray<FCanvasUVTri>& out, const FSpot& spot, float tended)
	{
		const FLinearColor paint = spot.isWater ? FLinearColor(1.0f, tended, 1.0f) : FLinearColor(tended, 1.0f, 1.0f);
		const FVector2D p[4] = { toPixels(spot.corners[0]), toPixels(spot.corners[1]), toPixels(spot.corners[2]), toPixels(spot.corners[3]) };
		addTriangle(out, p[0], p[1], p[2], paint, paint, paint);
		addTriangle(out, p[0], p[2], p[3], paint, paint, paint);
	};

	// The hole being worked on first, with a circle of clean growing over it. The others go on top,
	// so the circle never tidies a neighbour.
	for (const FSweep& sweep : sweeps)
	{
		TArray<FCanvasUVTri> shapes;
		for (const FSpot& spot : spots)
		{
			if (spot.holeNumber == sweep.holeNumber && spot.isWater == sweep.isWater)
			{
				addSpot(shapes, spot, sweep.before);
			}
		}
		draw(shapes, SE_BLEND_Opaque);

		const float t = FMath::Clamp(sweep.age / sweepSeconds, 0.0f, 1.0f);
		// The bunker you stand at takes the time. The hole's other bunkers are far off and catch up at the end.
		const float first = sweep.nearReach > 0.0f ? sweep.nearReach : sweep.reach;
		const float radius = t < 0.88f || sweep.nearReach <= 0.0f
			? (first + HazardLookTuning::sweepEdge) * (sweep.nearReach > 0.0f ? t / 0.88f : FMath::Pow(t, 1.35f))
			: FMath::Lerp(first, sweep.reach, (t - 0.88f) / 0.12f) + HazardLookTuning::sweepEdge;
		const float inner = FMath::Max(0.0f, radius - HazardLookTuning::sweepEdge);
		const FLinearColor clean = sweep.isWater ? FLinearColor(0.0f, 1.0f, 0.0f) : FLinearColor(1.0f, 0.0f, 0.0f);
		const FLinearColor none(0.0f, 0.0f, 0.0f);
		TArray<FCanvasUVTri> circle;
		for (int32 i = 0; i < HazardLookTuning::circleSides; ++i)
		{
			const double a0 = UE_DOUBLE_TWO_PI * i / HazardLookTuning::circleSides;
			const double a1 = UE_DOUBLE_TWO_PI * (i + 1) / HazardLookTuning::circleSides;
			const FVector2D d0(FMath::Cos(a0), FMath::Sin(a0));
			const FVector2D d1(FMath::Cos(a1), FMath::Sin(a1));
			const FVector2D in0 = toPixels(sweep.center + d0 * inner);
			const FVector2D in1 = toPixels(sweep.center + d1 * inner);
			const FVector2D out0 = toPixels(sweep.center + d0 * radius);
			const FVector2D out1 = toPixels(sweep.center + d1 * radius);
			addTriangle(circle, toPixels(sweep.center), in0, in1, clean, clean, clean);
			addTriangle(circle, in0, out0, out1, clean, none, none);
			addTriangle(circle, in0, out1, in1, clean, none, clean);
		}
		draw(circle, SE_BLEND_Additive);
	}

	TArray<FCanvasUVTri> shapes;
	for (const FSpot& spot : spots)
	{
		const float tended = GetTended(spot.holeNumber, spot.isWater);
		(spot.isWater ? shownWater : shownSand).Add(spot.holeNumber, tended);
		const bool isSwept = sweeps.ContainsByPredicate([&spot](const FSweep& sweep) { return sweep.holeNumber == spot.holeNumber && sweep.isWater == spot.isWater; });
		if (!isSwept && tended < 0.999f)
		{
			addSpot(shapes, spot, tended);
		}
	}
	draw(shapes, SE_BLEND_Opaque);
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(world, context);
}

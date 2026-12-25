// CourseCoverageSubsystem.cpp

#include "Systems/CourseCoverageSubsystem.h"
#include "Systems/HoleCoverageZone.h"
#include "Systems/CourseManager.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Data/GolfSaveGame.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Engine/GameInstance.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "TextureResource.h"

DEFINE_LOG_CATEGORY_STATIC(LogGolfCoverage, Log, All);

bool UCourseCoverageSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld();
}

void UCourseCoverageSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);

	if (UGameInstance* gameInstance = inWorld.GetGameInstance())
	{
		if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
		{
			dayCycle->onPhaseChanged.AddDynamic(this, &UCourseCoverageSubsystem::HandlePhaseChanged);
		}
	}
}

void UCourseCoverageSubsystem::Deinitialize()
{
	if (UWorld* world = GetWorld())
	{
		if (UGameInstance* gameInstance = world->GetGameInstance())
		{
			if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
			{
				dayCycle->onPhaseChanged.RemoveDynamic(this, &UCourseCoverageSubsystem::HandlePhaseChanged);
			}
		}
	}

	zones.Reset();
	Super::Deinitialize();
}

void UCourseCoverageSubsystem::Configure(UTextureRenderTarget2D* inCutMask, FVector2D inMowOrigin, float inMowSize)
{
	cutMask = inCutMask;
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	mowOrigin = settings ? settings->maskOrigin : inMowOrigin;
	mowSize = FMath::Max(settings ? settings->maskSize : inMowSize, 1.0f);

	// A fresh level starts with an empty mask, unless a load is waiting to put mowing back.
	if (hasPendingMask)
	{
		ApplyMaskData(pendingMask, pendingMaskResolution);
		pendingMask.Reset();
		hasPendingMask = false;
	}
	else
	{
		ClearMask();
	}
}

void UCourseCoverageSubsystem::DownsampleMask(const TArray<FColor>& pixels, int32 width, int32 height, int32 dstRes, TArray<uint8>& out)
{
	out.Reset();
	if (width <= 0 || height <= 0 || dstRes <= 0 || pixels.Num() != width * height)
	{
		return;
	}

	out.SetNumUninitialized(dstRes * dstRes);
	for (int32 dy = 0; dy < dstRes; ++dy)
	{
		const int32 y0 = static_cast<int32>(static_cast<int64>(dy) * height / dstRes);
		const int32 y1 = FMath::Max(y0 + 1, static_cast<int32>(static_cast<int64>(dy + 1) * height / dstRes));
		for (int32 dx = 0; dx < dstRes; ++dx)
		{
			const int32 x0 = static_cast<int32>(static_cast<int64>(dx) * width / dstRes);
			const int32 x1 = FMath::Max(x0 + 1, static_cast<int32>(static_cast<int64>(dx + 1) * width / dstRes));

			int64 sum = 0;
			for (int32 y = y0; y < y1; ++y)
			{
				for (int32 x = x0; x < x1; ++x)
				{
					sum += pixels[y * width + x].R;
				}
			}
			const int64 count = static_cast<int64>(y1 - y0) * (x1 - x0);
			out[dy * dstRes + dx] = static_cast<uint8>((sum + count / 2) / count);
		}
	}
}

void UCourseCoverageSubsystem::ClearMask()
{
	hasPendingMask = false;
	pendingMask.Reset();
	if (cutMask)
	{
		UKismetRenderingLibrary::ClearRenderTarget2D(GetWorld(), cutMask, FLinearColor::Black);
	}
}

void UCourseCoverageSubsystem::WriteMaskToSave(UGolfSaveGame& save) const
{
	save.cutMaskResolution = 0;
	save.cutMaskData.Reset();

	if (!cutMask)
	{
		return;
	}
	FTextureRenderTargetResource* resource = cutMask->GameThread_GetRenderTargetResource();
	if (!resource)
	{
		return;
	}

	TArray<FColor> pixels;
	FReadSurfaceDataFlags readFlags(RCM_UNorm);
	readFlags.SetLinearToGamma(false);
	if (!resource->ReadPixels(pixels, readFlags))
	{
		UE_LOG(LogGolfCoverage, Warning, TEXT("Could not read the cut mask for the save."));
		return;
	}

	const int32 dstRes = FMath::Min(saveResolution, FMath::Min(cutMask->SizeX, cutMask->SizeY));
	TArray<uint8> data;
	DownsampleMask(pixels, cutMask->SizeX, cutMask->SizeY, dstRes, data);

	// An untouched mask stays empty in the save.
	bool anyCut = false;
	for (const uint8 value : data)
	{
		if (value != 0) { anyCut = true; break; }
	}
	if (anyCut)
	{
		save.cutMaskResolution = dstRes;
		save.cutMaskData = MoveTemp(data);
	}
}

void UCourseCoverageSubsystem::ApplyMaskFromSave(const UGolfSaveGame& save)
{
	lastAppliedDay = -1;

	// Mowing from an older course layout would show up in the wrong places: start with uncut grass.
	const bool sameCourse = save.courseLayout == UGolfSaveGame::currentCourseLayout;
	const TArray<uint8> noMowing;
	const TArray<uint8>& maskData = sameCourse ? save.cutMaskData : noMowing;
	const int32 maskResolution = sameCourse ? save.cutMaskResolution : 0;
	if (!sameCourse)
	{
		UE_LOG(LogGolfCoverage, Display, TEXT("Save is from course layout %d: its mowing was cleared."), save.courseLayout);
	}

	if (!cutMask)
	{
		// Configure() has not run yet (level still starting): hold it for then.
		pendingMask = maskData;
		pendingMaskResolution = maskResolution;
		hasPendingMask = true;
		return;
	}
	ApplyMaskData(maskData, maskResolution);
}

void UCourseCoverageSubsystem::ApplyMaskData(const TArray<uint8>& data, int32 resolution)
{
	UWorld* world = GetWorld();
	if (!cutMask || !world)
	{
		return;
	}

	ClearMask();
	if (resolution <= 0 || data.Num() != resolution * resolution)
	{
		return;   // nothing mowed in that save
	}

	restoreTexture = UTexture2D::CreateTransient(resolution, resolution, PF_B8G8R8A8);
	if (!restoreTexture || !restoreTexture->GetPlatformData() || restoreTexture->GetPlatformData()->Mips.Num() == 0)
	{
		return;
	}
	restoreTexture->SRGB = false;
	restoreTexture->Filter = TF_Bilinear;

	FTexture2DMipMap& mip = restoreTexture->GetPlatformData()->Mips[0];
	FColor* dest = static_cast<FColor*>(mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 i = 0; i < data.Num(); ++i)
	{
		dest[i] = FColor(data[i], data[i], data[i], 255);
	}
	mip.BulkData.Unlock();
	restoreTexture->UpdateResource();

	UCanvas* canvas = nullptr;
	FVector2D canvasSize;
	FDrawToRenderTargetContext context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(world, cutMask, canvas, canvasSize, context);
	if (canvas)
	{
		canvas->K2_DrawTexture(restoreTexture, FVector2D::ZeroVector, canvasSize, FVector2D::ZeroVector,
			FVector2D::UnitVector, FLinearColor::White, BLEND_Opaque, 0.0f, FVector2D(0.5, 0.5));
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(world, context);
}

void UCourseCoverageSubsystem::RegisterZone(AHoleCoverageZone* zone)
{
	if (zone)
	{
		zones.AddUnique(zone);
	}
}

void UCourseCoverageSubsystem::UnregisterZone(AHoleCoverageZone* zone)
{
	zones.Remove(zone);
}

void UCourseCoverageSubsystem::HandlePhaseChanged(EDayPhase newPhase)
{
	if (newPhase == EDayPhase::Close)
	{
		ApplyCoverageToCourse(false);
	}
}

float UCourseCoverageSubsystem::GetLastCoverage(int32 holeNumber, EConditionStat stat) const
{
	const float* found = lastCoverage.Find(MakeKey(holeNumber, stat));
	return found ? *found : 0.0f;
}

float UCourseCoverageSubsystem::GetRestorePerFullMow(EConditionStat stat, int32 ownedTier) const
{
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (!registry)
	{
		return 0.10f;
	}

	float bestForStat = 0.0f;
	float baseMower = 0.10f;   // tier 0 (push mower) restore, used as the fallback

	for (const UEquipmentData* equipment : registry->equipment)
	{
		if (!equipment || equipment->tier > ownedTier)
		{
			continue;
		}
		if (equipment->tier == 0)
		{
			baseMower = equipment->restoreAmount;
		}
		if (equipment->affectsStat == stat)
		{
			bestForStat = FMath::Max(bestForStat, equipment->restoreAmount);
		}
	}

	// The greens reel is the only thing that does greens properly.
	const UMachineSystem* machines = GetWorld()->GetGameInstance()->GetSubsystem<UMachineSystem>();
	if (stat == EConditionStat::Green && machines && machines->HasUpgrade(TEXT("GreensReel")))
	{
		return baseMower * 1.5f;
	}

	// No tool owned for this stat yet (for example a green before the aerator): the push mower
	// still helps a little, at half strength.
	return bestForStat > 0.0f ? bestForStat : baseMower * 0.5f;
}

int32 UCourseCoverageSubsystem::ApplyCoverageToCourse(bool force)
{
	UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (!gameInstance || !cutMask || zones.Num() == 0)
	{
		return 0;
	}

	UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>();
	UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>();
	if (!course)
	{
		return 0;
	}

	const int32 today = dayCycle ? dayCycle->GetCurrentDay() : 0;
	if (!force && today == lastAppliedDay)
	{
		return 0;   // already applied for this day
	}

	FTextureRenderTargetResource* resource = cutMask->GameThread_GetRenderTargetResource();
	if (!resource)
	{
		return 0;
	}

	// One read of the whole mask. About 256 MB for 8192 x 8192, once a day at close.
	TArray<FColor> pixels;
	FReadSurfaceDataFlags readFlags(RCM_UNorm);
	readFlags.SetLinearToGamma(false);
	if (!resource->ReadPixels(pixels, readFlags))
	{
		UE_LOG(LogGolfCoverage, Warning, TEXT("Could not read the cut mask."));
		return 0;
	}

	const int32 width = cutMask->SizeX;
	const int32 height = cutMask->SizeY;
	if (width <= 0 || height <= 0 || pixels.Num() != width * height)
	{
		UE_LOG(LogGolfCoverage, Warning, TEXT("Cut mask size mismatch (%d pixels for %dx%d)."), pixels.Num(), width, height);
		return 0;
	}

	// Pool samples per (hole, stat) so several zones can cover one hole.
	struct FAccumulator
	{
		double sum = 0.0;
		int32 count = 0;
	};
	TMap<int32, FAccumulator> accumulators;

	int32 measuredZones = 0;
	for (const TWeakObjectPtr<AHoleCoverageZone>& weakZone : zones)
	{
		const AHoleCoverageZone* zone = weakZone.Get();
		if (!zone)
		{
			continue;
		}
		++measuredZones;

		TArray<FVector2D> points;
		zone->GetSamplePoints(points);

		FAccumulator& accumulator = accumulators.FindOrAdd(MakeKey(zone->holeNumber, zone->stat));
		for (const FVector2D& point : points)
		{
			const double u = (point.X - mowOrigin.X) / mowSize;
			const double v = (point.Y - mowOrigin.Y) / mowSize;

			float cut = 0.0f;   // outside the mask counts as uncut
			if (u >= 0.0 && u < 1.0 && v >= 0.0 && v < 1.0)
			{
				const int32 px = FMath::Clamp(FMath::FloorToInt(u * width), 0, width - 1);
				const int32 py = FMath::Clamp(FMath::FloorToInt(v * height), 0, height - 1);
				cut = pixels[py * width + px].R / 255.0f;   // R channel = cut amount
			}
			accumulator.sum += cut;
			++accumulator.count;
		}
	}

	const int32 ownedTier = course->GetOwnedEquipmentTier();
	for (const TPair<int32, FAccumulator>& entry : accumulators)
	{
		if (entry.Value.count == 0)
		{
			continue;
		}

		const int32 holeNumber = entry.Key / 10;
		const EConditionStat stat = static_cast<EConditionStat>(entry.Key % 10);
		const float coverage = static_cast<float>(entry.Value.sum / entry.Value.count);
		lastCoverage.Add(entry.Key, coverage);

		if (!course->IsHoleUnlocked(holeNumber))
		{
			continue;   // locked holes are not maintained
		}

		UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>();
		const float restore = coverage * GetRestorePerFullMow(stat, ownedTier) * (jobs ? jobs->GetBladeFactor() : 1.0f);
		if (jobs && stat == EConditionStat::Fairway)
		{
			jobs->ReportFairwayMowed(holeNumber, coverage);
		}
		course->ApplyConditionChange(holeNumber, stat, restore);

		UE_LOG(LogGolfCoverage, Display, TEXT("Hole %d %s: coverage %.2f -> +%.3f condition"),
			holeNumber, *UEnum::GetValueAsString(stat), coverage, restore);
	}

	lastAppliedDay = today;
	return measuredZones;
}

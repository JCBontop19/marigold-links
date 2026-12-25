// CourseCoverageSubsystem.h
// Turns hands-on mowing into hole condition.
//
// At the start of the Close phase it reads the cut-mask render target once, measures how much of
// each HoleCoverageZone is mowed, and calls CourseManager::ApplyConditionChange. A fully mowed
// zone restores (restore-per-mow) of its stat; half mowed restores half. The restore amount comes
// from the equipment the player owns, so mower tiers matter.
//
// It does nothing if no zones are registered or the cut mask was never configured, so the
// GolfSystemTest level (no zones) behaves exactly as before.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/GolfTypes.h"
#include "CourseCoverageSubsystem.generated.h"

class AHoleCoverageZone;
class UTextureRenderTarget2D;
class UTexture2D;
class UGolfSaveGame;

UCLASS()
class GOLFGAME_API UCourseCoverageSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;

	// Call once at BeginPlay (BP_DayNightLighting is a good spot, it already holds the cut mask).
	// mowOrigin and mowSize are ignored: UGolfSettings (maskOrigin, maskSize) is the one place for them.
	UFUNCTION(BlueprintCallable, Category = "Coverage")
	void Configure(UTextureRenderTarget2D* inCutMask, FVector2D inMowOrigin, float inMowSize);

	// Mowing progress in saves. The mask is downsampled to saveResolution x saveResolution, one byte
	// per pixel (the R channel), about 4 MB. Configure() also applies any mask waiting from a load,
	// or clears the mask, so do NOT clear the render target in Blueprint after Configure.
	static constexpr int32 saveResolution = 2048;

	void WriteMaskToSave(UGolfSaveGame& save) const;
	void ApplyMaskFromSave(const UGolfSaveGame& save);
	void ClearMask();

	// Averages width x height pixels (R channel) down to dstRes x dstRes bytes. Public for tests.
	static void DownsampleMask(const TArray<FColor>& pixels, int32 width, int32 height, int32 dstRes, TArray<uint8>& out);

	void RegisterZone(AHoleCoverageZone* zone);
	void UnregisterZone(AHoleCoverageZone* zone);

	// Measures every zone and applies the condition changes. Runs automatically when the Close
	// phase starts (once per day). Returns how many zones were measured. Pass force = true to
	// run it again the same day (handy for testing from a Blueprint key press).
	UFUNCTION(BlueprintCallable, Category = "Coverage")
	int32 ApplyCoverageToCourse(bool force = false);

	// Coverage (0-1) measured at the last close, for UI and debugging. 0 if never measured.
	UFUNCTION(BlueprintPure, Category = "Coverage")
	float GetLastCoverage(int32 holeNumber, EConditionStat stat) const;

private:
	UFUNCTION()
	void HandlePhaseChanged(EDayPhase newPhase);

	// Restore applied to a stat for a fully mowed zone, based on equipment the player owns.
	float GetRestorePerFullMow(EConditionStat stat, int32 ownedTier) const;

	static int32 MakeKey(int32 holeNumber, EConditionStat stat)
	{
		return holeNumber * 10 + static_cast<int32>(stat);
	}

	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> cutMask;

	// Keeps the upload texture alive until the draw has finished.
	UPROPERTY()
	TObjectPtr<UTexture2D> restoreTexture;

	// A load that arrived before Configure(): applied (or cleared) when Configure runs.
	TArray<uint8> pendingMask;
	int32 pendingMaskResolution = 0;
	bool hasPendingMask = false;

	void ApplyMaskData(const TArray<uint8>& data, int32 resolution);

	FVector2D mowOrigin = FVector2D(-13000.0, -64000.0);
	float mowSize = 126000.0f;

	TArray<TWeakObjectPtr<AHoleCoverageZone>> zones;
	TMap<int32, float> lastCoverage;
	int32 lastAppliedDay = -1;
};

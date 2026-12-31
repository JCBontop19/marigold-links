// HazardLook.h
// Lets the player see the hazards: a neglected pond is murky with algae on it, an unraked bunker is full
// of footprints. Draws both into RT_Tended (R = raked sand, G = clean water, white = in order), which the
// water and the turf material read. Cleaning or raking spreads out from where the player stands.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HazardLook.generated.h"

class UHazardSystem;
class UTextureRenderTarget2D;

UCLASS()
class GOLFGAME_API UHazardLookSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHazardLookSubsystem, STATGROUP_Tickables); }

	static constexpr float sweepSeconds = 3.0f;

	// True in a bunker, or closer than marginCm to one.
	bool IsSand(const FVector2D& point, float marginCm) const;

private:
	UFUNCTION()
	void HandleHazardChanged(int32 holeNumber);

	UFUNCTION()
	void HandleHazardTended(int32 holeNumber);

	struct FSpot
	{
		int32 holeNumber = 0;
		bool isWater = false;
		FVector2D corners[4];
	};
	struct FSweep
	{
		int32 holeNumber = 0;
		bool isWater = false;
		float before = 0.0f;
		float age = 0.0f;
		float reach = 0.0f;
		float nearReach = 0.0f;   // sand: how far the bunker next to the player goes
		FVector2D center = FVector2D::ZeroVector;
	};

	void Redraw();
	float GetTended(int32 holeNumber, bool isWater) const;

	TArray<FSpot> spots;
	TArray<FSweep> sweeps;
	TMap<int32, float> shownSand;
	TMap<int32, float> shownWater;
	bool isStale = true;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> target;

	TWeakObjectPtr<UHazardSystem> hazards;
};

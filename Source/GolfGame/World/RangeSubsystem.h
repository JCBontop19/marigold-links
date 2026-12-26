// RangeSubsystem.h
// The balls lying on the driving range. One is drawn for every ball the range is short of (see
// UExtrasSystem), and the range cart picks up what its discs roll over, whoever drives it.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RangeSubsystem.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class GOLFGAME_API URangeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(URangeSubsystem, STATGROUP_Tickables); }

	// For the bottom of the screen while the player drives the range cart. Empty away from the range.
	FText GetHudLine() const;

	// Up the range in long bends and back again, for whoever was hired to pick.
	const TArray<FVector2D>& GetRoute();

	int32 GetShown() const { return shown; }

private:
	bool FindRange();
	void Scatter(int32 count);
	int32 PickAt(const FVector& cart, const FVector& forward);

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> balls;

	TArray<FVector> places;       // every ball that is or will be drawn
	TArray<bool> isLying;
	int32 placed = 0;             // the rest still have to be put on the ground
	int32 shown = 0;
	int32 pickedNow = 0;          // since the player got on
	bool hasLooked = false;
	float clink = 0.0f;

	FVector tee = FVector::ZeroVector;
	TArray<FVector> targets;      // nearest first
	TArray<FVector2D> route;
};

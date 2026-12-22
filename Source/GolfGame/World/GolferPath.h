// GolferPath.h
// The walking route for one hole, tee to green. Drag the spline points in the level to change it.
// Points only need to be right in X and Y: golfers follow the landscape height.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GolferPath.generated.h"

class USplineComponent;

UCLASS()
class GOLFGAME_API AGolferPath : public AActor
{
	GENERATED_BODY()

public:
	AGolferPath();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Path")
	int32 holeNumber = 1;

	// Replaces the route (used by the editor script that lays the paths out).
	UFUNCTION(BlueprintCallable, Category = "Path")
	void SetRoute(const TArray<FVector>& worldPoints);

	USplineComponent* GetSpline() const { return spline; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Path")
	TObjectPtr<USplineComponent> spline;
};

// EquipmentBarn.h
// The barn. Place one in the level: having it is what switches on taking, driving and parking. Without
// one the best mower is simply always in the player's hands, as before.
//
// Local axes: +Y is out of the big doors, the floor is at z 0.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/GolfTypes.h"
#include "EquipmentBarn.generated.h"

class UStaticMeshComponent;

UCLASS(Blueprintable)
class GOLFGAME_API AEquipmentBarn : public AActor
{
	GENERATED_BODY()

public:
	AEquipmentBarn();

	// Where a machine stands, facing out of the doors.
	UFUNCTION(BlueprintPure, Category = "Barn")
	FTransform GetSpot(EGolfMachine machine) const;

	// Swaps the building, and shows or hides what belongs to a size: actors tagged Barn.From2 and
	// Barn.From3 appear with that level, Barn.Until2 and Barn.Until3 (the pegged-out plots) go with it.
	void SetLevel(int32 inLevel);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Barn")
	TObjectPtr<UStaticMeshComponent> building;

private:
	int32 level = 3;
};

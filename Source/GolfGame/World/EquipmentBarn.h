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

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Barn")
	TObjectPtr<UStaticMeshComponent> building;
};

// GardenSpot.h
// One weed spot or one flower bed. Place five weeds (slots 0-4) and one bed per hole.
// Set the meshes in Blueprint children (BP_Weed, BP_FlowerBed).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "GardenSpot.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class GOLFGAME_API AGardenSpot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AGardenSpot();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Garden")
	int32 holeNumber = 1;

	// Off = a weed spot, on = a flower bed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Garden")
	bool isFlowerBed = false;

	// Weed spots only: 0-4, unique on the hole.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Garden")
	int32 slot = 0;

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

	// Weed: the weed. Bed: the bare soil (always shown).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden")
	TObjectPtr<UStaticMeshComponent> baseMesh;

	// Bed: the flowers, shown once planted.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden")
	TObjectPtr<UStaticMeshComponent> flowersMesh;

	// What the look trace hits. Blocks Visibility only, so it never stops the player or the mower.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Garden")
	TObjectPtr<UBoxComponent> interactBox;

private:
	UFUNCTION()
	void HandleGardenChanged(int32 changedHole);

	void Refresh();
	class UGardenSystem* GetGarden() const;
};

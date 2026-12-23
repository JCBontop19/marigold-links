// FurniturePiece.h
// One piece of furniture standing in the clubhouse. The clubhouse system owns the list of what is
// placed. These actors only show it, and UClubhouseDecorSubsystem makes and removes them.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/GolfTypes.h"
#include "Interaction/Interactable.h"
#include "FurniturePiece.generated.h"

class UStaticMeshComponent;

UCLASS()
class GOLFGAME_API AFurniturePiece : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AFurniturePiece();

	void Setup(const FPlacedItem& inPlaced);
	const FPlacedItem& GetPlaced() const { return placed; }

	// Only while the player is rearranging. Otherwise there is no prompt.
	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> body;

	UPROPERTY()
	FPlacedItem placed;
};

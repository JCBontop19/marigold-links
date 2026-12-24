// ParkedMachine.h
// A mower or cart standing in the barn or out on the course. Look at it and press E to take it.
// Spawned by URideSubsystem, never placed by hand.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "World/MachineModel.h"
#include "ParkedMachine.generated.h"

class UBoxComponent;

UCLASS(NotPlaceable)
class GOLFGAME_API AParkedMachine : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AParkedMachine();

	void Setup(EGolfMachine inMachine, int32 paint, int32 pattern = 0);
	void SetPaint(int32 paint, int32 pattern = 0);
	void ShowLoad(bool hasLoad);

	EGolfMachine GetMachine() const { return machine; }

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	// What the look trace hits, and for the big ones what the player bumps into.
	UPROPERTY(VisibleAnywhere, Category = "Machine")
	TObjectPtr<UBoxComponent> box;

	EGolfMachine machine = EGolfMachine::None;
	TArray<FMachinePart> parts;
};

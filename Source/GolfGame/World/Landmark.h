// Landmark.h
// Something old on the course that starts as a ruin. The player pays to rebuild it, and its hole does not
// count as restored before that (see UCourseManager::GetLandmark). Two actors stand on the same spot:
// this ruin, tagged Until.<upgrade>, and the finished building, tagged Upgrade.<upgrade>.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Landmark.generated.h"

class UStaticMeshComponent;

UCLASS()
class GOLFGAME_API ALandmark : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ALandmark();
	virtual void Tick(float deltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Landmark")
	int32 holeNumber = 3;

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Landmark")
	TObjectPtr<UStaticMeshComponent> ruin;

	// The new building comes up out of the ground for a moment instead of popping in.
	TWeakObjectPtr<AActor> rising;
	float riseTime = -1.0f;
	FVector risenPlace = FVector::ZeroVector;
};

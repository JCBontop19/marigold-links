// Leisure.h
// The mailbox by the clubhouse and the fishing dock at the gazebo pond. Both are placed in the level.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Leisure.generated.h"

class UStaticMeshComponent;

// Put up once enough holes are restored. The flag is up when there is something in it.
UCLASS()
class GOLFGAME_API AMailbox : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AMailbox();
	virtual void Tick(float deltaTime) override;

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Mailbox")
	TObjectPtr<UStaticMeshComponent> box;

	UPROPERTY(VisibleAnywhere, Category = "Mailbox")
	TObjectPtr<UStaticMeshComponent> flag;

	float flagUp = 0.0f;
};

// Cast with E, wait for the bobber to go under, and press E again before it comes back up.
// Tag it Upgrade.FishingRod so it is only there once the rod is bought.
UCLASS()
class GOLFGAME_API AFishingDock : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AFishingDock();
	virtual void Tick(float deltaTime) override;

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

	// The pond, for how clean the water is.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fishing")
	int32 holeNumber = 3;

	// Height of the water in the level.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fishing")
	float waterZ = 20.0f;

	// What to show at the bottom of the screen while somebody is fishing, otherwise empty.
	static FText GetHudPrompt(const UWorld* world);

private:
	enum class EStep : uint8 { Idle, Cast, Wait, Bite, Reel, Show };

	void SetStep(EStep next);
	void ShowParts(bool isShown);
	void Finish();
	void OpenPond(const APawn* player);

	bool IsLookingOut() const;

	TArray<TPair<TWeakObjectPtr<class UPrimitiveComponent>, ECollisionEnabled::Type>> openedPond;
	bool isOnDock = false;

	UPROPERTY(VisibleAnywhere, Category = "Fishing")
	TObjectPtr<UStaticMeshComponent> dock;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> rod;      // in the player's hands

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> bobber;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> line;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> prize;    // the fish, held up to look at

	EStep step = EStep::Idle;
	float stepTime = 0.0f;
	float biteAfter = 0.0f;
	FVector castFrom = FVector::ZeroVector;
	FVector castTo = FVector::ZeroVector;
	bool isKeyHeld = false;
	bool hasNibbled = false;
	FString words;

	// The fish hangs on the line under the bobber until it is in the player's hands.
	void HangFish(const FVector& under, float clock);
	float fishHalf = 20.0f;     // cm, half its length
	bool isCheering = false;
	float rodLift = 0.0f;       // in degrees
	FTransform hungAt;          // seen from the camera, when the line came all the way up

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> hands;
};

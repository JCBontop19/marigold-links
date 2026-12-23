// MowerModelComponent.h
// The mower you see: one model per equipment tier, with wheels, reels and blades that turn. Add it to
// BP_Mower. It hides the old block meshes, leans into turns, shakes with the engine, and is put away
// indoors. Meshes are /Game/Models/Mower/SM_Mower<tier> plus SM_Mower<tier>_<part>.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "MowerModelComponent.generated.h"

class UStaticMeshComponent;

UCLASS(ClassGroup = (Golf), meta = (BlueprintSpawnableComponent))
class GOLFGAME_API UMowerModelComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UMowerModelComponent();

	virtual void TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
	UFUNCTION()
	void HandleTierChanged(int32 newTier);

	// After a load the tier can be different without the change event.
	UFUNCTION()
	void HandleGameLoaded();

	void BuildModel(int32 tier);
	UStaticMeshComponent* AddPart(const FString& meshName, const FVector& offset);

	struct FSpinner
	{
		TWeakObjectPtr<UStaticMeshComponent> part;
		float radius = 0.0f;       // cm, for wheels: how far it rolls per turn
		bool isReel = false;       // reels turn with the engine instead
		float angle = 0.0f;
	};

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> parts;

	TArray<FSpinner> spinners;
	int32 shownTier = -1;
	float lean = 0.0f;
	float lastYaw = 0.0f;
	float shakeTime = 0.0f;
	float reelSpeed = 0.0f;
	bool isShown = true;
};

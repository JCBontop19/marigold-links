// MowerModelComponent.h
// The mower or cart in the player's hands. Add it to BP_Mower. It hides the old block meshes, shows
// whatever URideSubsystem says is in use, turns its wheels and steering wheel, leans into turns, shakes
// with the engine, and is put away indoors. The meshes are listed in MachineModel.cpp.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "World/MachineModel.h"
#include "MowerModelComponent.generated.h"

UCLASS(ClassGroup = (Golf), meta = (BlueprintSpawnableComponent))
class GOLFGAME_API UMowerModelComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UMowerModelComponent();

	virtual void TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction) override;

	// Where the machine would stand if the player left it now.
	FVector GetStandingLocation() const;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleMachineChanged(EGolfMachine machine);

	void ShowMachine(EGolfMachine machine);
	void SetShown(bool shouldShow);

	// The two you push sit a little further out, so the handle is in view at arm's length.
	float GetReach() const { return shown <= EGolfMachine::WalkBehind ? 28.0f : 0.0f; }

	TArray<FMachinePart> parts;
	EGolfMachine shown = EGolfMachine::None;
	bool isHidden = false;
	float lean = 0.0f;
	float lastYaw = 0.0f;
	float shakeTime = 0.0f;
	float reelSpeed = 0.0f;
	float steering = 0.0f;
};

// PhotoMode.h
// C lets go of the player and flies a camera instead. Left click takes a picture without the HUD.
// Pictures land in Saved/Photos.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PhotoMode.generated.h"

class ACameraActor;
class APlayerController;

UCLASS()
class GOLFGAME_API UPhotoModeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPhotoModeSubsystem, STATGROUP_Tickables); }

	bool IsOn() const { return camera != nullptr; }
	void Toggle(APlayerController& controller);

private:
	void Fly(float deltaTime, APlayerController& controller);

	UPROPERTY()
	TObjectPtr<ACameraActor> camera;

	FRotator view = FRotator::ZeroRotator;
	float fieldOfView = 75.0f;
	static constexpr float maxDistance = 6000.0f;   // from the player
};

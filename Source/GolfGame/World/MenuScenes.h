// MenuScenes.h
// What moves behind the main menu. The menu level holds a copy of the course with a few cameras in
// it, each with its own time of day. Every time the game opens it shows another one, and the camera
// drifts slowly.
//
// A camera is one of these when it has the tag MenuShot. More tags set it up:
//   Time.1105    minutes since midnight
//   Slide.300    how far it drifts to the side, in centimeters
//   Rise.60      how far it rises on the way

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MenuScenes.generated.h"

class ACameraActor;

UCLASS()
class GOLFGAME_API UMenuScenesSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMenuScenesSubsystem, STATGROUP_Tickables); }

	// Shows the one with this number, counted by name. Console: golf.MenuShot <0..>
	void Show(int32 number);

	static float ReadTag(const AActor& actor, const TCHAR* name, float fallback);

private:
	TArray<TWeakObjectPtr<ACameraActor>> shots;
	TWeakObjectPtr<ACameraActor> shown;
	FTransform start;
	float age = 0.0f;
};

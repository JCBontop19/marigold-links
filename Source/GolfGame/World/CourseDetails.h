// CourseDetails.h
// Small things around the clubhouse and the course that change with the time of day: the hands of the
// course clock, the cars in the car park, and the sprinklers early in the morning. The actors are in
// the level and are found by their tags (HandMin, HandHour, CarParked with Car<number>, Spray).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CourseDetails.generated.h"

UCLASS()
class GOLFGAME_API UCourseDetailsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCourseDetailsSubsystem, STATGROUP_Tickables); }

	static constexpr float sprinklersUntil = 405.0f;   // 6:45 AM, before anybody comes to play

	// How many cars belong in the car park at this time, for this many staff and guests a day.
	static int32 GetCarCount(float minutes, int32 staff, int32 guests);

private:
	struct FHand
	{
		TWeakObjectPtr<AActor> actor;
		FQuat start = FQuat::Identity;
		bool isHour = false;
	};
	struct FSpray
	{
		TWeakObjectPtr<AActor> actor;
		float yaw = 0.0f;
	};
	TArray<FHand> hands;
	TArray<FSpray> sprays;
	TArray<TWeakObjectPtr<AActor>> cars;   // filled from the clubhouse outward

	float carTimer = 0.0f;
	int32 lastMinute = -1;
	bool isSpraying = false;
	bool hasCars = false;
};

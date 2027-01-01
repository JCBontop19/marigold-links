// PlayerBody.h
// The player's own character out on the course: the manager they made, in the clothes they picked, doing
// whatever the player is doing. The camera steps back behind them to see it.
//
// FGolfPrefs::playerView says when: during a job (mowing, driving, raking, fishing...), always, or never.
// With never, the hands in front of the camera do the jobs as before. V goes from one to the next.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlayerBody.generated.h"

class ACharacter;
class UAnimSequence;
class UMowerModelComponent;
class UPersonAnim;
class URideSubsystem;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// Moves the view from the player's eyes to a spot behind their shoulder.
UCLASS()
class GOLFGAME_API UShoulderCamera : public UCameraModifier
{
	GENERATED_BODY()

public:
	virtual bool ModifyCamera(float deltaTime, FMinimalViewInfo& view) override;

	float out = 0.0f;              // 0 at the eyes, 1 behind the shoulder
	float room = 1.0f;             // less when something is in the way
	FVector offset = FVector(-290.0, 42.0, 30.0);
	float front = 0.0f;            // 1: gone around to look at their face
	bool isFront = false;
	float distance = 0.0f;         // from the eyes, in cm
};

UCLASS()
class GOLFGAME_API UPlayerBodySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPlayerBodySubsystem, STATGROUP_Tickables); }

	static UPlayerBodySubsystem* Get(const UObject* worldContext);

	// True while the character does the work, so the floating hands stay away.
	bool IsOut() const { return isOut; }

	// A short job: Rake, Net or Grab. Returns false if the hands in front of the camera should do it.
	UFUNCTION(BlueprintCallable, Category = "Golf|Body")
	bool DoJob(FName tool);

	// Call these every frame while fishing. lift is how far the rod is up, in degrees.
	void Fish(float lift, float yaw);
	void ShowCatch(float yaw);

	// Where something along the pole in their hands goes: x runs along it, z is up.
	FTransform GetHeld() const;

	// Between their two open hands while they show a fish.
	FTransform GetPalms() const;

private:
	enum class EMove : uint8 { Idle, Walk, Run, Push, PushRun, Drive, DriveLow, Rake, Net, Pick, Fish, Show, Count };

	void Build(ACharacter& player);
	void Dress(bool isSeated);
	void Play(EMove move, float fade = 0.22f);
	void Place(ACharacter& player, const URideSubsystem* ride, float deltaTime);
	UMowerModelComponent* FindMachine(const ACharacter& player) const;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> person;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> net;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> moves;

	FName job;
	float jobTime = 0.0f;
	float linger = 0.0f;          // the camera stays out a moment, so weeding does not go in and out
	float fishing = 0.0f;         // above 0: somebody called Fish or ShowCatch just now
	bool isShowing = false;
	float rodLift = 0.0f;
	float faceYaw = 0.0f;
	float bodyYaw = 0.0f;
	bool isOut = false;
	bool isDressed = false;
	bool wasSeated = false;
};

// MotionFeel.h
// How moving feels: the camera (footsteps, small ground steps smoothed out, leaning and a wider view
// when driving), how quickly the player gets going and stops, the strip the mower leaves in the cut mask
// (flat at the front, right under the blades) and the grass that flies off it.
// Everything is tuned at the top of MotionFeel.cpp. Players can turn the camera part off in Settings.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "Subsystems/WorldSubsystem.h"
#include "MotionFeel.generated.h"

class ACharacter;
class UInstancedStaticMeshComponent;
class URideSubsystem;

UCLASS()
class GOLFGAME_API UMotionCamera : public UCameraModifier
{
	GENERATED_BODY()

public:
	virtual bool ModifyCamera(float deltaTime, FMinimalViewInfo& view) override;

private:
	float lastHeight = 0.0f;
	float stepOffset = 0.0f;     // what is left of a ground step the eyes have not caught up with
	float walk = 0.0f;           // 0 standing still, 1 at full speed
	float lastPhase = 0.0f;
	float side = 1.0f;           // which foot
	float rise = 0.0f;
	float sway = 0.0f;
	float dip = 0.0f;            // knees after a jump
	float fallSpeed = 0.0f;
	bool wasFalling = false;
	float wide = 0.0f;
	float lean = 0.0f;
	float nod = 0.0f;
	float lastSpeed = 0.0f;
	float tiltPitch = 0.0f;
	float tiltRoll = 0.0f;
};

UCLASS()
class GOLFGAME_API UMotionFeelSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMotionFeelSubsystem, STATGROUP_Tickables); }

	// 0 to 1: how much long grass the blades are getting through. The engine sound works harder with it.
	float GetLoad() const { return load; }

private:
	void TuneWalking(ACharacter& player, const URideSubsystem* ride) const;
	void TickMowing(float deltaTime, const ACharacter& player, const URideSubsystem* ride);
	void DrawStrip(const ACharacter& player, const FVector& left, const FVector& right, const FVector& forward);
	bool IsMowable(const FVector2D& point);
	void MoveClippings(float deltaTime);
	void MakeClippings(const ACharacter& player);

	struct FClipping
	{
		FVector place = FVector::ZeroVector;
		FVector velocity = FVector::ZeroVector;
		FRotator turn = FRotator::ZeroRotator;
		FRotator spin = FRotator::ZeroRotator;
		float ground = 0.0f;
		float life = 0.0f;
		float size = 1.0f;
	};

	struct FMowedShape
	{
		FVector2D center;
		FVector2D half;
		float yaw = 0.0f;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> blades;

	TArray<FClipping> clippings;
	int32 nextClipping = 0;
	int32 flying = 0;
	float owed = 0.0f;

	TArray<FMowedShape> shapes;
	float shapesAge = 100.0f;
	TMap<FIntPoint, float> cutAt;   // half-meter squares cut today, and when
	int32 cutDay = -1;
	float load = 0.0f;

	bool hasStrip = false;          // where the blades were a frame ago
	FVector stripLeft = FVector::ZeroVector;
	FVector stripRight = FVector::ZeroVector;
};

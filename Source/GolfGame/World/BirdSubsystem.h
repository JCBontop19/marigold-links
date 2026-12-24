// BirdSubsystem.h
// Goldfinches, robins and bluebirds by day. They land on the grass and on bird baths, hop about, and
// take off when the player comes close. Only a handful exist, always somewhere near the player.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "BirdSubsystem.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class GOLFGAME_API ABird : public AActor
{
	GENERATED_BODY()

public:
	ABird();
	void Setup(int32 inKind);
	void FlyTo(const FVector& from, const FVector& to, bool inIsLeaving);

	// Returns false once it has flown off for good.
	bool Update(float deltaTime, const FVector& player);
	bool IsFlying() const { return flight >= 0.0f; }
	bool IsOnBath() const { return isOnBath; }
	void SetOnBath(bool inIsOnBath) { isOnBath = inIsOnBath; }

private:
	void ShowFlying(bool isFlying);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> body;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> wings;

	UPROPERTY()
	TObjectPtr<UStaticMesh> sitting;

	UPROPERTY()
	TObjectPtr<UStaticMesh> flying;

	FVector start = FVector::ZeroVector;
	FVector end = FVector::ZeroVector;
	float flight = -1.0f;        // seconds into it, below 0 on the ground
	float flightSeconds = 1.0f;
	float arc = 0.0f;
	float age = 0.0f;
	float hop = -1.0f;
	float nextHop = 1.0f;
	FVector hopFrom = FVector::ZeroVector;
	FVector hopTo = FVector::ZeroVector;
	float stay = 20.0f;
	bool isLeaving = false;
	bool isOnBath = false;
};

UCLASS()
class GOLFGAME_API UBirdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBirdSubsystem, STATGROUP_Tickables); }

	static constexpr int32 maxBirds = 9;

private:
	void AddBird(const FVector& player, const FVector& ahead);

	// A free bird bath, or a patch of open grass around the player.
	bool FindPerch(const FVector& player, const FVector& ahead, FVector& outSpot, bool& outIsBath) const;

	UPROPERTY()
	TArray<TObjectPtr<ABird>> birds;

	float timer = 2.0f;
};

// CourseLife.h
// The small things that make the course feel alive: butterflies over flowers that are out, hot air
// balloons on clear mornings, a rainbow after the rain, flag strings on big days, and koi with water
// lilies in a pond that is kept clean. All for show, nothing here is saved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "CourseLife.generated.h"

class AStaticMeshActor;
class UStaticMeshComponent;

// Stands on the water of a pond. Fish and lilies come once the water is clean.
UCLASS()
class GOLFGAME_API AKoiPond : public AActor
{
	GENERATED_BODY()

public:
	AKoiPond();
	virtual void Tick(float deltaTime) override;

	static constexpr float cleanEnough = 0.7f;
	static constexpr float rippleSeconds = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pond")
	int32 holeNumber = 3;

	// Half the length and width of the water the fish keep to, in cm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pond")
	FVector2D reach = FVector2D(900.0, 600.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pond")
	int32 fishCount = 7;

	// Where the lily pads float, from the middle of the pond. Z is the size.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pond")
	TArray<FVector> lilies;

protected:
	virtual void BeginPlay() override;

private:
	struct FFish
	{
		float angle = 0.0f;
		float speed = 0.1f;
		float width = 0.7f;
		float depth = 14.0f;
		float ripple = 0.0f;   // below zero: waiting, 0 to 1: a ring going outward
	};
	TArray<FFish> fish;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> fishMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ripples;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> plants;

	float age = 0.0f;
	float checkTimer = 0.0f;
	bool isClean = true;
};

UCLASS()
class GOLFGAME_API UCourseLifeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCourseLifeSubsystem, STATGROUP_Tickables); }

	static constexpr int32 maxButterflies = 14;
	static constexpr int32 balloonCount = 3;

private:
	struct FButterfly
	{
		TWeakObjectPtr<AStaticMeshActor> actor;
		FVector flower = FVector::ZeroVector;
		FVector place = FVector::ZeroVector;
		float phase = 0.0f;
		float stay = 6.0f;
	};

	AStaticMeshActor* SpawnMesh(const TCHAR* name, const FVector& place) const;
	void TickButterflies(float deltaTime, const FVector& player, bool isOut);
	void TickSky(float deltaTime, const FVector& eye, float hour, int32 day);
	void TickParty(int32 day);

	TArray<FButterfly> butterflies;
	TArray<TWeakObjectPtr<AStaticMeshActor>> balloons;
	TWeakObjectPtr<AStaticMeshActor> rainbow;
	TWeakObjectPtr<class UMaterialInstanceDynamic> rainbowPaint;
	float butterflyTimer = 1.0f;
	float partyTimer = 0.0f;
	float age = 0.0f;
	int32 partyShown = -1;
};

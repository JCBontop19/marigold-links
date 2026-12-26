// HoleBlooms.h
// The color of one hole. Every hole has its own flowers and flowering bushes in patches of three
// kinds: the first come back when the hole is no longer neglected, the next when it is in decent
// shape, and the last when it is close to restored.
// The places are filled in by the course install script. In the editor everything is shown.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "HoleBlooms.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

USTRUCT(BlueprintType)
struct GOLFGAME_API FBloomSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	TObjectPtr<UStaticMesh> mesh;

	// 0, 1 or 2: how good the hole has to look first.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	int32 stage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	int32 cullDistance = 16000;

	// World places.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	TArray<FTransform> places;
};

UCLASS()
class GOLFGAME_API AHoleBlooms : public AActor
{
	GENERATED_BODY()

public:
	AHoleBlooms();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	int32 holeNumber = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blooms")
	TArray<FBloomSet> sets;

	// Condition a hole needs for each stage. A stage goes away again a little below that.
	static constexpr float stageCondition[3] = { 0.30f, 0.50f, 0.70f };
	static constexpr float stageSlack = 0.06f;

	virtual void OnConstruction(const FTransform& transform) override;
	virtual void Tick(float deltaTime) override;

	// How many stages show right now: 0 to 3.
	int32 GetStagesShown() const { return stagesShown; }

	// A flower that is out right now, somewhere within reach. For butterflies.
	bool FindFlower(const FVector& around, float reachCm, FVector& outPlace) const;

protected:
	virtual void BeginPlay() override;

private:
	void Build();
	void ShowStages(int32 count);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> parts;

	TArray<int32> partStages;
	int32 stagesShown = 3;
};

// Anything in the level can belong to an upgrade: tag it Upgrade.<Name> to show it only once the
// upgrade is bought, or Until.<Name> to show it only before that. ClearGrass keeps the long grass off it.
UCLASS()
class GOLFGAME_API UUpgradePartsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UUpgradePartsSubsystem, STATGROUP_Tickables); }

	// False for something that belongs to an upgrade nobody has bought yet (or has bought, for Until).
	static bool IsPartShown(const AActor& actor);

private:
	float timer = 0.0f;
	int32 lastOwned = -1;
};

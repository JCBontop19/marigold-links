// JobSpot.h
// A divot, ball mark, lost ball, piece of litter, or the cup on a green. Spawned from the job list.
// AJobStation is the other half: the bins, the compost bin, the fuel can and the grindstone.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Subsystems/WorldSubsystem.h"
#include "Systems/CourseJobsSystem.h"
#include "JobSpot.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class GOLFGAME_API AJobSpot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AJobSpot();
	void Setup(const FCourseJob& job);
	int32 GetJobId() const { return jobId; }

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> mesh;

	UPROPERTY()
	TObjectPtr<UBoxComponent> interactBox;

	int32 jobId = 0;
	ECourseJob kind = ECourseJob::Divot;
};

UENUM(BlueprintType)
enum class EJobStation : uint8
{
	Bin,
	CompostBin,
	FuelCan,
	Grindstone,
	Tee,         // a peg at a tee that flowers can be bought for
	Pin          // the flagstick of a hole: cuts a fresh cup, or moves the pin
};

UCLASS()
class GOLFGAME_API AJobStation : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AJobStation();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	EJobStation kind = EJobStation::Bin;

	// Tees only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Station")
	int32 holeNumber = 0;

	// Tees: nothing, a sign, or the flowers.
	void RefreshTee();

	// Pins: an invisible box round the whole flagstick.
	void SetupPin(int32 inHoleNumber);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<UStaticMeshComponent> mesh;

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;
};

// Keeps one AJobSpot for every job on the list, and stands the flags where the cups are.
UCLASS()
class GOLFGAME_API UJobSpotSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;

private:
	UFUNCTION()
	void HandleJobsChanged();

	void RefreshSigns();
	TArray<TWeakObjectPtr<AJobStation>> tees;
	TMap<TWeakObjectPtr<class ATextRenderActor>, FString> signs;   // and what they said at first
	FDelegateHandle namesHandle;
	FDelegateHandle unitsHandle;
	TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> maps;   // hole and course maps that can show yards or meters

	void PlaceFlags(const UCourseJobsSystem& system);

	struct FFlag
	{
		int32 holeNumber = 0;
		TWeakObjectPtr<AActor> actor;
		FVector start = FVector::ZeroVector;
		TWeakObjectPtr<AJobStation> station;
	};
	TArray<FFlag> flags;
	TArray<TWeakObjectPtr<AJobSpot>> spots;
};

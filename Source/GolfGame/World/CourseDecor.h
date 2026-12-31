// CourseDecor.h
// Decorating the course. B opens the garden catalogue, a see-through copy shows where the piece would
// stand, and anything placed can be picked up again, moved or sold. Fairways, greens, tees, paths and
// steep ground stay clear.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "CourseDecor.generated.h"

class AStaticMeshActor;
class APlayerController;
class UBoxComponent;
class UGolfSaveGame;
class UStaticMeshComponent;

USTRUCT(BlueprintType)
struct GOLFGAME_API FCourseDecor
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Decor")
	int32 id = 0;

	// Index into UCourseDecorSystem::items.
	UPROPERTY(BlueprintReadOnly, Category = "Decor")
	int32 item = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Decor")
	FVector location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Decor")
	float yaw = 0.0f;

	// Index into UCourseDecorSystem::paints, for pieces that can be painted.
	UPROPERTY(BlueprintReadOnly, Category = "Decor")
	int32 color = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDecorChanged);

// What stands where, and what it costs. Saved with the game.
UCLASS()
class GOLFGAME_API UCourseDecorSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	struct FItem
	{
		const TCHAR* name;
		const TCHAR* mesh;     // under /Game/Models
		int32 cost;
		float scale;
		float radius;          // cm kept free of other pieces
		bool hasLight;
		int32 compost;         // price in compost instead, 0 = cash only
		int32 restored;        // restored holes needed
		bool hasColors = false;
	};
	static constexpr int32 itemCount = 12;
	static const FItem items[itemCount];

	struct FPaint
	{
		const TCHAR* name;
		const TCHAR* hex;
	};
	static constexpr int32 paintCount = 8;
	static const FPaint paints[paintCount];

	// Paints every slot called Paint.
	static void ApplyPaint(UStaticMeshComponent& mesh, int32 color);

	static constexpr int32 maxPieces = 120;
	static constexpr float moodPerPiece = 0.004f;   // satisfaction of the nearest hole
	static constexpr float maxMood = 0.04f;

	UPROPERTY(BlueprintAssignable, Category = "Decor")
	FOnDecorChanged onDecorChanged;

	UFUNCTION(BlueprintPure, Category = "Decor")
	TArray<FCourseDecor> GetPieces() const { return pieces; }
	const FCourseDecor* FindPiece(int32 id) const;

	// Pays unless isFree (putting something back down). payCompost takes the compost price.
	UFUNCTION(BlueprintCallable, Category = "Decor")
	bool Place(int32 item, const FVector& location, float yaw, bool isFree, bool payCompost = false, int32 color = 0);
	bool CanAfford(int32 item, bool payCompost) const;

	UFUNCTION(BlueprintCallable, Category = "Decor")
	bool Remove(int32 id);

	// Golfers like a pretty hole. Counted by which green is nearest.
	float GetMood(int32 holeNumber) const;
	void SetGreens(const TMap<int32, FVector>& inGreens) { greens = inGreens; }

	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UPROPERTY()
	TArray<FCourseDecor> pieces;

	TMap<int32, FVector> greens;
	int32 nextId = 1;
};

UCLASS()
class GOLFGAME_API ADecorPiece : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ADecorPiece();
	void Setup(const FCourseDecor& piece);
	int32 GetPieceId() const { return pieceId; }

	virtual bool CanInteract_Implementation(APawn* interactor) const override;
	virtual FText GetInteractPrompt_Implementation(APawn* interactor) const override;
	virtual void Interact_Implementation(APawn* interactor) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> mesh;

	int32 pieceId = 0;
};

UCLASS()
class GOLFGAME_API UCourseDecorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCourseDecorSubsystem, STATGROUP_Tickables); }

	void StartPlacing(int32 item, bool payCompost = false);

	// Takes a placed piece in hand. Free to put down, and Q puts it back where it was.
	void PickUp(int32 id);

	// Before a save: what is being moved goes back to where it stood.
	void PutBackHeld();

	bool IsPlacing() const { return heldItem >= 0; }
	FText GetHudPrompt() const;

	// Why nothing may stand here, or empty when it may.
	FText GetProblem(const FVector& location, const FVector& normal, const AActor* ground, int32 item) const;

private:
	UFUNCTION()
	void HandleDecorChanged();

	void Aim(const APlayerController& controller);
	void Stop(bool putBack);

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> ghost;

	TArray<TWeakObjectPtr<ADecorPiece>> actors;
	int32 heldItem = -1;
	bool isMoving = false;
	bool isPayingCompost = false;
	FCourseDecor movedFrom;
	float heldYaw = 0.0f;
	int32 heldColor = 0;
	FVector spot = FVector::ZeroVector;
	FText problem;
	bool hasSpot = false;
};

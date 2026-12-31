// ClubhouseDecorSubsystem.h
// The clubhouse as the player sees it: opens rooms, stands the placed furniture in them (also after a
// load), and runs placing and moving with a see-through copy that snaps to the floor grid.
//
// Room actors are driven by tags. Room.Kitchen.Closed is shown until the kitchen is built (the door),
// Room.Kitchen.Open after. The part in the middle is the room ID.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/GolfTypes.h"
#include "ClubhouseDecorSubsystem.generated.h"

class AFurniturePiece;
class APawn;
class APlayerController;
class AStaticMeshActor;
class UClubhouseSystem;
class UFurnitureItemData;

UCLASS()
class GOLFGAME_API UClubhouseDecorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UClubhouseDecorSubsystem, STATGROUP_Tickables); }

	// Hands the player a new piece. Nothing is paid until it is put down.
	void StartPlacing(UFurnitureItemData* item);

	// Lets the player pick up what is already there.
	void StartArranging();

	// Takes a placed piece in hand. Putting it back down is free, and Q returns it to where it was.
	void PickUp(const FPlacedItem& piece);

	// Before a save: what is being moved goes back to where it stood.
	void PutBackHeld();

	bool IsArranging() const { return isArranging && !heldItem; }
	bool IsBusy() const { return isArranging || heldItem != nullptr; }

	// The player is standing on or beside a room that is open.
	bool IsPlayerInOpenRoom() const;

	// What the HUD should say, empty when nothing is going on. hasFocus = a piece is being looked at.
	FText GetHudPrompt(bool hasFocus) const;

private:
	UFUNCTION()
	void HandleRoomBuilt(FName roomID);

	UFUNCTION()
	void HandleItemPlaced(FPlacedItem newItem);

	UFUNCTION()
	void HandleItemRemoved(FPlacedItem oldItem);

	UFUNCTION()
	void RebuildAll();

	UClubhouseSystem* GetClubhouse() const;
	void ApplyRoomActors();
	void SpawnPiece(const FPlacedItem& piece);
	FTransform GetPieceTransform(const FPlacedItem& piece) const;

	void SetHeld(UFurnitureItemData* item, bool isMove);
	void StopHolding();
	void AimGhost(const APlayerController* controller, const APawn* pawn);
	void PutDown();
	void Finish();
	void SetPlayerReach(bool canReach);

	UPROPERTY()
	TArray<TObjectPtr<AFurniturePiece>> pieces;

	UPROPERTY()
	TObjectPtr<UFurnitureItemData> heldItem;

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> ghost;

	// Where a piece that is being moved came from.
	UPROPERTY()
	FPlacedItem movedFrom;

	bool isMoving = false;
	bool skipPress = false;
	bool isArranging = false;
	bool canPutDown = false;
	bool ghostLooksGood = true;
	FPlacedItem aimed;
	int32 heldTurns = 0;
	float savedReach = 0.0f;
};

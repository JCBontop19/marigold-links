// ClubhouseSystem.h
// Port of the ClubhouseSystem autoload: clubhouse tier, buildable rooms, furniture placement.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "ClubhouseSystem.generated.h"

class UGolfSaveGame;

class URoomData;
class UFurnitureItemData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRoomBuilt, FName, roomID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnItemPlaced, FPlacedItem, item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnItemRemoved, FPlacedItem, item);

UCLASS()
class GOLFGAME_API UClubhouseSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintAssignable, Category = "Clubhouse")
	FOnRoomBuilt onRoomBuilt;

	UPROPERTY(BlueprintAssignable, Category = "Clubhouse")
	FOnItemPlaced onItemPlaced;

	UPROPERTY(BlueprintAssignable, Category = "Clubhouse")
	FOnItemRemoved onItemRemoved;

	// Loaded from the data registry. Public so tests can substitute their own rooms.
	UPROPERTY(BlueprintReadOnly, Category = "Clubhouse")
	TArray<TObjectPtr<URoomData>> allRooms;

	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	int32 GetClubhouseTier() const { return clubhouseTier; }

	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	URoomData* GetRoomData(FName roomID) const;

	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	bool IsRoomBuilt(FName roomID) const { return builtRooms.Contains(roomID); }

	// Tier requirement met and not already built. (Cash is checked when building.)
	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	bool CanUnlock(FName roomID) const;

	// Restored holes still missing before the room can be built. Empty when there are enough.
	FText GetLockReason(FName roomID) const;

	UFUNCTION(BlueprintCallable, Category = "Clubhouse")
	bool BuildRoom(FName roomID);

	UFUNCTION(BlueprintCallable, Category = "Clubhouse")
	bool UpgradeClubhouseTier(int32 cost);

	// --- Tuning ---
	static constexpr int32 renovationCost = 600;           // clubhouse tier 0 to 1, which the bar needs
	static constexpr int32 comfortForFullEffect = 80;      // more furniture than this only looks nice
	static constexpr float spendPerGuest = 2.0f;           // dollars per open room at average comfort
	static constexpr float maxSatisfactionBonus = 0.05f;

	// Built room, item allowed there, inside the floor grid, and not on top of something else.
	// Cash is not checked.
	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	bool CanPlaceItem(const UFurnitureItemData* item, FName roomID, FIntPoint gridPosition, int32 quarterTurns = 0) const;

	// Footprint after turning: odd quarter turns swap the sides. Never smaller than 1 x 1.
	static FIntPoint GetFootprint(const UFurnitureItemData* item, int32 quarterTurns);

	// Comfort of everything placed so far.
	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	int32 GetComfort() const;

	// What this many guests spend in the kitchen and bar in a day. 0 while both are shut.
	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	int32 GetDailyIncome(int32 guests) const;

	// Added to every hole's satisfaction, 0 to maxSatisfactionBonus.
	UFUNCTION(BlueprintPure, Category = "Clubhouse")
	float GetSatisfactionBonus() const;

	// Fails if: room not built, item not allowed in this room, footprint overlaps an
	// existing item, or the player cannot afford it. isFree puts back something already paid for.
	UFUNCTION(BlueprintCallable, Category = "Clubhouse")
	bool PlaceItem(UFurnitureItemData* item, FName roomID, FIntPoint gridPosition, int32 quarterTurns = 0, bool isFree = false);

	// Removes the item occupying that grid cell. No refund.
	UFUNCTION(BlueprintCallable, Category = "Clubhouse")
	bool RemoveItem(FName roomID, FIntPoint gridPosition);

	UFUNCTION(BlueprintCallable, Category = "Clubhouse")
	TArray<FPlacedItem> GetItemsInRoom(FName roomID) const;

	// Save and load (called by UGolfSaveSubsystem). ReadFromSave restores the data only; it does not
	// fire onRoomBuilt / onItemPlaced, so furniture actors must be rebuilt from onGameLoaded.
	// New Game: put this system back to its starting state (subsystems survive level changes).
	void ResetToNewGame();

	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UPROPERTY()
	int32 clubhouseTier = 0;

	UPROPERTY()
	TSet<FName> builtRooms;

	UPROPERTY()
	TArray<FPlacedItem> placedItems;
};

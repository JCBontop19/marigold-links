// GolfSaveSubsystem.h
// Save and load for all the game-instance systems. There are three slots, and the player is always in
// one of them. That slot is written every morning, on Save, and on the way back to the main menu.
// Each slot also has a copy from this morning, "<slot>_Morning", for starting the day over.
//
// Without a slot (the course opened straight from the editor) it writes "Auto", which no menu shows,
// so testing never touches a real game.
//
// After a load it fires onGameLoaded. Anything that only updates on events (HUD, sun, furniture
// actors, doors) should bind to it and refresh from the systems.
//
// Console: golf.Save [slot], golf.Load [slot]

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "GolfSaveSubsystem.generated.h"

// What a slot has in it, for the menus.
USTRUCT(BlueprintType)
struct GOLFGAME_API FGolfSlotInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	bool isUsed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	FString clubName;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	int32 day = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	int32 cash = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	FDateTime savedAt;

	// "November 28 at 1:56 PM"
	FString GetWhen() const;
};

// Which slot was played last. Kept apart from the slots, in "Profile".
UCLASS()
class GOLFGAME_API UGolfSaveProfile : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString lastSlot;

	// The autosave of older versions has been moved into a slot of its own.
	UPROPERTY()
	bool hasMovedAutosave = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGameLoaded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameSaved, FString, slotName);

UCLASS()
class GOLFGAME_API UGolfSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UPROPERTY(BlueprintAssignable, Category = "Save")
	FOnGameLoaded onGameLoaded;

	UPROPERTY(BlueprintAssignable, Category = "Save")
	FOnGameSaved onGameSaved;

	UFUNCTION(BlueprintCallable, Category = "Save")
	bool SaveToSlot(const FString& slotName = TEXT("Slot1"));

	// Returns false (and changes nothing) if the slot is missing, unreadable, or from a newer version.
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool LoadFromSlot(const FString& slotName = TEXT("Slot1"));

	UFUNCTION(BlueprintPure, Category = "Save")
	bool DoesSaveExist(const FString& slotName = TEXT("Slot1")) const;

	UFUNCTION(BlueprintCallable, Category = "Save")
	bool DeleteSave(const FString& slotName = TEXT("Slot1"));

	// For a load menu: day, cash and the local save time of a slot. False if the slot is missing.
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool GetSaveInfo(const FString& slotName, int32& day, int32& cash, FString& savedAtLocal) const;

	UFUNCTION(BlueprintCallable, Category = "Save")
	FGolfSlotInfo GetSlotInfo(const FString& slotName) const;

	// The slot being played, or empty when the course was opened without the menu.
	UFUNCTION(BlueprintPure, Category = "Save")
	FString GetCurrentSlot() const { return currentSlot; }

	// Writes the slot being played.
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool SaveCurrent();

	// A new game, once the player has picked who they are: this morning is what Restart Day goes back to.
	void SaveFirstMorning();

	UFUNCTION(BlueprintPure, Category = "Save")
	bool CanRestartDay() const;

	// Remembers this morning's copy. Open the course level afterwards, like for Continue.
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SetPendingRestartDay();

	// New Game in a slot the player picked. Replaces whatever was in it.
	UFUNCTION(BlueprintCallable, Category = "Save")
	void StartNewGameInSlot(const FString& slotName);

	// Slot names the menus use, in display order: Slot1, Slot2, Slot3.
	UFUNCTION(BlueprintPure, Category = "Save")
	TArray<FString> GetSlotNames() const;

	// "Day 3 - $1,300 - 2026-11-15 22:40", or "Empty" if the slot has no save.
	UFUNCTION(BlueprintCallable, Category = "Save")
	FText GetSlotLabel(const FString& slotName) const;

	// What Continue opens: the slot played last, or the newest one if that is gone. Empty if there are none.
	UFUNCTION(BlueprintCallable, Category = "Save")
	FString GetMostRecentSlot() const;

	// Continue button: remember a slot, open the course level, and the course calls
	// LoadPendingSlot() in its BeginPlay. The subsystem survives the level change.
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SetPendingLoadSlot(const FString& slotName);

	// Loads the remembered slot (once) and clears it. Returns false if nothing was pending
	// or the load failed. Safe to call on every course BeginPlay.
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool LoadPendingSlot();

	// New Game without picking a slot: takes the first empty one. Resets every system to its starting state and fires onGameLoaded so the
	// HUD and actors refresh. Call it before Open Level on New Game (and after Quit to Menu is fine).
	UFUNCTION(BlueprintCallable, Category = "Save")
	void StartNewGame();

private:
	FString pendingLoadSlot;
	FString currentSlot;

	bool WriteSlot(const FString& slotName);
	void SetCurrentSlot(const FString& slotName);
	void MoveOldAutosave();
	void ResetSystems();

	UPROPERTY()
	TObjectPtr<UGolfSaveProfile> profile;

	UFUNCTION()
	void HandleDayStarted(int32 newDay);
};

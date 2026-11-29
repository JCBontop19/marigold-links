// GolfSaveSubsystem.h
// Save and load for all the game-instance systems. Autosaves to the "Auto" slot at the start of
// every day (the cut mask is empty then, so nothing is lost). Manual saves go to any slot name.
//
// After a load it fires onGameLoaded. Anything that only updates on events (HUD, sun, furniture
// actors, doors) should bind to it and refresh from the systems.
//
// Console: golf.Save [slot], golf.Load [slot]

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GolfSaveSubsystem.generated.h"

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

	// Slot names the menus use, in display order: Auto, Slot1, Slot2, Slot3.
	UFUNCTION(BlueprintPure, Category = "Save")
	TArray<FString> GetSlotNames() const;

	// "Day 3 - $1,300 - 2026-11-15 22:40", or "Empty" if the slot has no save.
	UFUNCTION(BlueprintCallable, Category = "Save")
	FText GetSlotLabel(const FString& slotName) const;

	// The most recently written slot among GetSlotNames(), or an empty string if none exist
	// (for a Continue button on a future main menu).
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

	// New Game button: resets every system to its starting state and fires onGameLoaded so the
	// HUD and actors refresh. Call it before Open Level on New Game (and after Quit to Menu is fine).
	UFUNCTION(BlueprintCallable, Category = "Save")
	void StartNewGame();

private:
	FString pendingLoadSlot;

	UFUNCTION()
	void HandleDayStarted(int32 newDay);
};

// CourseManager.h
// Port of the CourseManager autoload. Owns cash, equipment tier, and per-hole runtime state.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "CourseManager.generated.h"

class UGolfSaveGame;

class UHoleData;
class UEquipmentData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCashChanged, int32, newCash);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHoleUnlocked, int32, holeNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEquipmentTierChanged, int32, newTier);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHoleConditionChanged, int32, holeNumber, EConditionStat, stat);

struct FCourseLandmark
{
	const TCHAR* name = TEXT("");
	FName upgrade;               // kept with the other upgrades, so it is saved with them
	int32 price = 0;
	float offeredAt = 0.5f;      // condition of the hole before anybody starts building
};

UCLASS()
class GOLFGAME_API UCourseManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static constexpr int32 startingCash = 500;

	// Every hole is open from the first day, but run-down. At this overall condition it counts as restored.
	static constexpr float restoredAt = 0.75f;
	static constexpr float restoredSatisfaction = 0.05f;   // a lasting extra for that hole
	static constexpr int32 restoredReward = 150;

	// --- Events (HUD and panels bind to these instead of polling) ---
	UPROPERTY(BlueprintAssignable, Category = "Course")
	FOnCashChanged onCashChanged;

	UPROPERTY(BlueprintAssignable, Category = "Course")
	FOnHoleUnlocked onHoleUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "Course")
	FOnHoleUnlocked onHoleRestored;

	UPROPERTY(BlueprintAssignable, Category = "Course")
	FOnEquipmentTierChanged onEquipmentTierChanged;

	UPROPERTY(BlueprintAssignable, Category = "Course")
	FOnHoleConditionChanged onHoleConditionChanged;

	// --- Cash ---
	UFUNCTION(BlueprintPure, Category = "Course")
	int32 GetPlayerCash() const { return playerCash; }

	UFUNCTION(BlueprintCallable, Category = "Course")
	void AddCash(int32 amount);

	// Fails (returns false, changes nothing) if the player cannot afford it.
	UFUNCTION(BlueprintCallable, Category = "Course")
	bool TrySpendCash(int32 amount);

	// --- Equipment ---
	UFUNCTION(BlueprintPure, Category = "Course")
	int32 GetOwnedEquipmentTier() const { return ownedEquipmentTier; }

	// Fails if the tier is already owned (or lower) or the player cannot afford it.
	UFUNCTION(BlueprintCallable, Category = "Course")
	bool PurchaseEquipment(UEquipmentData* equipment);

	// Which mower is in the player's hands: a tier, noMower for empty hands, or bestMower in levels
	// without a barn (the mower is then always there). Set by URideSubsystem.
	static constexpr int32 noMower = -1;
	static constexpr int32 bestMower = -2;
	void SetMowerInUse(int32 tier);

	UFUNCTION(BlueprintPure, Category = "Course")
	int32 GetMowerInUse() const { return mowerInUse == bestMower ? ownedEquipmentTier : mowerInUse; }

	// The equipment data asset for the mower in use (tier 0 with empty hands, null if none matches).
	// The mower reads cutRadiusCm and moveSpeedMultiplier from this.
	UFUNCTION(BlueprintPure, Category = "Course")
	UEquipmentData* GetOwnedEquipmentData() const;

	// Debug and testing: set the owned tier directly (no cost) and fire the change event.
	// Console: golf.SetTier <n>
	UFUNCTION(BlueprintCallable, Category = "Course|Debug")
	void DebugSetEquipmentTier(int32 newTier);

	// Debug and testing: unlock every hole for free. Console: golf.UnlockAll
	UFUNCTION(BlueprintCallable, Category = "Course|Debug")
	void DebugUnlockAllHoles();

	// --- Holes ---
	UFUNCTION(BlueprintCallable, Category = "Course")
	TArray<UHoleData*> GetAllHoleData() const;

	UFUNCTION(BlueprintPure, Category = "Course")
	UHoleData* GetHoleData(int32 holeNumber) const;

	UFUNCTION(BlueprintCallable, Category = "Course")
	bool GetHoleState(int32 holeNumber, FHoleState& outState) const;

	UFUNCTION(BlueprintPure, Category = "Course")
	bool IsHoleUnlocked(int32 holeNumber) const;

	UFUNCTION(BlueprintPure, Category = "Course")
	bool CanUnlockHole(int32 holeNumber) const;

	UFUNCTION(BlueprintCallable, Category = "Course")
	bool TryUnlockHole(int32 holeNumber);

	UFUNCTION(BlueprintPure, Category = "Course")
	int32 GetUnlockedHoleCount() const;

	// Unlocked holes whose HoleData has countsForRevenue (used by the daily revenue calc).
	UFUNCTION(BlueprintPure, Category = "Golf|Course")
	int32 GetRevenueHoleCount() const;

	UFUNCTION(BlueprintPure, Category = "Course")
	TArray<int32> GetUnlockedHoleNumbers() const;

	// --- Conditions ---
	UFUNCTION(BlueprintPure, Category = "Course")
	float GetCondition(int32 holeNumber, EConditionStat stat) const;

	// --- What opens when ---
	// Empty when it can be bought, otherwise what is still missing: "Restore 2 more holes".
	FText GetLockReason(const UEquipmentData* equipment) const;
	FText GetRestoreReason(int32 restoredNeeded) const;

	// Everything that this many restored holes makes available, "Golf Cart, Kitchen".
	FString GetOpenedBy(int32 restored) const;

	// --- Names the player gave ---
	UFUNCTION(BlueprintPure, Category = "Course")
	FString GetClubName() const { return clubName.IsEmpty() ? FString(TEXT("Marigold Links")) : clubName; }

	UFUNCTION(BlueprintPure, Category = "Course")
	FString GetHoleName(int32 holeNumber) const;

	// An empty name goes back to the original.
	void SetClubName(const FString& name) { clubName = name.TrimStartAndEnd().Left(maxNameLength); onNamesChanged.Broadcast(); }
	void SetHoleName(int32 holeNumber, const FString& name);
	static constexpr int32 maxNameLength = 22;
	FSimpleMulticastDelegate onNamesChanged;

	// Fairway, rough and green together, weighted the way golfers do. 0 to 1.
	UFUNCTION(BlueprintPure, Category = "Course")
	float GetHoleCondition(int32 holeNumber) const;

	UFUNCTION(BlueprintPure, Category = "Course")
	bool IsRestored(int32 holeNumber) const;

	UFUNCTION(BlueprintPure, Category = "Course")
	int32 GetRestoredCount() const;

	// Called once a day at close. Marks holes that reached restoredAt, pays for each, and returns them.
	TArray<int32> CheckRestoredHoles();

	// --- Landmarks: a ruin on the hole that has to be rebuilt before the hole counts as restored ---
	static const FCourseLandmark* GetLandmark(int32 holeNumber);
	bool IsLandmarkReady(int32 holeNumber) const;    // also true for a hole without one
	bool RebuildLandmark(int32 holeNumber);          // pays for it

	// Adds delta to the stat, clamped to 0.0 - 1.0.
	UFUNCTION(BlueprintCallable, Category = "Course")
	void ApplyConditionChange(int32 holeNumber, EConditionStat stat, float delta);

	// Save and load (called by UGolfSaveSubsystem).
	// New Game: put this system back to its starting state (subsystems survive level changes).
	void ResetToNewGame();

	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	FHoleState* FindHoleState(int32 holeNumber);
	UPROPERTY()
	FString clubName;

	UPROPERTY()
	TArray<FString> holeNames;

	static FHoleState MakeStartingState(const UHoleData& hole);
	const FHoleState* FindHoleState(int32 holeNumber) const;

	UPROPERTY()
	TArray<TObjectPtr<UHoleData>> holeDataList;

	UPROPERTY()
	TArray<FHoleState> holeStates;

	UPROPERTY()
	int32 playerCash = startingCash;

	UPROPERTY()
	int32 ownedEquipmentTier = 0;

	int32 mowerInUse = bestMower;
};

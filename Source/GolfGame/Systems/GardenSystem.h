// GardenSystem.h
// Weeds, compost and marigold beds.
//
//   Weeds:   each new day an unlocked hole can sprout weeds, more often when its rough is neglected.
//            Every weed costs the hole a little satisfaction. Pulling one gives 1 compost and
//            restores a little rough.
//   Beds:    each hole has one bed. Planting it costs compost and lifts satisfaction for good.
//
// The spots themselves are AGardenSpot actors in the level; this system only owns the state.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "GardenSystem.generated.h"

class UCourseManager;
class UGolfSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGardenChanged, int32, holeNumber);

UCLASS()
class GOLFGAME_API UGardenSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// --- Tuning ---
	static constexpr int32 weedSlots = 5;                 // AGardenSpot weeds per hole
	static constexpr float weedChanceKept = 0.15f;        // per empty slot per day, perfect rough
	static constexpr float weedChanceNeglected = 0.60f;   // same, rough at 0
	static constexpr float weedPenalty = 0.01f;           // satisfaction per weed
	static constexpr float weedRoughRestore = 0.02f;      // rough condition per weed pulled
	static constexpr int32 bedCost = 4;                   // compost
	static constexpr int32 feedCost = 10;                 // compost for one hole
	static constexpr float feedRestore = 0.10f;           // fairway and green, by the next morning
	static constexpr int32 sackPrice = 3;                 // per compost, at the store
	static constexpr float bedBonus = 0.05f;              // satisfaction once planted

	UPROPERTY(BlueprintAssignable, Category = "Garden")
	FOnGardenChanged onGardenChanged;

	// Fires only when the player pulls a weed (daily goals count these).
	UPROPERTY(BlueprintAssignable, Category = "Garden")
	FOnGardenChanged onWeedPulled;

	UFUNCTION(BlueprintPure, Category = "Garden")
	bool HasWeed(int32 holeNumber, int32 slot) const;

	UFUNCTION(BlueprintPure, Category = "Garden")
	bool IsBedPlanted(int32 holeNumber) const;

	UFUNCTION(BlueprintPure, Category = "Garden")
	int32 GetCompost() const { return compost; }

	// Weeds on unlocked holes.
	UFUNCTION(BlueprintPure, Category = "Garden")
	int32 GetWeedCount() const;

	// Bed bonus minus weed penalty.
	UFUNCTION(BlueprintPure, Category = "Garden")
	float GetSatisfactionModifier(int32 holeNumber) const;

	UFUNCTION(BlueprintCallable, Category = "Garden")
	bool PullWeed(int32 holeNumber, int32 slot);

	// Fails if already planted, the hole is locked, or there is not enough compost.
	UFUNCTION(BlueprintCallable, Category = "Garden")
	bool PlantBed(int32 holeNumber);

	// Console: golf.GrowWeeds (every slot on every unlocked hole), golf.AddCompost <n>
	void DebugGrowAll();
	// Stops at what the compost bins hold.
	void AddCompost(int32 amount);

	UFUNCTION(BlueprintPure, Category = "Garden")
	int32 GetCompostRoom() const;

	bool SpendCompost(int32 amount);

	// Works overnight. Once per hole and day.
	UFUNCTION(BlueprintCallable, Category = "Garden")
	bool FeedHole(int32 holeNumber);

	UFUNCTION(BlueprintPure, Category = "Garden")
	bool IsFed(int32 holeNumber) const { return fedHoles.Contains(holeNumber); }

	void StartNewDay();
	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UCourseManager* GetCourse() const;

	UPROPERTY()
	TArray<int32> fedHoles;

	// A new game starts overgrown. Hole 1 is a little kinder.
	static int32 GetStartingWeeds(int32 holeNumber) { return holeNumber == 1 ? 0b10101 : (1 << weedSlots) - 1; }
	FGardenState* FindState(int32 holeNumber);
	const FGardenState* FindState(int32 holeNumber) const;

	UPROPERTY()
	TArray<FGardenState> states;

	UPROPERTY()
	int32 compost = 0;
};

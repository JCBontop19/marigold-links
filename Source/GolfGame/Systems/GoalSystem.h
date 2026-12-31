// GoalSystem.h
// Two or three small optional goals each day. They are never required: missing one costs nothing.
//
// Goals are rolled when a new day starts (after the hazard roll, before the autosave) from what the
// course can actually offer that day, and paid out at the start of Close:
//   MowHole       mow most of one unlocked hole's fairway (cut-mask coverage at close)
//   TendHazards   rake bunkers and clean ponds (only offered when some need it)
//   PullWeeds     pull weeds (only offered when there are some)
//   Guests        reach a number of paying guests
//   Satisfaction  reach an average satisfaction percentage

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "GoalSystem.generated.h"

class UGolfSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGoalsChanged);

UCLASS()
class GOLFGAME_API UGoalSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Tuning ---
	static constexpr int32 maxGoalsPerDay = 3;
	static constexpr int32 mowCoveragePercent = 70;
	static constexpr int32 mowReward = 40;
	static constexpr int32 hazardRewardEach = 20;
	static constexpr int32 weedReward = 30;
	static constexpr int32 guestsReward = 50;
	static constexpr float satisfactionReputation = 0.02f;

	UPROPERTY(BlueprintAssignable, Category = "Goals")
	FOnGoalsChanged onGoalsChanged;

	UFUNCTION(BlueprintPure, Category = "Goals")
	TArray<FDailyGoal> GetGoals() const { return goals; }

	// One for the week and one for the season.
	UFUNCTION(BlueprintPure, Category = "Goals")
	TArray<FDailyGoal> GetLongGoals() const { return longGoals; }

	static constexpr int32 weekDays = 7;
	static constexpr int32 seasonDays = 28;

	// All nine holes restored and four and a half stars. True once, until TakeEnding is called.
	bool IsEndingReady() const { return isEndingReady; }
	void TakeEnding() { isEndingReady = false; hasSeenEnding = true; }

	// "Rake or clean 2 hazards (1/2)"
	UFUNCTION(BlueprintPure, Category = "Goals")
	FText GetGoalText(const FDailyGoal& goal) const;

	// Every goal on its own line, done ones marked. Empty when there are none (for one HUD text block).
	UFUNCTION(BlueprintPure, Category = "Goals")
	FText GetGoalsSummary() const;

	// Called by DayCycle once per new day.
	void StartNewDay();

	// Called by DayCycle at close, after the guests are counted. Marks goals done, moves reputation,
	// and returns the cash earned (the caller adds it to the day's net).
	int32 EvaluateDay(const FGuestDayResult& result);

	// Removes today's goals (used by GolfSystemTest so its cash sums stay exact).
	void ClearGoals();

	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UFUNCTION()
	void HandleHazardTended(int32 holeNumber);

	UFUNCTION()
	void HandleWeedPulled(int32 holeNumber);

	void CountOne(EGoalType type);

	UFUNCTION()
	void HandleJobsChanged();

	void RefreshLongGoals();
	int32 EvaluateLongGoals(const FGuestDayResult& result);
	FDailyGoal MakeLongGoal(int32 days, int32 today) const;

	UPROPERTY()
	TArray<FDailyGoal> goals;

	UPROPERTY()
	TArray<FDailyGoal> longGoals;

	bool hasSeenEnding = false;
	bool isEndingReady = false;
};

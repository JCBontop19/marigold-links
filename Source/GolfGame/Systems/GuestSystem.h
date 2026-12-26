// GuestSystem.h
// Guests and satisfaction. Replaces the flat per-hole revenue placeholder.
//
// How a day works (run once by DayCycle at the start of Close processing, BEFORE staff maintenance
// and natural decay, so guests play on the course as the player left it):
//
//   satisfaction (per hole)  = fairway*0.35 + rough*0.15 + green*0.50   (each condition 0..1)
//                              minus hazards, weeds and a fee that is too high, plus beds, comfort
//                              and a little extra for a restored hole
//   arrivals (per hole)      = baseGuestsPerHole * lerp(0.4, 1.4, reputation) * how good the fee looks
//   paying guests (per hole) = round(arrivals * lerp(minPlayFraction, 1, satisfaction squared))
//   revenue                  = paying guests * the green fee the player set
//
// Squaring matters: nine neglected holes barely pay for themselves, nine good ones pay well.
// Reputation (0..1, shown as half a star to five) drifts toward the day's average satisfaction.
// Members join once the reputation is good, and pay dues every seventh day.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "GuestSystem.generated.h"

class UCourseManager;
class UGolfSaveGame;

UCLASS()
class GOLFGAME_API UGuestSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// --- Tuning ---
	static constexpr float fairwayWeight = 0.35f;
	static constexpr float roughWeight = 0.15f;
	static constexpr float greenWeight = 0.50f;
	static constexpr int32 baseGuestsPerHole = 6;
	static constexpr int32 defaultFee = 20;
	static constexpr int32 minFee = 5;
	static constexpr int32 maxFee = 80;
	static constexpr int32 feeStep = 5;
	static constexpr float maxFeePenalty = 0.25f;          // satisfaction lost at twice the expected fee
	static constexpr int32 costPerHole = 10;               // water, power and seed, every day
	static constexpr int32 costPerGuest = 4;
	static constexpr float memberReputation = 0.45f;       // members start joining above this
	static constexpr int32 maxMembers = 60;
	static constexpr int32 maxMemberChange = 3;            // per day, up or down
	static constexpr int32 duesPerMember = 25;
	static constexpr int32 duesEveryDays = 7;
	static constexpr float minPlayFraction = 0.10f;        // even a neglected hole keeps some diehards
	static constexpr float minArrivalMultiplier = 0.4f;    // at reputation 0
	static constexpr float maxArrivalMultiplier = 1.4f;    // at reputation 1
	static constexpr float startingReputation = 0.3f;
	static constexpr float reputationRate = 0.2f;          // how fast reputation follows satisfaction

	// 0..1, how happy guests are with this hole right now. 0 for an unknown hole.
	UFUNCTION(BlueprintPure, Category = "Guests")
	float GetHoleSatisfaction(int32 holeNumber) const;

	UFUNCTION(BlueprintPure, Category = "Guests")
	float GetReputation() const { return reputation; }

	// --- Night golf ---
	// Restored holes with the lights on are played while the player sleeps. The money comes in the
	// morning, less the lights, and the greens wear a little.
	static constexpr int32 nightRestored = 7;              // restored holes before it is offered
	static constexpr int32 lightCost = 20;                 // per lit hole and night
	static constexpr float nightCrowd = 0.35f;             // of a day's golfers
	static constexpr float nightWear = 0.03f;              // off the green

	UFUNCTION(BlueprintCallable, Category = "Guests")
	bool ToggleLights(int32 holeNumber);

	UFUNCTION(BlueprintPure, Category = "Guests")
	bool IsLit(int32 holeNumber) const { return litHoles.Contains(holeNumber); }

	// Golfers who would play this hole tonight if it were lit.
	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetNightGuests(int32 holeNumber) const;

	// Called by the day cycle on the way to the next morning.
	void ProcessNight();

	// "Night golf: 7 golfers, $120 after the lights", or empty.
	const FString& GetNightNote() const { return nightNote; }

	// --- Green fee ---
	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetGreenFee() const { return greenFee; }

	UFUNCTION(BlueprintCallable, Category = "Guests")
	void SetGreenFee(int32 newFee) { greenFee = FMath::Clamp(newFee, minFee, maxFee); }

	// What golfers think a round here is worth. Grows with the reputation.
	UFUNCTION(BlueprintPure, Category = "Guests")
	float GetFairFee() const { return FMath::Lerp(12.0f, 42.0f, reputation); }

	// Half stars, 1 to 10.
	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetHalfStars() const { return FMath::Clamp(FMath::RoundToInt(reputation * 10.0f), 1, 10); }

	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetMembers() const { return members; }

	// Every fourteenth day.
	UFUNCTION(BlueprintPure, Category = "Guests")
	static bool IsTournamentDay(int32 day) { return day > 0 && day % 14 == 0; }
	static constexpr float tournamentCrowd = 1.6f;

	// What a golfer on this hole would say about it right now.
	FString GetThought(int32 holeNumber) const;
	FString GetThoughtAnd(int32 holeNumber, bool& isComplaint) const;

	// A practice putt settles the nerves, and the range is worth a trip on its own.
	static constexpr float puttingMood = 0.02f;
	static constexpr float rangeMood = 0.02f;
	static constexpr float comfortMood = 0.01f;            // signs, water at the tees and the like, each
	static constexpr float bucketShare = 0.5f;             // of the golfers buy a bucket of balls
	static int32 GetBucketsWanted(int32 guests, bool hasBays) { return FMath::RoundToInt(guests * bucketShare * (hasBays ? 1.3f : 1.0f)); }

	// Running costs, members and reviews. Called by the day cycle after ProcessDay.
	void FinishReport(FDayReport& report);

	// lerp(0.4, 1.4, reputation)
	UFUNCTION(BlueprintPure, Category = "Guests")
	float GetArrivalMultiplier() const;

	// Paying guests this hole would draw if the day closed right now (for UI previews).
	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetExpectedGuests(int32 holeNumber) const;

	// Result of the most recent day (zeros before the first close).
	UFUNCTION(BlueprintPure, Category = "Guests")
	FGuestDayResult GetLastResult() const { return lastResult; }

	// Runs the day: counts guests and revenue over every unlocked revenue hole, then moves
	// reputation. Called by DayCycle; changes reputation, so call it once per day.
	UFUNCTION(BlueprintCallable, Category = "Guests")
	FGuestDayResult ProcessDay();

	// Bonus reputation (daily goals). Clamped to 0..1.
	void AddReputation(float amount) { reputation = FMath::Clamp(reputation + amount, 0.0f, 1.0f); }

	// Console: golf.SetReputation <0..1>
	UFUNCTION(BlueprintCallable, Category = "Guests|Debug")
	void DebugSetReputation(float newReputation);

	// Save and load (called by UGolfSaveSubsystem).
	// New Game: put this system back to its starting state (subsystems survive level changes).
	void ResetToNewGame();

	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UCourseManager* GetCourse() const;
	int32 GuestsForSatisfaction(float satisfaction) const;

	UPROPERTY()
	float reputation = startingReputation;

	UPROPERTY()
	int32 greenFee = defaultFee;

	UPROPERTY()
	int32 members = 0;

	UPROPERTY()
	TArray<int32> litHoles;

	FString nightNote;

	UPROPERTY()
	FGuestDayResult lastResult;
};

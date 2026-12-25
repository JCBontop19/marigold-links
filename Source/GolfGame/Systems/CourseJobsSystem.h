// CourseJobsSystem.h
// The small jobs golfers leave behind: divots, ball marks, lost balls and litter, and a cup that wants
// moving on every green. New ones are scattered each morning after a day with golfers. This keeps the
// list and saves it; AJobSpot is what the player sees and touches.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CourseJobsSystem.generated.h"

class UGolfSaveGame;

UENUM(BlueprintType)
enum class ECourseJob : uint8
{
	Divot,
	BallMark,
	LostBall,
	Litter,
	Cup
};

USTRUCT(BlueprintType)
struct GOLFGAME_API FCourseJob
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Jobs")
	int32 id = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Jobs")
	ECourseJob kind = ECourseJob::Divot;

	UPROPERTY(BlueprintReadOnly, Category = "Jobs")
	int32 holeNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Jobs")
	FVector location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Jobs")
	float yaw = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnJobsChanged);

UCLASS()
class GOLFGAME_API UCourseJobsSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// --- Tuning ---
	static constexpr int32 maxPerKind = 4;                 // per hole
	static constexpr float penaltyEach = 0.012f;           // divots, ball marks and litter, per hole
	static constexpr float maxPenalty = 0.08f;
	static constexpr float freshCupBonus = 0.02f;
	static constexpr float stripesBonus = 0.04f;
	static constexpr float stripesCoverage = 0.90f;        // of a fairway mowed in one day
	static constexpr int32 ballMoney = 2;
	static constexpr int32 litterMoney = 2;
	static constexpr int32 maxClippings = 12;
	static constexpr float dullPerFullCourse = 0.35f;      // how much of the edge nine fairways take off
	static constexpr float dullRestore = 0.65f;            // what a blunt mower still brings back
	static constexpr int32 teePrice = 120;                 // flowers and a rope at one tee
	static constexpr int32 teeRestored = 2;                // restored holes before it is offered
	static constexpr float teeBonus = 0.03f;
	static constexpr float barnFuelPrice = 12.0f;          // for one empty tank

	UPROPERTY(BlueprintAssignable, Category = "Jobs")
	FOnJobsChanged onJobsChanged;

	UFUNCTION(BlueprintPure, Category = "Jobs")
	TArray<FCourseJob> GetJobs() const { return jobs; }

	const FCourseJob* FindJob(int32 id) const;

	UFUNCTION(BlueprintPure, Category = "Jobs")
	int32 CountJobs(int32 holeNumber, bool isCupIncluded = false) const;

	// Does the job and pays for it. False when it is gone, or for litter with full hands.
	UFUNCTION(BlueprintCallable, Category = "Jobs")
	bool DoJob(int32 id);

	// A groundskeeper who worked here today has filled the divots and picked up the litter.
	void TidyHole(int32 holeNumber);

	// Below 0 for a messy hole, above for a fresh cup or a full set of stripes.
	UFUNCTION(BlueprintPure, Category = "Jobs")
	float GetSatisfactionModifier(int32 holeNumber) const;

	// --- Litter you carry, clippings in the compost bin ---
	UFUNCTION(BlueprintPure, Category = "Jobs")
	int32 GetCarriedLitter() const { return carriedLitter; }

	int32 GetLitterRoom() const;

	// Flowers at a tee, bought once per hole. Golfers there are happier.
	UFUNCTION(BlueprintCallable, Category = "Jobs")
	bool DressTee(int32 holeNumber);

	UFUNCTION(BlueprintPure, Category = "Jobs")
	bool IsTeeDressed(int32 holeNumber) const { return dressedTees.Contains(holeNumber); }

	UFUNCTION(BlueprintCallable, Category = "Jobs")
	bool EmptyLitter();

	UFUNCTION(BlueprintPure, Category = "Jobs")
	int32 GetClippings() const { return clippings; }

	UFUNCTION(BlueprintCallable, Category = "Jobs")
	bool TakeClippings();

	// --- Blades ---
	UFUNCTION(BlueprintPure, Category = "Jobs")
	float GetSharpness() const { return sharpness; }

	UFUNCTION(BlueprintCallable, Category = "Jobs")
	bool SharpenBlades();

	// What a mow restores with the blades as they are now, dullRestore to 1.
	float GetBladeFactor() const { return FMath::Lerp(dullRestore, 1.0f, sharpness); }

	// Jobs the player did since this was last asked.
	int32 TakeDoneCount() { const int32 done = doneCount; doneCount = 0; return done; }

	// Told by the coverage measurement at close, once per hole.
	void ReportFairwayMowed(int32 holeNumber, float coverage);

	void StartNewDay();
	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

	// A new game rolls its first jobs as soon as there is a course to put them on.
	void HandleCourseReady();

	// How many times the cup has moved on this hole. A fresh cup is a step or two from the last one.
	int32 GetCupSpot(int32 holeNumber) const;
	static constexpr int32 cupSpots = 4;

	// --- Pin positions ---
	// 0 easy (red flag), 1 medium (cream), 2 hard (gold). Easy pins make golfers happy. Hard ones
	// draw better players, who pay more and make a better tournament.
	static constexpr int32 pinCount = 3;
	static constexpr float easyPinMood = 0.02f;
	static constexpr float hardPinMood = -0.02f;
	static constexpr float hardPinFee = 0.10f;             // more per golfer on that hole
	static constexpr int32 hardPinPrize = 40;              // tournament money for each

	UFUNCTION(BlueprintPure, Category = "Jobs")
	int32 GetPin(int32 holeNumber) const { return pinSpots.IsValidIndex(holeNumber) ? pinSpots[holeNumber] : 0; }

	UFUNCTION(BlueprintCallable, Category = "Jobs")
	void SetPin(int32 holeNumber, int32 pin);

	static FText GetPinName(int32 pin);

	// The cup job waiting on this green, or null.
	const FCourseJob* FindCupJob(int32 holeNumber) const;

private:
	void Scatter(ECourseJob kind, int32 holeNumber, int32 count);
	bool FindPlace(ECourseJob kind, int32 holeNumber, FVector& outLocation) const;

	UPROPERTY()
	TArray<FCourseJob> jobs;

	UPROPERTY()
	TArray<int32> freshCups;

	UPROPERTY()
	TArray<int32> striped;

	UPROPERTY()
	TArray<int32> cupMoves;   // by hole number

	UPROPERTY()
	TArray<int32> pinSpots;   // by hole number

	UPROPERTY()
	TArray<int32> dressedTees;

	int32 nextId = 1;
	int32 doneCount = 0;
	int32 carriedLitter = 0;
	int32 clippings = 0;
	float sharpness = 1.0f;
	bool needsFirstRoll = true;
};

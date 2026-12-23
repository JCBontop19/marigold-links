// GolfTypes.h
// Shared enums and runtime-state structs. Definitions (Data Assets) are read-only;
// anything that changes during play lives in the structs below, owned by the subsystems.

#pragma once

#include "CoreMinimal.h"
#include "GolfTypes.generated.h"

class UStaffData;
class UFurnitureItemData;

UENUM(BlueprintType)
enum class EStaffRole : uint8
{
	Groundskeeper,
	ProShop,
	Instructor
};

UENUM(BlueprintType)
enum class EConditionStat : uint8
{
	Fairway,
	Rough,
	Green
};

UENUM(BlueprintType)
enum class EDayPhase : uint8
{
	MorningPrep,
	OpenHours,
	Close
};

// Runtime state for one hole (the HoleData asset holds the fixed definition).
USTRUCT(BlueprintType)
struct GOLFGAME_API FHoleState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	int32 holeNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	bool isUnlocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	float fairwayCondition = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	float roughCondition = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	float greenCondition = 1.0f;
};

// Runtime state for one hired staff member (the StaffData asset holds the fixed definition).
USTRUCT(BlueprintType)
struct GOLFGAME_API FStaffState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	TObjectPtr<UStaffData> staffData = nullptr;

	// -1 means unassigned.
	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	int32 assignedHoleNumber = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	float morale = 1.0f;
};

USTRUCT(BlueprintType)
struct GOLFGAME_API FDayReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 day = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 revenue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 wages = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 net = 0;

	// Cash from completed daily goals (already included in net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 goalBonus = 0;

	// What guests spent in the kitchen and bar (already included in net, not in revenue).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 clubhouseIncome = 0;

	// Paying guests across all revenue holes.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 guests = 0;

	// Average guest satisfaction over the revenue holes, 0..1.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	float satisfaction = 0.0f;

	// Course reputation after the day, 0..1.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	float reputation = 0.5f;
};

// What the guest system produced for one day (revenue is before wages).
USTRUCT(BlueprintType)
struct GOLFGAME_API FGuestDayResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Guests")
	int32 guests = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Guests")
	int32 revenue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Guests")
	float satisfaction = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Guests")
	float reputation = 0.5f;
};

USTRUCT(BlueprintType)
struct GOLFGAME_API FPlacedItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Clubhouse")
	TObjectPtr<UFurnitureItemData> itemData = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Clubhouse")
	FName roomID;

	UPROPERTY(BlueprintReadOnly, Category = "Clubhouse")
	FIntPoint gridPosition = FIntPoint::ZeroValue;

	// 0-3, how many times it was turned 90 degrees. Odd turns swap the two sides of the footprint.
	UPROPERTY(BlueprintReadOnly, Category = "Clubhouse")
	int32 quarterTurns = 0;
};

// Runtime state for one hole's hazards (HoleData says which hazards the hole has).
USTRUCT(BlueprintType)
struct GOLFGAME_API FHazardState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hazards")
	int32 holeNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Hazards")
	bool sandNeedsRaking = false;

	// 1 = clean, 0 = foul.
	UPROPERTY(BlueprintReadOnly, Category = "Hazards")
	float waterCondition = 1.0f;
};

UENUM(BlueprintType)
enum class EGoalType : uint8
{
	MowHole,
	TendHazards,
	Guests,
	Satisfaction,
	PullWeeds
};

// One optional goal for the day (see UGoalSystem).
USTRUCT(BlueprintType)
struct GOLFGAME_API FDailyGoal
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	EGoalType type = EGoalType::MowHole;

	// MowHole only.
	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 holeNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 target = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 progress = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	bool isComplete = false;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 rewardCash = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	float rewardReputation = 0.0f;
};

// Runtime state for one hole's weeds and flower bed (see UGardenSystem).
USTRUCT(BlueprintType)
struct GOLFGAME_API FGardenState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Garden")
	int32 holeNumber = 0;

	// One bit per weed spot.
	UPROPERTY(BlueprintReadOnly, Category = "Garden")
	int32 weedMask = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Garden")
	bool isBedPlanted = false;
};

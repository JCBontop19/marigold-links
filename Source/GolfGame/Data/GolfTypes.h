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
	ProShop UMETA(DisplayName = "Shop clerk"),
	Instructor UMETA(DisplayName = "Course pro"),
	Cook,
	Bartender,
	SnackCart UMETA(DisplayName = "Snack cart"),
	RangePicker UMETA(DisplayName = "Range picker")
};

// Everything that is parked in the barn. The first four match the mower tiers 0-3.
UENUM(BlueprintType)
enum class EGolfMachine : uint8
{
	PushMower,
	WalkBehind,
	RidingMower,
	ProMower,
	GolfCart,
	WorkCart,
	SnackCart,
	RangeCart,
	None
};

// Buildings that can be painted at the paint bench.
UENUM(BlueprintType)
enum class EGolfBuilding : uint8
{
	Barn,
	Clubhouse
};

// Runtime state for one machine (see UMachineSystem).
USTRUCT(BlueprintType)
struct GOLFGAME_API FMachineState
{
	GENERATED_BODY()

	// Left somewhere on the course. Otherwise it is in its spot in the barn.
	UPROPERTY(BlueprintReadOnly, Category = "Machine")
	bool isParkedOut = false;

	UPROPERTY(BlueprintReadOnly, Category = "Machine")
	FVector location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Machine")
	float yaw = 0.0f;

	// Index into UMachineSystem's paint list. 0 = the color it came in.
	UPROPERTY(BlueprintReadOnly, Category = "Machine")
	int32 paint = 0;

	// 0 plain, then a stripe, two-tone and checks. Comes with the big barn.
	UPROPERTY()
	int32 pattern = 0;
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

	// Brought back to good shape once. It stays restored: it wears slower and golfers like it more.
	UPROPERTY(BlueprintReadOnly, Category = "Hole")
	bool isRestored = false;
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

	// Both start at what the application said. Skill grows with every day worked, pay only with a raise.
	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	float skill = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	int32 wage = 0;

	// Skill when the pay was last settled, and what they ask for now (0 = nothing).
	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	float skillAtRaise = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	int32 askWage = 0;

	// A mower of their own, bought by the player. They get more done.
	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	bool hasGear = false;

	// Days worked since the last day off, and whether today is one.
	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	int32 daysInRow = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	bool isOffToday = false;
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

	// Water, power and seed. Paid whether anybody comes or not (already taken out of net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 runningCosts = 0;

	// Weekly dues, on the days they come in (already in net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 memberDues = 0;

	// Prize money for holes restored today (already in net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 restoredBonus = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 tournamentPrize = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 members = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 memberChange = 0;

	// Buckets of balls at the driving range (already in net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 rangeIncome = 0;

	// Balls lying on the range after closing.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 rangeBalls = 0;

	// Club carts golfers rented, and what somebody hired for the snack cart sold (both already in net).
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 cartIncome = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 snackIncome = 0;

	// Snacks the player sold. Paid on the spot, so not in net.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	int32 snacksSold = 0;

	// What golfers wrote, and what happened with the staff and the holes.
	UPROPERTY(BlueprintReadOnly, Category = "Report")
	TArray<FString> reviews;

	UPROPERTY(BlueprintReadOnly, Category = "Report")
	TArray<FString> news;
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

	// Holes restored today (filled in at close, for the longer goals).
	UPROPERTY(BlueprintReadOnly, Category = "Guests")
	int32 restoredToday = 0;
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
	PullWeeds,
	SmallJobs,
	RestoreHoles,
	EarnFees,
	Reputation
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

	// Longer goals: 7 for the week, 28 for the season, and the last day they count.
	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 days = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Goals")
	int32 lastDay = 0;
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

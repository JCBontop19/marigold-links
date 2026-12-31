// GolfSaveGame.h
// Everything that gets written to a save slot. Plain data only: data assets are stored as soft
// references, and the systems rebuild their runtime state from this in ReadFromSave.
//
// NOT saved: the cut-mask render target (64 MB, cleared every day). A load keeps whatever is on
// the mask in the current session, and the autosave at the start of each day happens when it is empty.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Data/GolfTypes.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/MenuSystem.h"
#include "Systems/PeopleSystem.h"
#include "World/CourseDecor.h"
#include "GolfSaveGame.generated.h"

class UStaffData;
class UFurnitureItemData;

USTRUCT()
struct GOLFGAME_API FSavedStaff
{
	GENERATED_BODY()

	UPROPERTY()
	TSoftObjectPtr<UStaffData> staffData;

	UPROPERTY()
	int32 assignedHoleNumber = -1;

	UPROPERTY()
	float morale = 1.0f;

	// Below 0 = saved before staff could learn: start from the application.
	UPROPERTY()
	float skill = -1.0f;

	UPROPERTY()
	int32 wage = 0;

	UPROPERTY()
	float skillAtRaise = 0.0f;

	UPROPERTY()
	int32 askWage = 0;

	UPROPERTY()
	bool hasGear = false;

	UPROPERTY()
	int32 daysInRow = 0;

	UPROPERTY()
	bool isOffToday = false;
};

USTRUCT()
struct GOLFGAME_API FSavedPlacedItem
{
	GENERATED_BODY()

	UPROPERTY()
	TSoftObjectPtr<UFurnitureItemData> itemData;

	UPROPERTY()
	FName roomID;

	UPROPERTY()
	FIntPoint gridPosition = FIntPoint::ZeroValue;

	UPROPERTY()
	int32 quarterTurns = 0;
};

UCLASS()
class GOLFGAME_API UGolfSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// Bump when the layout changes. Loading a save with a higher version is refused.
	static constexpr int32 currentVersion = 1;

	UPROPERTY()
	int32 version = currentVersion;

	// Which course layout the mowing belongs to. Bump currentCourseLayout when the holes move: older
	// saves then load normally, but their mowing is dropped because it would not line up.
	// The default must stay 1: saves made before this field existed read back as layout 1.
	static constexpr int32 currentCourseLayout = 4;

	UPROPERTY()
	int32 courseLayout = 1;

	// The holes moved since this was saved: machines go back to the barn, open chores are dropped, and
	// only things placed near the clubhouse stay. Money, staff, upgrades and conditions are untouched.
	void LeaveOldCourse()
	{
		if (courseLayout == currentCourseLayout)
		{
			return;
		}
		for (FMachineState& machine : machines)
		{
			machine.isParkedOut = false;
		}
		jobs.Reset();
		if (courseLayout == 3)
		{
			return;   // only hills and greens changed: decorations stay, and stand on the new ground
		}
		const FVector clubhouse(8000.0, 45500.0, 0.0);
		courseDecor.RemoveAll([&clubhouse](const FCourseDecor& piece) { return FVector::DistSquared2D(piece.location, clubhouse) > FMath::Square(5000.0); });
	}

	UPROPERTY()
	FDateTime savedAt;

	// --- CourseManager ---
	UPROPERTY()
	int32 playerCash = 0;

	UPROPERTY()
	int32 ownedEquipmentTier = 0;

	UPROPERTY()
	TArray<FHoleState> holeStates;

	// 0 = saved when holes still had to be unlocked. Those that were locked come back run-down.
	static constexpr int32 currentHolesVersion = 1;

	UPROPERTY()
	int32 holesVersion = 0;

	// --- DayCycle ---
	UPROPERTY()
	int32 currentDay = 1;

	UPROPERTY()
	float currentTimeMinutes = 300.0f;

	UPROPERTY()
	float closeElapsedMinutes = 0.0f;

	UPROPERTY()
	EDayPhase currentPhase = EDayPhase::MorningPrep;

	UPROPERTY()
	FDayReport lastReport;

	// --- StaffSystem ---
	UPROPERTY()
	TArray<FSavedStaff> roster;

	UPROPERTY()
	TArray<TSoftObjectPtr<UStaffData>> rejectedApplicants;

	// --- GuestSystem ---
	UPROPERTY()
	float reputation = 0.5f;

	UPROPERTY()
	FGuestDayResult lastGuestResult;

	// 0 = saved before the fee could be set.
	UPROPERTY()
	int32 greenFee = 0;

	UPROPERTY()
	int32 members = 0;

	UPROPERTY()
	TArray<int32> litHoles;

	// --- HazardSystem ---
	UPROPERTY()
	TArray<FHazardState> hazardStates;

	// --- GardenSystem ---
	UPROPERTY()
	TArray<FGardenState> gardenStates;

	UPROPERTY()
	int32 compost = 0;

	// --- GoalSystem ---
	UPROPERTY()
	TArray<FDailyGoal> goals;

	// --- ClubhouseSystem ---
	UPROPERTY()
	int32 clubhouseTier = 0;

	UPROPERTY()
	TArray<FName> builtRooms;

	UPROPERTY()
	TArray<FSavedPlacedItem> placedItems;

	// --- MachineSystem (empty in saves from before the barn: everything is parked, no carts) ---
	UPROPERTY()
	TArray<FMachineState> machines;

	UPROPERTY()
	bool ownsGolfCart = false;

	UPROPERTY()
	bool ownsWorkCart = false;

	UPROPERTY()
	int32 bootsLevel = 0;

	UPROPERTY()
	bool ownsSnackCart = false;

	UPROPERTY()
	bool ownsRangeCart = false;

	// Fuel used up per machine, so an old save starts with full tanks.
	UPROPERTY()
	TArray<float> fuelUsed;

	UPROPERTY()
	TArray<FName> upgrades;

	// 0 = saved before the barn could grow. What is owned decides how big it must be.
	UPROPERTY()
	int32 progressVersion = 0;

	UPROPERTY()
	TArray<int32> fedHoles;

	UPROPERTY()
	TArray<int32> dressedTees;

	UPROPERTY()
	TArray<FMenuDish> dishes;

	// Empty = the names the course came with. Holes by number.
	UPROPERTY()
	FString clubName;

	UPROPERTY()
	TArray<FString> holeNames;

	UPROPERTY()
	TArray<FDailyGoal> longGoals;

	UPROPERTY()
	bool hasSeenEnding = false;

	UPROPERTY()
	TArray<FCourseDecor> courseDecor;

	// --- ExtrasSystem ---
	UPROPERTY()
	int32 clubCarts = 0;

	UPROPERTY()
	int32 snacksSoldToday = 0;

	// Balls lying on the driving range.
	UPROPERTY()
	int32 rangeBalls = 0;

	UPROPERTY()
	int32 lettersRead = 0;

	UPROPERTY()
	int32 lastLetterDay = 0;

	UPROPERTY()
	int32 bitesToday = 0;

	UPROPERTY()
	TArray<int32> fishCaught;

	UPROPERTY()
	TArray<float> fishBiggest;

	// --- Small jobs ---
	UPROPERTY()
	bool hasJobs = false;

	UPROPERTY()
	TArray<FCourseJob> jobs;

	UPROPERTY()
	TArray<int32> freshCups;

	UPROPERTY()
	TArray<int32> stripedHoles;

	UPROPERTY()
	TArray<int32> cupMoves;

	// Easy, medium or hard pin, by hole number. Empty = all easy.
	UPROPERTY()
	TArray<int32> pinSpots;

	UPROPERTY()
	int32 carriedLitter = 0;

	UPROPERTY()
	int32 clippings = 0;

	UPROPERTY()
	float bladeSharpness = 1.0f;

	// In EGolfBuilding order, 0 = the original color.
	UPROPERTY()
	TArray<int32> buildingPaint;

	// --- PeopleSystem (false in saves from before the manager could be picked) ---
	UPROPERTY()
	bool hasPeople = false;

	UPROPERTY()
	FPersonLook manager;

	UPROPERTY()
	int32 crewColor = 7;

	UPROPERTY()
	TArray<FKnownGuest> knownGuests;

	// --- Cut mask (mowing progress), downsampled single channel. Empty = nothing mowed. ---
	UPROPERTY()
	int32 cutMaskResolution = 0;

	UPROPERTY()
	TArray<uint8> cutMaskData;
};

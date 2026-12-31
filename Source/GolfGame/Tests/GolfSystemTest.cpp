// GolfSystemTest.cpp
// Mirrors test.gd's verified sequence and expected values. Run once per Play session:
// the subsystems reset every time PIE starts, and this test spends cash and unlocks holes.

#include "Tests/GolfSystemTest.h"
#include "Data/GolfSaveGame.h"
#include "Systems/PeopleSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/StaffSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Systems/ExtrasSystem.h"
#include "World/CourseDetails.h"
#include "Systems/CourseJobsSystem.h"
#include "World/WeatherSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfSaveGame.h"
#include "Systems/GolfSaveSubsystem.h"
#include "UI/GolfControls.h"
#include "Systems/CourseCoverageSubsystem.h"
#include "Data/GolfData.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

namespace
{
	UGameInstance* GetGI(const UWorld* world) { return world ? world->GetGameInstance() : nullptr; }
}

AGolfSystemTest::AGolfSystemTest()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGolfSystemTest::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] --- Full System Test ---"));

	RunCourseTests();
	RunStaffTests();
	RunDayCycleTests();
	RunClubhouseTests();
	RunHazardTests();
	RunMaskTests();
	RunMachineTests();
	RunSaveAndControlTests();

	UWeatherSubsystem::forced = -1;
	UE_LOG(LogTemp, Display, TEXT("[GolfTest] --- Done: %d passed, %d failed ---"), passCount, failCount);
}

// ---------------------------------------------------------------- helpers

void AGolfSystemTest::ExpectTrue(const FString& label, bool condition)
{
	if (condition)
	{
		++passCount;
		UE_LOG(LogTemp, Display, TEXT("[GolfTest] PASS  %s"), *label);
	}
	else
	{
		++failCount;
		UE_LOG(LogTemp, Error, TEXT("[GolfTest] FAIL  %s"), *label);
	}
}

void AGolfSystemTest::ExpectInt(const FString& label, int32 expected, int32 actual)
{
	const FString text = FString::Printf(TEXT("%s (expect %d, got %d)"), *label, expected, actual);
	ExpectTrue(text, expected == actual);
}

void AGolfSystemTest::ExpectFloat(const FString& label, float expected, float actual)
{
	const FString text = FString::Printf(TEXT("%s (expect %.3f, got %.3f)"), *label, expected, actual);
	ExpectTrue(text, FMath::IsNearlyEqual(expected, actual, 0.001f));
}

void AGolfSystemTest::HandleMidnightPenalty()
{
	penaltySignalFired = true;
}

// ---------------------------------------------------------------- courses

void AGolfSystemTest::RunCourseTests()
{
	UGameInstance* gi = GetGI(GetWorld());
	UCourseManager* course = gi ? gi->GetSubsystem<UCourseManager>() : nullptr;
	if (!course)
	{
		ExpectTrue(TEXT("CourseManager exists"), false);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Courses --"));

	const TArray<UHoleData*> holes = course->GetAllHoleData();
	ExpectInt(TEXT("Holes loaded"), 11, holes.Num());

	int32 parTotal = 0;
	for (const UHoleData* hole : holes)
	{
		parTotal += hole->par;
	}
	ExpectInt(TEXT("Par total"), 36, parTotal);

	ExpectInt(TEXT("All nine holes are open"), 9, course->GetRevenueHoleCount());
	ExpectInt(TEXT("None restored yet"), 0, course->GetRestoredCount());
	ExpectInt(TEXT("Starting cash"), 500, course->GetPlayerCash());
	course->AddCash(350);   // the sums below start from $850
	course->ApplyConditionChange(9, EConditionStat::Fairway, 1.0f);
	course->ApplyConditionChange(9, EConditionStat::Rough, 1.0f);
	course->ApplyConditionChange(9, EConditionStat::Green, 1.0f);
	const TArray<int32> restored = course->CheckRestoredHoles();
	ExpectTrue(TEXT("Hole 9 is restored at full condition"), restored.Num() == 1 && restored[0] == 9);
	ExpectInt(TEXT("A hole is restored only once"), 0, course->CheckRestoredHoles().Num());

	// Hole 3 has a ruin on it.
	const FCourseLandmark* gazebo = UCourseManager::GetLandmark(3);
	ExpectTrue(TEXT("The gazebo starts as a ruin"), gazebo && !course->IsLandmarkReady(3) && course->IsLandmarkReady(1));
	ExpectTrue(TEXT("No rebuilding on a neglected hole"), !course->RebuildLandmark(3));
	for (const EConditionStat stat : { EConditionStat::Fairway, EConditionStat::Rough, EConditionStat::Green })
	{
		course->ApplyConditionChange(3, stat, 1.0f);
	}
	ExpectInt(TEXT("Hole 3 is not restored without the gazebo"), 0, course->CheckRestoredHoles().Num());
	const int32 cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Rebuilding the gazebo"), course->RebuildLandmark(3) && course->IsLandmarkReady(3));
	ExpectInt(TEXT("The gazebo is paid for"), cash - gazebo->price, course->GetPlayerCash());
	course->AddCash(gazebo->price);
	ExpectTrue(TEXT("Rebuilt only once"), !course->RebuildLandmark(3));
}

// ---------------------------------------------------------------- staff

void AGolfSystemTest::RunStaffTests()
{
	UGameInstance* gi = GetGI(GetWorld());
	UCourseManager* course = gi ? gi->GetSubsystem<UCourseManager>() : nullptr;
	UStaffSystem* staff = gi ? gi->GetSubsystem<UStaffSystem>() : nullptr;
	if (!course || !staff || !jake || !maria)
	{
		ExpectTrue(TEXT("Staff test prerequisites (subsystems + Jake and Maria assigned on this actor)"), false);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Staff --"));

	ExpectTrue(TEXT("Hire Jake"), staff->HireStaff(jake));
	ExpectInt(TEXT("Cash after hiring Jake"), 770, course->GetPlayerCash());
	ExpectTrue(TEXT("Hire Maria"), staff->HireStaff(maria));
	ExpectInt(TEXT("Cash after hiring Maria"), 570, course->GetPlayerCash());
	ExpectInt(TEXT("Roster size"), 2, staff->roster.Num());
	ExpectTrue(TEXT("Hiring Jake twice fails"), !staff->HireStaff(jake));

	ExpectTrue(TEXT("Assign Jake to hole 1"), staff->AssignToHole(jake, 1));
	ExpectTrue(TEXT("Assign Maria to hole 1"), staff->AssignToHole(maria, 1));

	ExpectInt(TEXT("Total daily wages"), 105, staff->GetTotalWages());
	ExpectFloat(TEXT("Hole 1 combined restore"), 0.30f, staff->GetMaintenanceForHole(1));
	const TMap<int32, float> effects = staff->GetMaintenanceEffects();
	const float* hole1Effect = effects.Find(1);
	ExpectFloat(TEXT("Hole 1 restore via effects map"), 0.30f, hole1Effect ? *hole1Effect : -1.0f);
}

// ---------------------------------------------------------------- day cycle

void AGolfSystemTest::RunDayCycleTests()
{
	UGameInstance* gi = GetGI(GetWorld());
	UCourseManager* course = gi ? gi->GetSubsystem<UCourseManager>() : nullptr;
	UStaffSystem* staff = gi ? gi->GetSubsystem<UStaffSystem>() : nullptr;
	UDayCycleSubsystem* day = gi ? gi->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	UGuestSystem* guests = gi ? gi->GetSubsystem<UGuestSystem>() : nullptr;
	if (!course || !staff || !day || !guests || !jake || !maria)
	{
		ExpectTrue(TEXT("Day cycle test prerequisites"), false);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Day cycle --"));

	// Stop real-time ticking from interfering while we step manually.
	day->tickIntervalSeconds = 1000000.0f;

	// Goal rewards are partly random; clear them so the cash sums below are exact.
	if (UGoalSystem* goals = gi->GetSubsystem<UGoalSystem>())
	{
		ExpectTrue(TEXT("Day 1 has goals"), goals->GetGoals().Num() > 0);
		goals->ClearGoals();
	}

	ExpectTrue(TEXT("Starting phase is MorningPrep"), day->GetCurrentPhase() == EDayPhase::MorningPrep);
	ExpectFloat(TEXT("Starting time"), 300.0f, day->GetCurrentTimeMinutes());
	ExpectTrue(TEXT("Formatted start time"), day->GetFormattedTime() == TEXT("5:00 AM"));

	// Every hole spotless except the fairway of hole 1, so the sums below are exact.
	UHazardSystem* hazards = gi->GetSubsystem<UHazardSystem>();
	UGardenSystem* garden = gi->GetSubsystem<UGardenSystem>();
	for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
	{
		for (const EConditionStat stat : { EConditionStat::Fairway, EConditionStat::Rough, EConditionStat::Green })
		{
			course->ApplyConditionChange(holeNumber, stat, 1.0f);
		}
		hazards->DebugSetSandNeedsRaking(holeNumber, false);
		hazards->DebugSetWater(holeNumber, 1.0f);
		for (int32 slot = 0; slot < UGardenSystem::weedSlots; ++slot)
		{
			garden->PullWeed(holeNumber, slot);
		}
	}
	course->ApplyConditionChange(1, EConditionStat::Fairway, -0.5f);
	ExpectFloat(TEXT("Hole 1 fairway before day"), 0.50f, course->GetCondition(1, EConditionStat::Fairway));

	// Medium pins and no rain change nothing. Easy pins are checked right after.
	UWeatherSubsystem::forced = 0;
	UCourseJobsSystem* jobs = gi->GetSubsystem<UCourseJobsSystem>();
	for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
	{
		jobs->SetPin(holeNumber, 1);
	}

	// 0.5*0.35 + 1.0*0.15 + 1.0*0.50 = 0.825 on hole 1. Fee 20 is below what golfers expect at 0.5.
	guests->DebugSetReputation(0.5f);
	ExpectFloat(TEXT("Hole 1 satisfaction"), 0.825f, guests->GetHoleSatisfaction(1));
	ExpectFloat(TEXT("Hole 2 satisfaction"), 1.0f, guests->GetHoleSatisfaction(2));
	jobs->SetPin(1, 0);
	ExpectFloat(TEXT("An easy pin pleases golfers"), 0.845f, guests->GetHoleSatisfaction(1));
	jobs->SetPin(1, 2);
	ExpectFloat(TEXT("A hard pin does not"), 0.805f, guests->GetHoleSatisfaction(1));
	jobs->SetPin(1, 1);
	int32 expectedGuests = 0;
	for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
	{
		expectedGuests += guests->GetExpectedGuests(holeNumber);
	}
	const int32 cheapGuests = guests->GetExpectedGuests(2);
	guests->SetGreenFee(60);
	ExpectTrue(TEXT("A high fee draws fewer golfers"), guests->GetExpectedGuests(2) < cheapGuests);
	ExpectTrue(TEXT("A high fee annoys golfers"), guests->GetHoleSatisfaction(2) < 0.9f);
	guests->SetGreenFee(20);

	const int32 cashBefore = course->GetPlayerCash();

	// Step to 7:00 AM: 8 ticks of 15 minutes.
	for (int32 i = 0; i < 8; ++i)
	{
		day->AdvanceOneTick();
	}
	ExpectTrue(TEXT("Phase at 7:00 AM is OpenHours"), day->GetCurrentPhase() == EDayPhase::OpenHours);

	int32 safety = 0;
	while (day->GetCurrentPhase() != EDayPhase::Close && safety++ < 500)
	{
		day->AdvanceOneTick();
	}
	ExpectTrue(TEXT("Reached Close"), day->GetCurrentPhase() == EDayPhase::Close);
	ExpectTrue(TEXT("Formatted close time"), day->GetFormattedTime() == TEXT("7:00 PM"));

	// 0.50 + 0.30 maintenance - 0.03 decay
	ExpectFloat(TEXT("Hole 1 fairway after day"), 0.77f, course->GetCondition(1, EConditionStat::Fairway));
	const FDayReport report = day->GetLastReport();
	const int32 costs = 9 * UGuestSystem::costPerHole + expectedGuests * UGuestSystem::costPerGuest;
	const int32 grants = 8 * UCourseManager::restoredReward;   // hole 9 was restored in the course test
	ExpectInt(TEXT("Report day"), 1, report.day);
	ExpectInt(TEXT("Report guests"), expectedGuests, report.guests);
	ExpectInt(TEXT("Report revenue"), expectedGuests * 20, report.revenue);
	ExpectInt(TEXT("Report wages"), 105, report.wages);
	ExpectInt(TEXT("Report running costs"), costs, report.runningCosts);
	ExpectInt(TEXT("Report restoration grants"), grants, report.restoredBonus);
	ExpectInt(TEXT("Report net"), expectedGuests * 20 - 105 - costs + grants, report.net);
	ExpectInt(TEXT("Cash delta for the day"), report.net, course->GetPlayerCash() - cashBefore);
	ExpectInt(TEXT("Three reviews"), 3, report.reviews.Num());
	const float satisfaction = (0.825f + 8.0f) / 9.0f;
	ExpectFloat(TEXT("Report satisfaction"), satisfaction, report.satisfaction);
	ExpectFloat(TEXT("Report reputation"), 0.5f + (satisfaction - 0.5f) * 0.2f, report.reputation);
	ExpectTrue(TEXT("Jake learned something"), staff->FindStaffState(jake)->skill > 0.2f);

	const float frozenTime = day->GetCurrentTimeMinutes();
	day->AdvanceOneTick();
	ExpectFloat(TEXT("Clock frozen during Close"), frozenTime, day->GetCurrentTimeMinutes());

	ExpectTrue(TEXT("CloseOutDay succeeds"), day->CloseOutDay());
	ExpectInt(TEXT("Current day"), 2, day->GetCurrentDay());
	if (const UGoalSystem* goals = gi->GetSubsystem<UGoalSystem>())
	{
		ExpectTrue(TEXT("Day 2 rolled new goals"), goals->GetGoals().Num() > 0);
	}
	ExpectTrue(TEXT("Phase reset to MorningPrep"), day->GetCurrentPhase() == EDayPhase::MorningPrep);
	ExpectFloat(TEXT("Time reset"), 300.0f, day->GetCurrentTimeMinutes());
	ExpectFloat(TEXT("Close timer reset"), 0.0f, day->GetCloseElapsedMinutes());
	ExpectTrue(TEXT("CloseOutDay outside Close fails"), !day->CloseOutDay());

	// --- Midnight penalty: run day 2 to Close, then let the report go unclosed ---
	day->onMidnightPenaltyTriggered.AddDynamic(this, &AGolfSystemTest::HandleMidnightPenalty);

	safety = 0;
	while (day->GetCurrentPhase() != EDayPhase::Close && safety++ < 500)
	{
		day->AdvanceOneTick();
	}

	const int32 cashBeforePenalty = course->GetPlayerCash();
	const FStaffState* mariaState = staff->FindStaffState(maria);
	const float moraleBefore = mariaState ? mariaState->morale : -1.0f;

	safety = 0;
	while (day->GetCurrentDay() == 2 && safety++ < 500)
	{
		day->AdvanceOneTick();
	}

	ExpectTrue(TEXT("Midnight penalty signal fired"), penaltySignalFired);
	ExpectInt(TEXT("Cash change from penalty"), -100, course->GetPlayerCash() - cashBeforePenalty);
	ExpectFloat(TEXT("Maria morale before"), 1.0f, moraleBefore);
	mariaState = staff->FindStaffState(maria);
	ExpectFloat(TEXT("Maria morale after penalty"), 0.85f, mariaState ? mariaState->morale : -1.0f);
	ExpectInt(TEXT("Day after penalty auto-close"), 3, day->GetCurrentDay());

	day->onMidnightPenaltyTriggered.RemoveDynamic(this, &AGolfSystemTest::HandleMidnightPenalty);

	// --- Firing ---
	ExpectTrue(TEXT("Fire Jake"), staff->FireStaff(jake));
	ExpectInt(TEXT("Roster size after firing Jake"), 1, staff->roster.Num());
	ExpectInt(TEXT("Wages after firing"), 70, staff->GetTotalWages());
}

// ---------------------------------------------------------------- clubhouse

void AGolfSystemTest::RunClubhouseTests()
{
	UGameInstance* gi = GetGI(GetWorld());
	UCourseManager* course = gi ? gi->GetSubsystem<UCourseManager>() : nullptr;
	UClubhouseSystem* clubhouse = gi ? gi->GetSubsystem<UClubhouseSystem>() : nullptr;
	if (!course || !clubhouse)
	{
		ExpectTrue(TEXT("Clubhouse test prerequisites"), false);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Clubhouse --"));

	// Substitute test rooms so this does not depend on authored assets.
	URoomData* kitchen = NewObject<URoomData>(this);
	kitchen->roomID = FName(TEXT("kitchen"));
	kitchen->tierRequired = 0;
	kitchen->buildCost = 200;

	URoomData* bar = NewObject<URoomData>(this);
	bar->roomID = FName(TEXT("bar"));
	bar->tierRequired = 1;
	bar->buildCost = 400;

	clubhouse->allRooms.Reset();
	clubhouse->allRooms.Add(kitchen);
	clubhouse->allRooms.Add(bar);

	const FName kitchenId(TEXT("kitchen"));
	const FName barId(TEXT("bar"));

	ExpectTrue(TEXT("Can unlock Kitchen at tier 0"), clubhouse->CanUnlock(kitchenId));
	ExpectTrue(TEXT("Cannot unlock Bar at tier 0"), !clubhouse->CanUnlock(barId));

	int32 cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Build Kitchen"), clubhouse->BuildRoom(kitchenId));
	ExpectInt(TEXT("Cash change from Kitchen"), -200, course->GetPlayerCash() - cash);
	ExpectTrue(TEXT("Build Kitchen again fails"), !clubhouse->BuildRoom(kitchenId));
	ExpectTrue(TEXT("Build Bar before tier upgrade fails"), !clubhouse->BuildRoom(barId));

	cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Upgrade clubhouse tier"), clubhouse->UpgradeClubhouseTier(300));
	ExpectInt(TEXT("Cash change from tier upgrade"), -300, course->GetPlayerCash() - cash);
	ExpectTrue(TEXT("Can unlock Bar after upgrade"), clubhouse->CanUnlock(barId));

	cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Build Bar"), clubhouse->BuildRoom(barId));
	ExpectInt(TEXT("Cash change from Bar"), -400, course->GetPlayerCash() - cash);

	UFurnitureItemData* stool = NewObject<UFurnitureItemData>(this);
	stool->itemID = FName(TEXT("bar_stool"));
	stool->cost = 50;
	stool->roomTypes.Add(barId);
	stool->footprintSize = FIntPoint(1, 1);

	ExpectTrue(TEXT("Stool in Kitchen (wrong room) fails"), !clubhouse->PlaceItem(stool, kitchenId, FIntPoint(1, 1)));

	cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Stool in Bar at (1,1)"), clubhouse->PlaceItem(stool, barId, FIntPoint(1, 1)));
	ExpectInt(TEXT("Cash change from stool"), -50, course->GetPlayerCash() - cash);
	ExpectTrue(TEXT("Second stool at same spot fails (conflict)"), !clubhouse->PlaceItem(stool, barId, FIntPoint(1, 1)));
	ExpectTrue(TEXT("Second stool at (2,1)"), clubhouse->PlaceItem(stool, barId, FIntPoint(2, 1)));

	ExpectInt(TEXT("Items in Bar"), 2, clubhouse->GetItemsInRoom(barId).Num());
	ExpectTrue(TEXT("Remove stool at (1,1)"), clubhouse->RemoveItem(barId, FIntPoint(1, 1)));
	ExpectTrue(TEXT("Remove same spot again fails"), !clubhouse->RemoveItem(barId, FIntPoint(1, 1)));
	ExpectInt(TEXT("Items in Bar after removal"), 1, clubhouse->GetItemsInRoom(barId).Num());

	// Floor limits, turning, putting something back for free, and what comfort earns.
	bar->gridSize = FIntPoint(6, 4);
	UFurnitureItemData* piano = NewObject<UFurnitureItemData>(this);
	piano->itemID = FName(TEXT("piano"));
	piano->cost = 100;
	piano->comfort = 40;
	piano->roomTypes.Add(barId);
	piano->footprintSize = FIntPoint(2, 1);
	ExpectTrue(TEXT("Piano fits at (4,0)"), clubhouse->CanPlaceItem(piano, barId, FIntPoint(4, 0), 0));
	ExpectTrue(TEXT("Piano past the wall at (5,0) fails"), !clubhouse->CanPlaceItem(piano, barId, FIntPoint(5, 0), 0));
	ExpectTrue(TEXT("Turned piano fits at (5,0)"), clubhouse->CanPlaceItem(piano, barId, FIntPoint(5, 0), 1));
	ExpectTrue(TEXT("Turned piano onto the stool fails"), !clubhouse->CanPlaceItem(piano, barId, FIntPoint(2, 0), 1));
	cash = course->GetPlayerCash();
	ExpectTrue(TEXT("Put the piano back for free"), clubhouse->PlaceItem(piano, barId, FIntPoint(4, 2), 0, true));
	ExpectInt(TEXT("Cash change from a free placement"), 0, course->GetPlayerCash() - cash);
	ExpectInt(TEXT("Comfort"), 40, clubhouse->GetComfort());
	ExpectInt(TEXT("Clubhouse income, 10 guests, 2 rooms, half comfort"), 50, clubhouse->GetDailyIncome(10));
	ExpectTrue(TEXT("Remove the piano"), clubhouse->RemoveItem(barId, FIntPoint(5, 2)));
	ExpectInt(TEXT("Comfort after removing it"), 0, clubhouse->GetComfort());
}

// ---------------------------------------------------------------- hazards

void AGolfSystemTest::RunHazardTests()
{
	UGameInstance* gi = GetGI(GetWorld());
	UCourseManager* course = gi ? gi->GetSubsystem<UCourseManager>() : nullptr;
	UHazardSystem* hazards = gi ? gi->GetSubsystem<UHazardSystem>() : nullptr;
	UGuestSystem* guests = gi ? gi->GetSubsystem<UGuestSystem>() : nullptr;
	if (!course || !hazards || !guests)
	{
		ExpectTrue(TEXT("Hazard test prerequisites"), false);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Hazards --"));

	int32 sandHole = -1;
	int32 waterHole = -1;
	for (const UHoleData* hole : course->GetAllHoleData())
	{
		if (hole && sandHole < 0 && hole->hasSandHazard)
		{
			sandHole = hole->holeNumber;
		}
		if (hole && waterHole < 0 && hole->hasWaterHazard)
		{
			waterHole = hole->holeNumber;
		}
	}

	ExpectTrue(TEXT("Some hole has a sand hazard (tick hasSandHazard on a HoleData)"), sandHole > 0);
	ExpectTrue(TEXT("Some hole has a water hazard (tick hasWaterHazard on a HoleData)"), waterHole > 0);

	if (sandHole > 0)
	{
		// Greens a little worn, so nothing is cut off at 100%.
		const float greenBefore = course->GetCondition(sandHole, EConditionStat::Green);
		course->ApplyConditionChange(sandHole, EConditionStat::Green, 0.6f - greenBefore);
		hazards->DebugSetWater(sandHole, 1.0f); // isolate the sand penalty
		hazards->DebugSetSandNeedsRaking(sandHole, false);
		const float before = guests->GetHoleSatisfaction(sandHole);
		ExpectFloat(TEXT("Raked sand costs nothing"), 0.0f, hazards->GetSatisfactionPenalty(sandHole));

		hazards->DebugSetSandNeedsRaking(sandHole, true);
		ExpectTrue(TEXT("Bunker needs raking"), hazards->NeedsRaking(sandHole));
		ExpectFloat(TEXT("Unraked sand penalty"), UHazardSystem::sandPenalty, hazards->GetSatisfactionPenalty(sandHole));
		ExpectFloat(TEXT("Satisfaction drops by the sand penalty"), before - UHazardSystem::sandPenalty, guests->GetHoleSatisfaction(sandHole));
		ExpectTrue(TEXT("Raking an unraked bunker succeeds"), hazards->RakeSand(sandHole));
		ExpectTrue(TEXT("Bunker no longer needs raking"), !hazards->NeedsRaking(sandHole));
		ExpectTrue(TEXT("Raking again does nothing"), !hazards->RakeSand(sandHole));
		ExpectFloat(TEXT("Satisfaction restored after raking"), before, guests->GetHoleSatisfaction(sandHole));
		course->ApplyConditionChange(sandHole, EConditionStat::Green, greenBefore - 0.6f);
	}

	if (waterHole > 0)
	{
		hazards->DebugSetSandNeedsRaking(waterHole, false);
		hazards->DebugSetWater(waterHole, 0.4f);
		ExpectFloat(TEXT("Water condition readback"), 0.4f, hazards->GetWaterCondition(waterHole));
		// (1 - 0.4) * waterPenaltyMax
		ExpectFloat(TEXT("Dirty water penalty"), 0.6f * UHazardSystem::waterPenaltyMax, hazards->GetSatisfactionPenalty(waterHole));
		ExpectTrue(TEXT("Cleaning dirty water succeeds"), hazards->CleanWater(waterHole));
		ExpectFloat(TEXT("Water is clean after cleaning"), 1.0f, hazards->GetWaterCondition(waterHole));
		ExpectTrue(TEXT("Cleaning clean water does nothing"), !hazards->CleanWater(waterHole));
		ExpectFloat(TEXT("Clean water costs nothing"), 0.0f, hazards->GetSatisfactionPenalty(waterHole));
	}
}

// ---------------------------------------------------------------- mowers and carts

void AGolfSystemTest::RunMachineTests()
{
	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Machines --"));
	UGameInstance* gameInstance = GetGI(GetWorld());
	UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	if (!machines || !course)
	{
		ExpectTrue(TEXT("Machine system exists"), false);
		return;
	}

	// Mowers come with the tier, carts do not.
	machines->ResetToNewGame();
	course->DebugSetEquipmentTier(1);
	ExpectTrue(TEXT("Push mower is owned"), machines->IsOwned(EGolfMachine::PushMower));
	ExpectTrue(TEXT("Walk-behind is owned at tier 1"), machines->IsOwned(EGolfMachine::WalkBehind));
	ExpectTrue(TEXT("Riding mower is not owned at tier 1"), !machines->IsOwned(EGolfMachine::RidingMower));
	// Club carts are bought one after another, and only as many are rented as there are takers.
	UExtrasSystem* extras = GetGI(GetWorld())->GetSubsystem<UExtrasSystem>();
	extras->ResetToNewGame();
	ExpectInt(TEXT("No carts, no rentals"), 0, extras->GetRentalIncome(50));
	ExpectTrue(TEXT("Buy a club cart"), extras->AddClubCart());
	ExpectInt(TEXT("One cart, busy all day"), UExtrasSystem::ridesPerCart * UExtrasSystem::rentalPrice, extras->GetRentalIncome(50));
	ExpectInt(TEXT("A quiet day rents fewer"), 2 * UExtrasSystem::rentalPrice, extras->GetRentalIncome(8));
	for (int32 i = 1; i < UExtrasSystem::maxClubCarts; ++i)
	{
		extras->AddClubCart();
	}
	ExpectTrue(TEXT("No more than six"), !extras->AddClubCart());
	ExpectInt(TEXT("Nobody sells snacks without a cart"), 0, extras->GetSnackIncome(50));
	// Balls on the range: what is hit has to be picked up before it can be sold again.
	ExpectInt(TEXT("A clean range can fill every bucket"), UExtrasSystem::ballStock / UExtrasSystem::ballsPerBucket, extras->GetBucketsReady());
	ExpectInt(TEXT("Thirty buckets sold"), 30, extras->SellBuckets(30));
	ExpectInt(TEXT("Their balls lie on the grass"), 30 * UExtrasSystem::ballsPerBucket, extras->GetRangeBalls());
	ExpectInt(TEXT("No more than there are balls for"), 20, extras->SellBuckets(45));
	extras->PickRangeBalls(400);
	ExpectInt(TEXT("Picked up balls can be sold"), 10, extras->GetBucketsReady());
	ExpectTrue(TEXT("Buy the range cart"), machines->AddCart(EGolfMachine::RangeCart) && machines->IsOwned(EGolfMachine::RangeCart));
	ExpectInt(TEXT("Rides without a cart return"), UExtrasSystem::ridesPerCart, extras->GetRidesPerCart());
	machines->AddUpgrade(TEXT("CartReturn"));
	ExpectInt(TEXT("More rides with one"), UExtrasSystem::ridesPerCart + 2, extras->GetRidesPerCart());
	ExpectTrue(TEXT("Cars at noon, hardly any at night"), UCourseDetailsSubsystem::GetCarCount(720.0f, 3, 50) > 15 && UCourseDetailsSubsystem::GetCarCount(1200.0f, 3, 50) < 8);
	machines->ResetToNewGame();
	const UExtrasSystem::FCatch catchOne = extras->Catch();
	ExpectTrue(TEXT("A fish is a sensible size"), catchOne.inches >= UExtrasSystem::fish[catchOne.kind].smallest && catchOne.inches <= UExtrasSystem::fish[catchOne.kind].biggest);
	UGolfSaveGame* pastimes = NewObject<UGolfSaveGame>();
	extras->WriteToSave(*pastimes);
	extras->ResetToNewGame();
	ExpectInt(TEXT("New game has no club carts"), 0, extras->GetClubCarts());
	extras->ReadFromSave(*pastimes);
	ExpectInt(TEXT("Club carts are saved"), UExtrasSystem::maxClubCarts, extras->GetClubCarts());
	ExpectInt(TEXT("Fish are saved"), 1, extras->GetCaught(catchOne.kind));
	ExpectInt(TEXT("Balls on the range are saved"), 1600, extras->GetRangeBalls());
	extras->ResetToNewGame();

	ExpectTrue(TEXT("No golf cart to start with"), !machines->IsOwned(EGolfMachine::GolfCart));

	// Buying a cart: paid once, and the mower tier stays.
	UEquipmentData* cart = NewObject<UEquipmentData>(this);
	cart->tier = 10;
	cart->cost = 500;
	cart->cart = EGolfMachine::GolfCart;
	course->AddCash(1000);
	const int32 cashBefore = course->GetPlayerCash();
	ExpectTrue(TEXT("Buying the golf cart works"), course->PurchaseEquipment(cart));
	ExpectInt(TEXT("It cost its price"), cashBefore - 500, course->GetPlayerCash());
	ExpectInt(TEXT("The mower tier did not change"), 1, course->GetOwnedEquipmentTier());
	ExpectTrue(TEXT("A second one is refused"), !course->PurchaseEquipment(cart));
	ExpectInt(TEXT("And costs nothing"), cashBefore - 500, course->GetPlayerCash());

	// Parking, paint, and a round trip through a save.
	machines->ParkAt(EGolfMachine::GolfCart, FVector(100.0, 200.0, 30.0), 45.0f);
	machines->SetPaint(EGolfMachine::GolfCart, 4);
	machines->SetPaint(EGolfMachine::PushMower, 99);
	ExpectInt(TEXT("Paint stays inside the list"), UMachineSystem::paintCount - 1, machines->GetState(EGolfMachine::PushMower).paint);
	machines->SetBuildingPaint(EGolfBuilding::Barn, 5);
	UGolfSaveGame* save = NewObject<UGolfSaveGame>(this);
	machines->WriteToSave(*save);
	machines->ResetToNewGame();
	ExpectTrue(TEXT("New game has no cart"), !machines->IsOwned(EGolfMachine::GolfCart));
	machines->ReadFromSave(*save);
	ExpectTrue(TEXT("Loaded cart is owned"), machines->IsOwned(EGolfMachine::GolfCart));
	ExpectTrue(TEXT("Loaded cart is parked out"), machines->GetState(EGolfMachine::GolfCart).isParkedOut);
	ExpectInt(TEXT("Loaded cart kept its paint"), 4, machines->GetState(EGolfMachine::GolfCart).paint);
	ExpectInt(TEXT("Loaded barn kept its paint"), 5, machines->GetBuildingPaint(EGolfBuilding::Barn));
	machines->PutAllInBarn();
	ExpectTrue(TEXT("Morning puts it back in the barn"), !machines->GetState(EGolfMachine::GolfCart).isParkedOut);

	// What opens when: restored holes first, then room in the barn.
	machines->ResetToNewGame();
	course->DebugSetEquipmentTier(1);
	course->AddCash(20000);
	const int32 restored = course->GetRestoredCount();
	UEquipmentData* mower = NewObject<UEquipmentData>(this);
	mower->tier = 2;
	mower->cost = 100;
	mower->restoredNeeded = restored + 1;
	mower->barnNeeded = 2;
	ExpectTrue(TEXT("Too few restored holes keeps a mower locked"), !course->GetLockReason(mower).IsEmpty() && !course->PurchaseEquipment(mower));
	mower->restoredNeeded = restored;
	ExpectTrue(TEXT("No space in the barn keeps it locked too"), !course->PurchaseEquipment(mower));
	ExpectInt(TEXT("The tier did not change"), 1, course->GetOwnedEquipmentTier());
	UEquipmentData* barn = NewObject<UEquipmentData>(this);
	barn->tier = 40;
	barn->cost = 600;
	barn->upgrade = TEXT("Barn2");
	ExpectInt(TEXT("The barn starts at level 1"), 1, machines->GetBarnLevel());
	ExpectTrue(TEXT("Building onto the barn works"), course->PurchaseEquipment(barn));
	ExpectInt(TEXT("The barn is level 2"), 2, machines->GetBarnLevel());
	ExpectInt(TEXT("Two compost bins hold 40"), 40, machines->GetCompostRoom());
	ExpectTrue(TEXT("Now the mower fits"), course->PurchaseEquipment(mower));

	// Compost: the bins fill up, feeding a hole, and selling sacks.
	if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
	{
		garden->ResetToNewGame();
		garden->AddCompost(100);
		ExpectInt(TEXT("The bins stop at what they hold"), 40, garden->GetCompost());
		ExpectTrue(TEXT("Feeding a hole works"), garden->FeedHole(1));
		ExpectTrue(TEXT("Once a day"), !garden->FeedHole(1));
		ExpectInt(TEXT("It took 10 compost"), 40 - UGardenSystem::feedCost, garden->GetCompost());
		course->ApplyConditionChange(1, EConditionStat::Fairway, -1.0f);
		course->ApplyConditionChange(1, EConditionStat::Fairway, 0.5f);
		garden->StartNewDay();
		ExpectFloat(TEXT("The fed hole is better in the morning"), 0.5f + UGardenSystem::feedRestore, course->GetCondition(1, EConditionStat::Fairway));
		UEquipmentData* sack = NewObject<UEquipmentData>(this);
		sack->upgrade = TEXT("CompostSack");
		const int32 before = course->GetPlayerCash();
		ExpectTrue(TEXT("Selling compost works"), course->PurchaseEquipment(sack));
		ExpectInt(TEXT("Three dollars each"), before + 30 * UGardenSystem::sackPrice, course->GetPlayerCash());
		ExpectTrue(TEXT("Nothing left to sell"), !course->PurchaseEquipment(sack));
		garden->ResetToNewGame();
	}

	// Night golf waits for seven restored holes, and nothing happens in the dark.
	if (UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>())
	{
		ExpectTrue(TEXT("Night golf is locked at first"), course->GetRestoredCount() >= UGuestSystem::nightRestored || !guests->ToggleLights(1));
		const int32 before = course->GetPlayerCash();
		guests->ProcessNight();
		ExpectInt(TEXT("A dark night earns nothing"), before, course->GetPlayerCash());
	}

	// An old save that already has the big mowers gets the barn to keep them in.
	UGolfSaveGame* old = NewObject<UGolfSaveGame>(this);
	old->ownedEquipmentTier = 3;
	machines->ReadFromSave(*old);
	ExpectInt(TEXT("Old saves get a barn that fits"), 3, machines->GetBarnLevel());
	machines->ResetToNewGame();
	course->DebugSetEquipmentTier(1);

	// A save from before the barn has none of this.
	machines->ReadFromSave(*NewObject<UGolfSaveGame>(this));
	ExpectTrue(TEXT("Old saves load with no cart"), !machines->IsOwned(EGolfMachine::GolfCart));
	ExpectTrue(TEXT("Old saves load with everything parked"), !machines->GetState(EGolfMachine::ProMower).isParkedOut);
}

// ---------------------------------------------------------------- cut mask save

void AGolfSystemTest::RunMaskTests()
{
	UE_LOG(LogTemp, Display, TEXT("[GolfTest] -- Cut mask downsample --"));

	// 4 x 4 mask, left half fully cut (255), right half uncut. Down to 2 x 2: left column 255, right 0.
	TArray<FColor> pixels;
	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 4; ++x)
		{
			const uint8 v = (x < 2) ? 255 : 0;
			pixels.Add(FColor(v, 0, 0, 255));
		}
	}
	TArray<uint8> out;
	UCourseCoverageSubsystem::DownsampleMask(pixels, 4, 4, 2, out);
	ExpectInt(TEXT("Downsampled size"), 4, out.Num());
	if (out.Num() == 4)
	{
		ExpectInt(TEXT("Top-left is cut"), 255, out[0]);
		ExpectInt(TEXT("Top-right is uncut"), 0, out[1]);
		ExpectInt(TEXT("Bottom-left is cut"), 255, out[2]);
		ExpectInt(TEXT("Bottom-right is uncut"), 0, out[3]);
	}

	// Half-cut block averages to about half.
	pixels.Reset();
	for (int32 i = 0; i < 4; ++i) { pixels.Add(FColor(i < 2 ? 200 : 0, 0, 0, 255)); }
	UCourseCoverageSubsystem::DownsampleMask(pixels, 2, 2, 1, out);
	ExpectInt(TEXT("Half-cut block averages"), 100, out.Num() == 1 ? out[0] : -1);
}

// ---------------------------------------------------------------- saves and controls

void AGolfSystemTest::RunSaveAndControlTests()
{
	UGolfSaveSubsystem* saves = GetGI(GetWorld())->GetSubsystem<UGolfSaveSubsystem>();
	ExpectInt(TEXT("Three save slots"), 3, saves->GetSlotNames().Num());
	ExpectTrue(TEXT("The autosave is not one of them"), !saves->GetSlotNames().Contains(TEXT("Auto")));
	ExpectTrue(TEXT("Playing from the editor is in no slot"), saves->GetCurrentSlot().IsEmpty());
	ExpectTrue(TEXT("So there is no morning to go back to"), !saves->CanRestartDay());

	// Debt: a little is forgiven, more sends the most expensive home.
	{
		UStaffSystem* crew = GetGI(GetWorld())->GetSubsystem<UStaffSystem>();
		const TArray<FStaffState> rosterBefore = crew->roster;
		const TArray<TObjectPtr<UStaffData>> rejectedBefore = crew->rejectedApplicants;
		crew->roster.Reset();
		for (const int32 wage : { 40, 90, 60 })
		{
			UStaffData* worker = NewObject<UStaffData>(this);
			worker->staffName = FText::AsNumber(wage);
			FStaffState& state = crew->roster.AddDefaulted_GetRef();
			state.staffData = worker;
			state.wage = wage;
		}
		TArray<FString> news;
		crew->LeaveUnpaid(10, news);
		ExpectInt(TEXT("Nobody leaves a club with money"), 3, crew->roster.Num() + news.Num());
		crew->LeaveUnpaid(-100, news);
		ExpectInt(TEXT("A little debt is only a warning"), 4, crew->roster.Num() + news.Num());
		crew->LeaveUnpaid(-900, news);
		ExpectTrue(TEXT("The most expensive leaves"), crew->roster.Num() == 2 && !crew->roster.ContainsByPredicate([](const FStaffState& state) { return state.wage == 90; }));
		crew->roster = rosterBefore;
		crew->rejectedApplicants = rejectedBefore;
	}

	// People: the same number is always the same person, and the manager comes back out of a save.
	UPeopleSystem* people = GetGI(GetWorld())->GetSubsystem<UPeopleSystem>();
	bool isSame = true;
	int32 different = 0;
	for (int32 i = 1; i <= 200; ++i)
	{
		isSame &= UPeopleSystem::MakeGolfer(i * 7919) == UPeopleSystem::MakeGolfer(i * 7919);
		different += UPeopleSystem::MakeGolfer(i * 7919) == UPeopleSystem::MakeGolfer((i + 1) * 7919) ? 0 : 1;
	}
	ExpectTrue(TEXT("A golfer looks the same every time"), isSame);
	ExpectTrue(TEXT("Strangers look different"), different >= 198);
	const FPersonLook before = people->GetManager();
	const int32 crewBefore = people->GetCrewColor();
	UGolfSaveGame* memory = NewObject<UGolfSaveGame>(this);
	people->WriteToSave(*memory);
	FPersonLook changed = UPeopleSystem::MakeGolfer(12345);
	people->SetManager(changed);
	people->SetCrewColor(3);
	int32 number = 0;
	FString name;
	for (int32 i = 0; i < 60; ++i)
	{
		people->Arrive(number, name);
		people->Leave(number);
	}
	ExpectTrue(TEXT("Some golfers are remembered"), people->GetKnownGuests().Num() > 0);
	UGolfSaveGame* later = NewObject<UGolfSaveGame>(this);
	people->WriteToSave(*later);
	const int32 knownCount = people->GetKnownGuests().Num();
	people->ResetToNewGame();
	ExpectInt(TEXT("A new game knows nobody"), 0, people->GetKnownGuests().Num());
	people->ReadFromSave(*later);
	ExpectTrue(TEXT("The manager is saved"), people->GetManager() == changed);
	ExpectInt(TEXT("The uniform color is saved"), 3, people->GetCrewColor());
	ExpectInt(TEXT("The regulars are saved"), knownCount, people->GetKnownGuests().Num());
	ExpectTrue(TEXT("The crew wears that color"), people->MakeStaff(TEXT("Bob")).shirt == 3 && !UPeopleSystem::IsWoman(people->MakeStaff(TEXT("Bob"))) && UPeopleSystem::IsWoman(people->MakeStaff(TEXT("Dot"))));
	people->ReadFromSave(*memory);
	ExpectTrue(TEXT("And everything can go back"), people->GetManager() == before && people->GetCrewColor() == crewBefore);

	// A slot of its own, so the player's games are never touched.
	const FString slot = TEXT("SystemTest");
	ExpectTrue(TEXT("A slot saves"), saves->SaveToSlot(slot));
	ExpectTrue(TEXT("The menu can read it"), saves->GetSlotInfo(slot).isUsed && saves->GetSlotInfo(slot).day >= 1);
	ExpectTrue(TEXT("Saving elsewhere keeps the slot in play"), saves->GetCurrentSlot().IsEmpty());
	saves->DeleteSave(slot);
	ExpectTrue(TEXT("Deleting empties it"), !saves->GetSlotInfo(slot).isUsed);

	UGolfControls* controls = GetGI(GetWorld())->GetSubsystem<UGolfControls>();
	const bool wasUsingPad = controls->IsUsingPad();
	TSet<FKey> pads;
	TSet<FKey> games;
	int32 padCount = 0;
	for (const FGolfControl& control : UGolfControls::GetAll())
	{
		games.Add(control.game);
		if (control.pad.IsValid())
		{
			pads.Add(control.pad);
			++padCount;
		}
		ExpectTrue(FString::Printf(TEXT("%s can be reached"), control.name), controls->GetGameKey(controls->GetKey(control.game)) == control.game);
	}
	ExpectInt(TEXT("No controller button does two things"), padCount, pads.Num());
	ExpectInt(TEXT("No key is listed twice"), UGolfControls::GetAll().Num(), games.Num());
	controls->SetUsingPad(true);
	ExpectTrue(TEXT("Prompts name controller buttons"), controls->Describe(TEXT("Click to put it down, R to turn")) == TEXT("RT to put it down, LB to turn"));
	ExpectTrue(TEXT("Words are left alone"), controls->Describe(TEXT("A quiet morning. Q when you're done")) == TEXT("A quiet morning. B when you're done"));
	controls->SetUsingPad(wasUsingPad);
}

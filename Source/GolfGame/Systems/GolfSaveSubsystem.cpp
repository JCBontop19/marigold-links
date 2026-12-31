// GolfSaveSubsystem.cpp

#include "Systems/GolfSaveSubsystem.h"
#include "Data/GolfSaveGame.h"
#include "Systems/CourseManager.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/StaffSystem.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/PeopleSystem.h"
#include "Systems/CourseCoverageSubsystem.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogGolfSave, Log, All);

static const TCHAR* autoSlotName = TEXT("Auto");
static const TCHAR* profileName = TEXT("Profile");
static const TCHAR* morningSuffix = TEXT("_Morning");

void UGolfSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Collection.InitializeDependency<UStaffSystem>();
	Collection.InitializeDependency<UClubhouseSystem>();
	Collection.InitializeDependency<UDayCycleSubsystem>();
	Collection.InitializeDependency<UGuestSystem>();
	Collection.InitializeDependency<UHazardSystem>();
	Collection.InitializeDependency<UGardenSystem>();
	Collection.InitializeDependency<UGoalSystem>();
	Collection.InitializeDependency<UMachineSystem>();
	Super::Initialize(Collection);

	profile = Cast<UGolfSaveProfile>(UGameplayStatics::LoadGameFromSlot(profileName, 0));
	if (!profile)
	{
		profile = Cast<UGolfSaveProfile>(UGameplayStatics::CreateSaveGameObject(UGolfSaveProfile::StaticClass()));
	}
	MoveOldAutosave();

	if (UGameInstance* gameInstance = GetGameInstance())
	{
		if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
		{
			dayCycle->onMorningReady.AddDynamic(this, &UGolfSaveSubsystem::HandleDayStarted);   // once the grass has grown back
		}
	}
}

void UGolfSaveSubsystem::HandleDayStarted(int32 newDay)
{
	if (SaveCurrent())
	{
		UE_LOG(LogGolfSave, Display, TEXT("Autosaved at the start of day %d"), newDay);
		if (!currentSlot.IsEmpty())
		{
			WriteSlot(currentSlot + morningSuffix);
		}
	}
}

bool UGolfSaveSubsystem::SaveCurrent()
{
	return SaveToSlot(currentSlot.IsEmpty() ? FString(autoSlotName) : currentSlot);
}

bool UGolfSaveSubsystem::SaveToSlot(const FString& slotName)
{
	const bool ok = WriteSlot(slotName);
	if (ok && slotName != currentSlot && GetSlotNames().Contains(slotName))
	{
		// A copy needs this game's morning too, or Restart Day there would bring back whatever was in the slot before.
		USaveGame* morning = CanRestartDay() ? UGameplayStatics::LoadGameFromSlot(currentSlot + morningSuffix, 0) : nullptr;
		if (morning)
		{
			UGameplayStatics::SaveGameToSlot(morning, slotName + morningSuffix, 0);
		}
		else
		{
			UGameplayStatics::DeleteGameInSlot(slotName + morningSuffix, 0);
		}
	}
	if (ok)
	{
		onGameSaved.Broadcast(slotName);
	}
	return ok;
}

void UGolfSaveSubsystem::SetCurrentSlot(const FString& slotName)
{
	currentSlot = slotName;
	if (profile && !slotName.IsEmpty() && profile->lastSlot != slotName)
	{
		profile->lastSlot = slotName;
		UGameplayStatics::SaveGameToSlot(profile, profileName, 0);
	}
}

void UGolfSaveSubsystem::MoveOldAutosave()
{
	// Versions before the slots kept one autosave for everybody. It gets the first empty slot, once.
	if (!profile || profile->hasMovedAutosave)
	{
		return;
	}
	if (USaveGame* old = UGameplayStatics::DoesSaveGameExist(autoSlotName, 0) ? UGameplayStatics::LoadGameFromSlot(autoSlotName, 0) : nullptr)
	{
		const FString newest = GetMostRecentSlot();
		const FString* empty = nullptr;
		const TArray<FString> names = GetSlotNames();
		for (const FString& slotName : names)
		{
			empty = !empty && !UGameplayStatics::DoesSaveGameExist(slotName, 0) ? &slotName : empty;
		}
		if (!empty || !UGameplayStatics::SaveGameToSlot(old, *empty, 0))
		{
			return;   // every slot is taken: try again once the player has made room
		}
		const UGolfSaveGame* oldGame = Cast<UGolfSaveGame>(old);
		if (oldGame && (newest.IsEmpty() || oldGame->savedAt > GetSlotInfo(newest).savedAt))
		{
			profile->lastSlot = *empty;
		}
		UE_LOG(LogGolfSave, Display, TEXT("The old autosave is now %s"), **empty);
	}
	profile->hasMovedAutosave = true;
	UGameplayStatics::SaveGameToSlot(profile, profileName, 0);
}

bool UGolfSaveSubsystem::CanRestartDay() const
{
	return !currentSlot.IsEmpty() && UGameplayStatics::DoesSaveGameExist(currentSlot + morningSuffix, 0);
}

void UGolfSaveSubsystem::SetPendingRestartDay()
{
	pendingLoadSlot = CanRestartDay() ? currentSlot + morningSuffix : FString();
}

bool UGolfSaveSubsystem::WriteSlot(const FString& slotName)
{
	UGameInstance* gameInstance = GetGameInstance();
	if (!gameInstance)
	{
		return false;
	}

	UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>();
	UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>();
	UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>();
	UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>();
	UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>();
	if (!course || !staff || !clubhouse || !dayCycle || !guests || !hazards)
	{
		UE_LOG(LogGolfSave, Error, TEXT("Save failed: a system is missing"));
		return false;
	}

	// Something carried to another spot is in nobody's list while it is in hand. Put it back first, or it is gone.
	if (const UWorld* world = gameInstance->GetWorld())
	{
		if (UCourseDecorSubsystem* garden = world->GetSubsystem<UCourseDecorSubsystem>())
		{
			garden->PutBackHeld();
		}
		if (UClubhouseDecorSubsystem* furniture = world->GetSubsystem<UClubhouseDecorSubsystem>())
		{
			furniture->PutBackHeld();
		}
	}

	UGolfSaveGame* save = Cast<UGolfSaveGame>(UGameplayStatics::CreateSaveGameObject(UGolfSaveGame::StaticClass()));
	if (!save)
	{
		return false;
	}

	save->savedAt = FDateTime::Now();
	save->courseLayout = UGolfSaveGame::currentCourseLayout;
	course->WriteToSave(*save);
	dayCycle->WriteToSave(*save);
	staff->WriteToSave(*save);
	clubhouse->WriteToSave(*save);
	guests->WriteToSave(*save);
	hazards->WriteToSave(*save);
	if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
	{
		garden->WriteToSave(*save);
	}
	if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
	{
		goals->WriteToSave(*save);
	}
	if (UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>())
	{
		machines->WriteToSave(*save);
	}
	if (const UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>())
	{
		jobs->WriteToSave(*save);
	}
	if (const UMenuSystem* menu = gameInstance->GetSubsystem<UMenuSystem>())
	{
		menu->WriteToSave(*save);
	}
	if (const UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>())
	{
		extras->WriteToSave(*save);
	}
	if (const UPeopleSystem* people = gameInstance->GetSubsystem<UPeopleSystem>())
	{
		people->WriteToSave(*save);
	}
	if (const UCourseDecorSystem* decor = gameInstance->GetSubsystem<UCourseDecorSystem>())
	{
		decor->WriteToSave(*save);
	}
	if (UWorld* world = gameInstance->GetWorld())
	{
		if (UCourseCoverageSubsystem* coverage = world->GetSubsystem<UCourseCoverageSubsystem>())
		{
			coverage->WriteMaskToSave(*save);
		}
	}

	const bool ok = UGameplayStatics::SaveGameToSlot(save, slotName, 0);
	UE_LOG(LogGolfSave, Display, TEXT("Save '%s': %s (day %d, cash %d)"),
		*slotName, ok ? TEXT("ok") : TEXT("FAILED"), save->currentDay, save->playerCash);
	return ok;
}

bool UGolfSaveSubsystem::LoadFromSlot(const FString& slotName)
{
	UGameInstance* gameInstance = GetGameInstance();
	if (!gameInstance || !UGameplayStatics::DoesSaveGameExist(slotName, 0))
	{
		UE_LOG(LogGolfSave, Warning, TEXT("Load '%s': no such save"), *slotName);
		return false;
	}

	UGolfSaveGame* save = Cast<UGolfSaveGame>(UGameplayStatics::LoadGameFromSlot(slotName, 0));
	if (!save)
	{
		UE_LOG(LogGolfSave, Warning, TEXT("Load '%s': unreadable"), *slotName);
		return false;
	}
	if (save->version > UGolfSaveGame::currentVersion)
	{
		UE_LOG(LogGolfSave, Warning, TEXT("Load '%s': saved by a newer version (%d)"), *slotName, save->version);
		return false;
	}

	save->LeaveOldCourse();

	UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>();
	UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>();
	UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>();
	UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>();
	UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>();
	if (!course || !staff || !clubhouse || !dayCycle || !guests || !hazards)
	{
		return false;
	}

	course->ReadFromSave(*save);
	dayCycle->ReadFromSave(*save);
	staff->ReadFromSave(*save);
	clubhouse->ReadFromSave(*save);
	guests->ReadFromSave(*save);
	hazards->ReadFromSave(*save);
	if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
	{
		garden->ReadFromSave(*save);
	}
	if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
	{
		goals->ReadFromSave(*save);
	}
	if (UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>())
	{
		machines->ReadFromSave(*save);
	}
	if (UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>())
	{
		jobs->ReadFromSave(*save);
	}
	if (UMenuSystem* menu = gameInstance->GetSubsystem<UMenuSystem>())
	{
		menu->ReadFromSave(*save);
	}
	if (UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>())
	{
		extras->ReadFromSave(*save);
	}
	if (UPeopleSystem* people = gameInstance->GetSubsystem<UPeopleSystem>())
	{
		people->ReadFromSave(*save);
	}
	if (UCourseDecorSystem* decor = gameInstance->GetSubsystem<UCourseDecorSystem>())
	{
		decor->ReadFromSave(*save);
	}
	if (UWorld* world = gameInstance->GetWorld())
	{
		if (UCourseCoverageSubsystem* coverage = world->GetSubsystem<UCourseCoverageSubsystem>())
		{
			coverage->ApplyMaskFromSave(*save);
		}
	}

	UE_LOG(LogGolfSave, Display, TEXT("Loaded '%s' (day %d, cash %d)"), *slotName, save->currentDay, save->playerCash);
	FString base = slotName;
	const bool isMorning = base.RemoveFromEnd(morningSuffix);
	SetCurrentSlot(GetSlotNames().Contains(base) ? base : FString());
	onGameLoaded.Broadcast();
	if (isMorning && !currentSlot.IsEmpty())
	{
		UGameplayStatics::SaveGameToSlot(save, currentSlot, 0);   // the rest of that day never happened
	}
	return true;
}

bool UGolfSaveSubsystem::DoesSaveExist(const FString& slotName) const
{
	return UGameplayStatics::DoesSaveGameExist(slotName, 0);
}

bool UGolfSaveSubsystem::DeleteSave(const FString& slotName)
{
	UGameplayStatics::DeleteGameInSlot(slotName + morningSuffix, 0);
	if (profile && profile->lastSlot == slotName)
	{
		profile->lastSlot.Reset();
		UGameplayStatics::SaveGameToSlot(profile, profileName, 0);
	}
	return UGameplayStatics::DeleteGameInSlot(slotName, 0);
}

bool UGolfSaveSubsystem::GetSaveInfo(const FString& slotName, int32& day, int32& cash, FString& savedAtLocal) const
{
	const FGolfSlotInfo info = GetSlotInfo(slotName);
	day = info.day;
	cash = info.cash;
	savedAtLocal = info.GetWhen();
	return info.isUsed;
}

FString FGolfSlotInfo::GetWhen() const
{
	static const TCHAR* const months[] = { TEXT("January"), TEXT("February"), TEXT("March"), TEXT("April"), TEXT("May"), TEXT("June"),
		TEXT("July"), TEXT("August"), TEXT("September"), TEXT("October"), TEXT("November"), TEXT("December") };
	return FString::Printf(TEXT("%s %d at %d:%02d %s"), months[savedAt.GetMonth() - 1], savedAt.GetDay(), savedAt.GetHour12(), savedAt.GetMinute(), savedAt.IsMorning() ? TEXT("AM") : TEXT("PM"));
}

FGolfSlotInfo UGolfSaveSubsystem::GetSlotInfo(const FString& slotName) const
{
	FGolfSlotInfo info;
	const UGolfSaveGame* save = UGameplayStatics::DoesSaveGameExist(slotName, 0) ? Cast<UGolfSaveGame>(UGameplayStatics::LoadGameFromSlot(slotName, 0)) : nullptr;
	if (save)
	{
		info.isUsed = true;
		info.clubName = save->clubName;
		info.day = save->currentDay;
		info.cash = save->playerCash;
		info.savedAt = save->savedAt;
	}
	return info;
}

TArray<FString> UGolfSaveSubsystem::GetSlotNames() const
{
	return { TEXT("Slot1"), TEXT("Slot2"), TEXT("Slot3") };
}

FText UGolfSaveSubsystem::GetSlotLabel(const FString& slotName) const
{
	int32 day = 0;
	int32 cash = 0;
	FString savedAt;
	if (!GetSaveInfo(slotName, day, cash, savedAt))
	{
		return NSLOCTEXT("GolfSave", "SlotEmpty", "Empty");
	}
	return FText::Format(NSLOCTEXT("GolfSave", "SlotLabel", "Day {0} - ${1} - {2}"),
		FText::AsNumber(day), FText::AsNumber(cash), FText::FromString(savedAt));
}

void UGolfSaveSubsystem::StartNewGame()
{
	FString empty;
	for (const FString& slotName : GetSlotNames())
	{
		empty = empty.IsEmpty() && !UGameplayStatics::DoesSaveGameExist(slotName, 0) ? slotName : empty;
	}
	SetCurrentSlot(empty);
	ResetSystems();
}

void UGolfSaveSubsystem::StartNewGameInSlot(const FString& slotName)
{
	DeleteSave(slotName);
	SetCurrentSlot(slotName);
	ResetSystems();
	SaveCurrent();
	WriteSlot(slotName + morningSuffix);
}

void UGolfSaveSubsystem::SaveFirstMorning()
{
	SaveCurrent();
	if (!currentSlot.IsEmpty())
	{
		WriteSlot(currentSlot + morningSuffix);
	}
}

void UGolfSaveSubsystem::ResetSystems()
{
	pendingLoadSlot.Empty();

	UGameInstance* gameInstance = GetGameInstance();
	if (!gameInstance) { return; }

	UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>();
	UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>();
	UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>();
	UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>();
	UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>();
	if (!course || !staff || !clubhouse || !dayCycle || !guests || !hazards) { return; }

	course->ResetToNewGame();
	dayCycle->ResetToNewGame();
	staff->ResetToNewGame();
	clubhouse->ResetToNewGame();
	guests->ResetToNewGame();
	hazards->ResetToNewGame();
	if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
	{
		garden->ResetToNewGame();
	}
	if (UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>())
	{
		machines->ResetToNewGame();
	}
	if (UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>())
	{
		jobs->ResetToNewGame();
	}
	if (UMenuSystem* menu = gameInstance->GetSubsystem<UMenuSystem>())
	{
		menu->ResetToNewGame();
	}
	if (UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>())
	{
		extras->ResetToNewGame();
	}
	if (UPeopleSystem* people = gameInstance->GetSubsystem<UPeopleSystem>())
	{
		people->ResetToNewGame();
	}
	if (UCourseDecorSystem* decor = gameInstance->GetSubsystem<UCourseDecorSystem>())
	{
		decor->ResetToNewGame();
	}
	// Last: the first goals are set from what the course has, and that has to be the new one.
	if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
	{
		goals->ResetToNewGame();
	}
	if (UWorld* world = gameInstance->GetWorld())
	{
		if (UCourseCoverageSubsystem* coverage = world->GetSubsystem<UCourseCoverageSubsystem>())
		{
			coverage->ClearMask();
		}
	}

	UE_LOG(LogGolfSave, Display, TEXT("New game started"));
	onGameLoaded.Broadcast();
}

void UGolfSaveSubsystem::SetPendingLoadSlot(const FString& slotName)
{
	pendingLoadSlot = slotName;
}

bool UGolfSaveSubsystem::LoadPendingSlot()
{
	if (pendingLoadSlot.IsEmpty()) { return false; }
	const FString slot = pendingLoadSlot;
	pendingLoadSlot.Empty();
	return LoadFromSlot(slot);
}

FString UGolfSaveSubsystem::GetMostRecentSlot() const
{
	if (profile && !profile->lastSlot.IsEmpty() && UGameplayStatics::DoesSaveGameExist(profile->lastSlot, 0))
	{
		return profile->lastSlot;
	}
	FString best;
	FDateTime bestTime = FDateTime::MinValue();
	for (const FString& slotName : GetSlotNames())
	{
		if (!UGameplayStatics::DoesSaveGameExist(slotName, 0))
		{
			continue;
		}
		const UGolfSaveGame* save = Cast<UGolfSaveGame>(UGameplayStatics::LoadGameFromSlot(slotName, 0));
		if (save && save->savedAt >= bestTime)
		{
			best = slotName;
			bestTime = save->savedAt;
		}
	}
	return best;
}

// ---------------------------------------------------------------- Console

static UGolfSaveSubsystem* GetSaveSubsystem(UWorld* world)
{
	return (world && world->GetGameInstance()) ? world->GetGameInstance()->GetSubsystem<UGolfSaveSubsystem>() : nullptr;
}

static FAutoConsoleCommandWithWorldAndArgs GolfSaveCmd(
	TEXT("golf.Save"),
	TEXT("golf.Save [slot]: save the game (default slot Slot1)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		if (UGolfSaveSubsystem* saves = GetSaveSubsystem(world))
		{
			saves->SaveToSlot(args.Num() > 0 ? args[0] : TEXT("Slot1"));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GolfLoadCmd(
	TEXT("golf.Load"),
	TEXT("golf.Load [slot]: load the game (default slot Slot1, use Auto for the autosave)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		if (UGolfSaveSubsystem* saves = GetSaveSubsystem(world))
		{
			saves->LoadFromSlot(args.Num() > 0 ? args[0] : TEXT("Slot1"));
		}
	}));

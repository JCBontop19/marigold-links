// CourseManager.cpp

#include "Systems/CourseManager.h"
#include "Systems/GuestSystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Data/GolfSaveGame.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"

void UCourseManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	holeDataList.Reset();
	holeStates.Reset();
	playerCash = startingCash;
	ownedEquipmentTier = 0;

	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (!registry)
	{
		UE_LOG(LogTemp, Error, TEXT("CourseManager: no Golf Data Registry assigned. Project Settings > Game > Golf Game."));
		return;
	}

	for (UHoleData* hole : registry->holes)
	{
		if (hole)
		{
			holeDataList.Add(hole);
		}
	}

	holeDataList.Sort([](const UHoleData& a, const UHoleData& b)
	{
		return a.holeNumber < b.holeNumber;
	});

	for (const UHoleData* hole : holeDataList)
	{
		holeStates.Add(MakeStartingState(*hole));
	}

	UE_LOG(LogTemp, Log, TEXT("CourseManager: loaded %d holes"), holeDataList.Num());
}

FHoleState UCourseManager::MakeStartingState(const UHoleData& hole)
{
	FHoleState state;
	state.holeNumber = hole.holeNumber;
	state.isUnlocked = hole.startsUnlocked || hole.countsForRevenue;
	state.fairwayCondition = hole.startingFairwayCondition;
	state.roughCondition = hole.startingRoughCondition;
	state.greenCondition = hole.startingGreenCondition;
	return state;
}

// ---------------------------------------------------------------- Cash

void UCourseManager::AddCash(int32 amount)
{
	playerCash += amount;
	onCashChanged.Broadcast(playerCash);
}

bool UCourseManager::TrySpendCash(int32 amount)
{
	if (amount < 0 || playerCash < amount)
	{
		return false;
	}
	playerCash -= amount;
	onCashChanged.Broadcast(playerCash);
	return true;
}

// ---------------------------------------------------------------- Equipment

UEquipmentData* UCourseManager::GetOwnedEquipmentData() const
{
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (!registry)
	{
		return nullptr;
	}
	for (UEquipmentData* equipment : registry->equipment)
	{
		if (equipment && equipment->IsMower() && equipment->tier == FMath::Max(0, GetMowerInUse()))
		{
			return equipment;
		}
	}
	return nullptr;
}

void UCourseManager::SetMowerInUse(int32 tier)
{
	if (tier != mowerInUse)
	{
		mowerInUse = tier;
		onEquipmentTierChanged.Broadcast(ownedEquipmentTier);   // the mower Blueprint reads its size and speed again
	}
}

FText UCourseManager::GetRestoreReason(int32 restoredNeeded) const
{
	const int32 left = restoredNeeded - GetRestoredCount();
	return left <= 0 ? FText::GetEmpty()
		: FText::Format(NSLOCTEXT("Course", "RestoreMore", "Restore {0} more {0}|plural(one=hole,other=holes)"), left);
}

FText UCourseManager::GetLockReason(const UEquipmentData* equipment) const
{
	const UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
	if (!equipment || !machines)
	{
		return FText::GetEmpty();
	}
	const FText holes = GetRestoreReason(equipment->restoredNeeded);
	if (!holes.IsEmpty())
	{
		return holes;
	}
	if (equipment->upgrade.ToString().StartsWith(TEXT("Cart")) && !machines->IsOwned(EGolfMachine::GolfCart))
	{
		return NSLOCTEXT("Course", "NeedsCart", "Buy the golf cart first");
	}
	if ((equipment->upgrade == TEXT("RangeBays") || equipment->cart == EGolfMachine::RangeCart) && !machines->HasUpgrade(TEXT("DrivingRange")))
	{
		return NSLOCTEXT("Course", "NeedsRange", "Open the driving range first");
	}
	if (equipment->upgrade == TEXT("CartReturn"))
	{
		const UExtrasSystem* extras = GetGameInstance()->GetSubsystem<UExtrasSystem>();
		if (!extras || extras->GetClubCarts() <= 0)
		{
			return NSLOCTEXT("Course", "NeedsClubCart", "Buy a club cart first");
		}
	}
	if (equipment->upgrade == TEXT("Barn3") && machines->GetBarnLevel() < 2)
	{
		return NSLOCTEXT("Course", "NeedsBarn2", "Build barn level 2 first");
	}
	return machines->GetBarnLevel() < equipment->barnNeeded
		? FText::Format(NSLOCTEXT("Course", "NoSpace", "No space. Needs barn level {0}"), equipment->barnNeeded) : FText::GetEmpty();
}

FString UCourseManager::GetOpenedBy(int32 restored) const
{
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	TArray<FString> names;
	if (registry && restored > 0)
	{
		for (const UEquipmentData* equipment : registry->equipment)
		{
			if (equipment && equipment->restoredNeeded == restored)
			{
				names.Add(equipment->equipmentName.ToString());
			}
		}
		for (const URoomData* room : registry->rooms)
		{
			if (room && room->restoredNeeded == restored)
			{
				names.Add(room->displayName.ToString());
			}
		}
	}
	if (restored == 1)
	{
		names.Add(TEXT("the full garden catalogue"));
	}
	if (restored == UExtrasSystem::mailRestored)
	{
		names.Add(TEXT("a mailbox by the clubhouse (no charge)"));
	}
	if (restored == UGuestSystem::nightRestored)
	{
		names.Add(TEXT("night golf"));
	}
	return FString::Join(names, TEXT(", "));
}

bool UCourseManager::PurchaseEquipment(UEquipmentData* equipment)
{
	if (!GetLockReason(equipment).IsEmpty())
	{
		return false;
	}
	if (equipment && equipment->upgrade == TEXT("CompostSack"))
	{
		UGardenSystem* garden = GetGameInstance()->GetSubsystem<UGardenSystem>();
		const int32 amount = garden ? garden->GetCompost() : 0;
		if (amount <= 0)
		{
			return false;
		}
		garden->AddCompost(-amount);
		AddCash(amount * UGardenSystem::sackPrice);
		return true;
	}
	if (equipment && equipment->upgrade == TEXT("ClubCart"))
	{
		UExtrasSystem* extras = GetGameInstance()->GetSubsystem<UExtrasSystem>();   // these are bought one after another
		return extras && extras->GetClubCarts() < UExtrasSystem::maxClubCarts && TrySpendCash(equipment->cost) && extras->AddClubCart();
	}
	if (equipment && !equipment->upgrade.IsNone())
	{
		UMachineSystem* gear = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
		return gear && !gear->HasUpgrade(equipment->upgrade) && TrySpendCash(equipment->cost) && gear->AddUpgrade(equipment->upgrade);
	}
	if (equipment && equipment->boots > 0)
	{
		UMachineSystem* gear = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
		return gear && gear->GetBootsLevel() < equipment->boots && TrySpendCash(equipment->cost) && gear->SetBootsLevel(equipment->boots);
	}
	if (equipment && equipment->IsCart())
	{
		UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
		return machines && !machines->IsOwned(equipment->cart) && TrySpendCash(equipment->cost) && machines->AddCart(equipment->cart);
	}
	if (!equipment || equipment->tier <= ownedEquipmentTier)
	{
		return false;
	}
	if (!TrySpendCash(equipment->cost))
	{
		return false;
	}
	ownedEquipmentTier = equipment->tier;
	onEquipmentTierChanged.Broadcast(ownedEquipmentTier);
	return true;
}

// ---------------------------------------------------------------- Holes

TArray<UHoleData*> UCourseManager::GetAllHoleData() const
{
	TArray<UHoleData*> result;
	result.Reserve(holeDataList.Num());
	for (const TObjectPtr<UHoleData>& hole : holeDataList)
	{
		result.Add(hole);
	}
	return result;
}

UHoleData* UCourseManager::GetHoleData(int32 holeNumber) const
{
	for (const TObjectPtr<UHoleData>& hole : holeDataList)
	{
		if (hole && hole->holeNumber == holeNumber)
		{
			return hole;
		}
	}
	return nullptr;
}

FHoleState* UCourseManager::FindHoleState(int32 holeNumber)
{
	return holeStates.FindByPredicate([holeNumber](const FHoleState& s) { return s.holeNumber == holeNumber; });
}

const FHoleState* UCourseManager::FindHoleState(int32 holeNumber) const
{
	return holeStates.FindByPredicate([holeNumber](const FHoleState& s) { return s.holeNumber == holeNumber; });
}

bool UCourseManager::GetHoleState(int32 holeNumber, FHoleState& outState) const
{
	if (const FHoleState* state = FindHoleState(holeNumber))
	{
		outState = *state;
		return true;
	}
	return false;
}

bool UCourseManager::IsHoleUnlocked(int32 holeNumber) const
{
	const FHoleState* state = FindHoleState(holeNumber);
	return state && state->isUnlocked;
}

bool UCourseManager::CanUnlockHole(int32 holeNumber) const
{
	const UHoleData* data = GetHoleData(holeNumber);
	const FHoleState* state = FindHoleState(holeNumber);
	if (!data || !state || state->isUnlocked)
	{
		return false;
	}
	return data->IsUnlockableWith(ownedEquipmentTier, playerCash);
}

bool UCourseManager::TryUnlockHole(int32 holeNumber)
{
	if (!CanUnlockHole(holeNumber))
	{
		return false;
	}

	const UHoleData* data = GetHoleData(holeNumber);
	FHoleState* state = FindHoleState(holeNumber);

	TrySpendCash(data->unlockCost);
	state->isUnlocked = true;
	onHoleUnlocked.Broadcast(holeNumber);
	return true;
}

int32 UCourseManager::GetUnlockedHoleCount() const
{
	int32 count = 0;
	for (const FHoleState& state : holeStates)
	{
		if (state.isUnlocked)
		{
			++count;
		}
	}
	return count;
}

int32 UCourseManager::GetRevenueHoleCount() const
{
	int32 count = 0;
	for (const FHoleState& state : holeStates)
	{
		const UHoleData* hole = GetHoleData(state.holeNumber);
		if (state.isUnlocked && hole && hole->countsForRevenue)
		{
			++count;
		}
	}
	return count;
}

TArray<int32> UCourseManager::GetUnlockedHoleNumbers() const
{
	TArray<int32> result;
	for (const FHoleState& state : holeStates)
	{
		if (state.isUnlocked)
		{
			result.Add(state.holeNumber);
		}
	}
	return result;
}

// ---------------------------------------------------------------- Conditions

float UCourseManager::GetCondition(int32 holeNumber, EConditionStat stat) const
{
	const FHoleState* state = FindHoleState(holeNumber);
	if (!state)
	{
		return 0.0f;
	}
	switch (stat)
	{
	case EConditionStat::Fairway: return state->fairwayCondition;
	case EConditionStat::Rough:   return state->roughCondition;
	case EConditionStat::Green:   return state->greenCondition;
	}
	return 0.0f;
}

FString UCourseManager::GetHoleName(int32 holeNumber) const
{
	if (holeNames.IsValidIndex(holeNumber) && !holeNames[holeNumber].IsEmpty())
	{
		return holeNames[holeNumber];
	}
	const UHoleData* hole = GetHoleData(holeNumber);
	return hole ? hole->displayName.ToString() : FString();
}

void UCourseManager::SetHoleName(int32 holeNumber, const FString& name)
{
	const UHoleData* hole = GetHoleData(holeNumber);
	if (!hole)
	{
		return;
	}
	holeNames.SetNum(FMath::Max(holeNames.Num(), holeNumber + 1));
	const FString clean = name.TrimStartAndEnd().Left(maxNameLength);
	holeNames[holeNumber] = clean.Equals(hole->displayName.ToString()) ? FString() : clean;
	onNamesChanged.Broadcast();
}

float UCourseManager::GetHoleCondition(int32 holeNumber) const
{
	return GetCondition(holeNumber, EConditionStat::Fairway) * UGuestSystem::fairwayWeight
		+ GetCondition(holeNumber, EConditionStat::Rough) * UGuestSystem::roughWeight
		+ GetCondition(holeNumber, EConditionStat::Green) * UGuestSystem::greenWeight;
}

bool UCourseManager::IsRestored(int32 holeNumber) const
{
	const FHoleState* state = FindHoleState(holeNumber);
	return state && state->isRestored;
}

int32 UCourseManager::GetRestoredCount() const
{
	int32 count = 0;
	for (const FHoleState& state : holeStates)
	{
		count += state.isRestored ? 1 : 0;
	}
	return count;
}

const FCourseLandmark* UCourseManager::GetLandmark(int32 holeNumber)
{
	static const FCourseLandmark gazebo{ TEXT("gazebo"), TEXT("Gazebo"), 350, 0.5f };
	return holeNumber == 3 ? &gazebo : nullptr;
}

bool UCourseManager::IsLandmarkReady(int32 holeNumber) const
{
	const FCourseLandmark* landmark = GetLandmark(holeNumber);
	const UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
	return !landmark || !machines || machines->HasUpgrade(landmark->upgrade);
}

bool UCourseManager::RebuildLandmark(int32 holeNumber)
{
	const FCourseLandmark* landmark = GetLandmark(holeNumber);
	UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
	if (!landmark || !machines || machines->HasUpgrade(landmark->upgrade) || GetHoleCondition(holeNumber) < landmark->offeredAt || !TrySpendCash(landmark->price))
	{
		return false;
	}
	return machines->AddUpgrade(landmark->upgrade);
}

TArray<int32> UCourseManager::CheckRestoredHoles()
{
	TArray<int32> restored;
	for (FHoleState& state : holeStates)
	{
		const UHoleData* hole = GetHoleData(state.holeNumber);
		if (hole && hole->countsForRevenue && state.isUnlocked && !state.isRestored && GetHoleCondition(state.holeNumber) >= restoredAt && IsLandmarkReady(state.holeNumber))
		{
			state.isRestored = true;
			restored.Add(state.holeNumber);
		}
	}
	for (const int32 holeNumber : restored)
	{
		onHoleRestored.Broadcast(holeNumber);
	}
	return restored;
}

void UCourseManager::ApplyConditionChange(int32 holeNumber, EConditionStat stat, float delta)
{
	FHoleState* state = FindHoleState(holeNumber);
	if (!state)
	{
		return;
	}

	float* value = nullptr;
	switch (stat)
	{
	case EConditionStat::Fairway: value = &state->fairwayCondition; break;
	case EConditionStat::Rough:   value = &state->roughCondition;   break;
	case EConditionStat::Green:   value = &state->greenCondition;   break;
	}
	if (!value)
	{
		return;
	}

	*value = FMath::Clamp(*value + delta, 0.0f, 1.0f);
	onHoleConditionChanged.Broadcast(holeNumber, stat);
}

void UCourseManager::DebugSetEquipmentTier(int32 newTier)
{
	ownedEquipmentTier = FMath::Max(0, newTier);
	onEquipmentTierChanged.Broadcast(ownedEquipmentTier);
}

void UCourseManager::DebugUnlockAllHoles()
{
	for (FHoleState& state : holeStates)
	{
		if (!state.isUnlocked)
		{
			state.isUnlocked = true;
			onHoleUnlocked.Broadcast(state.holeNumber);
		}
	}
}

static FAutoConsoleCommandWithWorld GolfUnlockAllCmd(
	TEXT("golf.UnlockAll"),
	TEXT("golf.UnlockAll: unlock every hole for testing (free)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* world)
	{
		UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
		if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
		{
			course->DebugUnlockAllHoles();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GolfSetTierCmd(
	TEXT("golf.SetTier"),
	TEXT("golf.SetTier <n>: set the owned equipment tier for testing (free)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		if (!world || !world->GetGameInstance() || args.Num() < 1)
		{
			return;
		}
		if (UCourseManager* course = world->GetGameInstance()->GetSubsystem<UCourseManager>())
		{
			course->DebugSetEquipmentTier(FCString::Atoi(*args[0]));
		}
	}));

// ---------------------------------------------------------------- Save and load

void UCourseManager::WriteToSave(UGolfSaveGame& save) const
{
	save.playerCash = playerCash;
	save.ownedEquipmentTier = ownedEquipmentTier;
	save.holeStates = holeStates;
	save.holesVersion = UGolfSaveGame::currentHolesVersion;
	save.clubName = clubName;
	save.holeNames = holeNames;
}

void UCourseManager::ReadFromSave(const UGolfSaveGame& save)
{
	clubName = save.clubName;
	holeNames = save.holeNames;
	playerCash = save.playerCash;
	ownedEquipmentTier = save.ownedEquipmentTier;
	for (const FHoleState& saved : save.holeStates)
	{
		if (FHoleState* state = FindHoleState(saved.holeNumber))
		{
			const UHoleData* hole = GetHoleData(saved.holeNumber);
			if (save.holesVersion < 1 && hole && hole->countsForRevenue)
			{
				// Holes were bought back then. The ones that were not start run-down, the rest keep their shape.
				*state = saved.isUnlocked ? saved : MakeStartingState(*hole);
				state->isUnlocked = true;
				state->isRestored = saved.isUnlocked && GetHoleCondition(saved.holeNumber) >= restoredAt;
				continue;
			}
			*state = saved;
		}
	}
	onCashChanged.Broadcast(playerCash);
	onEquipmentTierChanged.Broadcast(ownedEquipmentTier);
}

void UCourseManager::ResetToNewGame()
{
	clubName.Reset();
	holeNames.Reset();
	playerCash = startingCash;
	ownedEquipmentTier = 0;

	holeStates.Reset();
	for (const UHoleData* hole : holeDataList)
	{
		holeStates.Add(MakeStartingState(*hole));
	}

	onCashChanged.Broadcast(playerCash);
	onEquipmentTierChanged.Broadcast(ownedEquipmentTier);
}

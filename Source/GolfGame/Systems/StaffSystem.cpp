// StaffSystem.cpp

#include "Systems/StaffSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/MenuSystem.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"

void UStaffSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	// CourseManager must exist first: hiring spends its cash.
	Collection.InitializeDependency<UCourseManager>();
	Super::Initialize(Collection);

	roster.Reset();
	rejectedApplicants.Reset();
}

UCourseManager* UStaffSystem::GetCourse() const
{
	UGameInstance* gameInstance = GetGameInstance();
	return gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
}

FStaffState* UStaffSystem::FindStaffState(const UStaffData* staff)
{
	return roster.FindByPredicate([staff](const FStaffState& s) { return s.staffData == staff; });
}

const FStaffState* UStaffSystem::FindStaffState(const UStaffData* staff) const
{
	return roster.FindByPredicate([staff](const FStaffState& s) { return s.staffData == staff; });
}

bool UStaffSystem::IsHired(const UStaffData* staff) const
{
	return FindStaffState(staff) != nullptr;
}

bool UStaffSystem::HireStaff(UStaffData* staff)
{
	UCourseManager* course = GetCourse();
	if (!staff || !course || IsHired(staff))
	{
		return false;
	}
	if (!course->TrySpendCash(staff->hireCost))
	{
		return false;
	}

	FStaffState newState;
	newState.staffData = staff;
	FillFromApplication(newState);
	roster.Add(newState);
	rejectedApplicants.RemoveAll([staff](const TObjectPtr<UStaffData>& other) { return other == staff; });
	onRosterChanged.Broadcast();
	return true;
}

bool UStaffSystem::FireStaff(UStaffData* staff)
{
	const int32 removed = roster.RemoveAll([staff](const FStaffState& s) { return s.staffData == staff; });
	if (removed > 0)
	{
		onRosterChanged.Broadcast();
		return true;
	}
	return false;
}

bool UStaffSystem::AssignToHole(UStaffData* staff, int32 holeNumber)
{
	FStaffState* state = FindStaffState(staff);
	if (!state)
	{
		return false;
	}

	if (holeNumber != -1)
	{
		if (staff->role != EStaffRole::Groundskeeper)
		{
			return false;
		}
		UCourseManager* course = GetCourse();
		if (!course || !course->IsHoleUnlocked(holeNumber))
		{
			return false;
		}
	}

	state->assignedHoleNumber = holeNumber;
	onRosterChanged.Broadcast();
	return true;
}

void UStaffSystem::RejectApplicant(UStaffData* staff)
{
	if (staff)
	{
		rejectedApplicants.AddUnique(staff);
	}
}

UApplicationPairData* UStaffSystem::GetNextApplicationPair() const
{
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (!registry)
	{
		return nullptr;
	}

	// Deciding on a pair always hires one and rejects the other, so either trace means it is done.
	auto isDecided = [this](const UStaffData* staff)
	{
		return IsHired(staff) || rejectedApplicants.ContainsByPredicate(
			[staff](const TObjectPtr<UStaffData>& other) { return other == staff; });
	};

	// Cooks and bartenders only apply once there is a room for them.
	const UClubhouseSystem* clubhouse = GetGameInstance() ? GetGameInstance()->GetSubsystem<UClubhouseSystem>() : nullptr;
	const UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
	const bool hasRangeCart = machines && machines->IsOwned(EGolfMachine::RangeCart);
	const bool hasSnackCart = machines && machines->IsOwned(EGolfMachine::SnackCart);
	const UCourseManager* course = GetCourse();
	const int32 restored = course ? course->GetRestoredCount() : 0;
	auto hasRoom = [clubhouse, restored, hasSnackCart, hasRangeCart](EStaffRole role)
	{
		if ((role == EStaffRole::ProShop && restored < 1) || (role == EStaffRole::Instructor && restored < 5) || (role == EStaffRole::SnackCart && !hasSnackCart) || (role == EStaffRole::RangePicker && !hasRangeCart))
		{
			return false;
		}
		const FName room = role == EStaffRole::Cook ? FName(TEXT("kitchen")) : role == EStaffRole::Bartender ? FName(TEXT("bar")) : NAME_None;
		return room.IsNone() || (clubhouse && clubhouse->IsRoomBuilt(room));
	};
	for (UApplicationPairData* pair : registry->applicationPairs)
	{
		if (pair && pair->applicantA && !hasRoom(pair->applicantA->role))
		{
			continue;
		}
		if (pair && pair->applicantA && pair->applicantB && !isDecided(pair->applicantA) && !isDecided(pair->applicantB))
		{
			return pair;
		}
	}
	return nullptr;
}

void UStaffSystem::RecoverMorale(float amount)
{
	for (FStaffState& state : roster)
	{
		state.morale = FMath::Clamp(state.morale + amount, 0.0f, 1.0f);
	}
	onRosterChanged.Broadcast();
}

int32 UStaffSystem::GetTotalWages() const
{
	int32 total = 0;
	for (const FStaffState& state : roster)
	{
		if (state.staffData && !state.isOffToday)
		{
			total += state.wage;
		}
	}
	return total;
}

void UStaffSystem::ApplyMoralePenalty(float amount)
{
	for (FStaffState& state : roster)
	{
		state.morale = FMath::Clamp(state.morale - amount, 0.0f, 1.0f);
	}
	onRosterChanged.Broadcast();
}

float UStaffSystem::GetMaintenanceForHole(int32 holeNumber) const
{
	float total = 0.0f;
	for (const FStaffState& state : roster)
	{
		if (state.assignedHoleNumber == holeNumber
			&& state.staffData && !state.isOffToday
			&& state.staffData->role == EStaffRole::Groundskeeper)
		{
			total += baseRestore * (1.0f + state.skill) * GetMoraleEffect(state.morale) * (state.hasGear ? gearFactor : 1.0f);
		}
	}
	return total;
}

TMap<int32, float> UStaffSystem::GetMaintenanceEffects() const
{
	TMap<int32, float> effects;
	for (const FStaffState& state : roster)
	{
		if (state.assignedHoleNumber >= 0
			&& state.staffData && !state.isOffToday
			&& state.staffData->role == EStaffRole::Groundskeeper)
		{
			effects.FindOrAdd(state.assignedHoleNumber) += baseRestore * (1.0f + state.skill) * GetMoraleEffect(state.morale) * (state.hasGear ? gearFactor : 1.0f);
		}
	}
	return effects;
}

// ---------------------------------------------------------------- Learning, raises, days off

void UStaffSystem::FillFromApplication(FStaffState& state)
{
	state.skill = state.staffData ? state.staffData->skillLevel : 0.0f;
	state.wage = state.staffData ? state.staffData->dailyWage : 0;
	state.skillAtRaise = state.skill;
	state.askWage = 0;
}

bool UStaffSystem::SetDayOff(UStaffData* staff, bool isOff)
{
	FStaffState* state = FindStaffState(staff);
	if (!state || state->isOffToday == isOff)
	{
		return false;
	}
	state->isOffToday = isOff;
	onRosterChanged.Broadcast();
	return true;
}

bool UStaffSystem::AnswerRaise(UStaffData* staff, bool isAllowed, bool& outHasLeft)
{
	outHasLeft = false;
	FStaffState* state = FindStaffState(staff);
	if (!state || state->askWage <= 0)
	{
		return false;
	}
	if (!isAllowed && FMath::FRand() < GetLeaveChance(*state))
	{
		outHasLeft = true;
		FireStaff(staff);
		RejectApplicant(staff);   // they can be asked back, at the pay they started on
		return true;
	}
	if (isAllowed)
	{
		state->wage = state->askWage;
	}
	state->morale = FMath::Clamp(state->morale + (isAllowed ? 0.2f : -0.25f), 0.0f, 1.0f);
	state->skillAtRaise = state->skill;
	state->askWage = 0;
	onRosterChanged.Broadcast();
	return true;
}

bool UStaffSystem::BuyGear(UStaffData* staff)
{
	FStaffState* state = FindStaffState(staff);
	UCourseManager* course = GetCourse();
	if (!state || state->hasGear || staff->role != EStaffRole::Groundskeeper || !course || course->GetRestoredCount() < gearRestored || !course->TrySpendCash(gearPrice))
	{
		return false;
	}
	state->hasGear = true;
	onRosterChanged.Broadcast();
	return true;
}

float UStaffSystem::GetRoleStrength(EStaffRole role) const
{
	float total = 0.0f;
	for (const FStaffState& state : roster)
	{
		if (state.staffData && !state.isOffToday && state.staffData->role == role)
		{
			total += (0.5f + state.skill) * GetMoraleEffect(state.morale);
		}
	}
	return total;
}

int32 UStaffSystem::GetServiceIncome(int32 guests) const
{
	const UClubhouseSystem* clubhouse = GetGameInstance() ? GetGameInstance()->GetSubsystem<UClubhouseSystem>() : nullptr;
	const UMenuSystem* menu = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMenuSystem>() : nullptr;
	float income = guests * 1.5f * FMath::Min(GetRoleStrength(EStaffRole::ProShop), 3.0f);
	if (clubhouse && clubhouse->IsRoomBuilt(TEXT("kitchen")))
	{
		income += guests * (1.5f + UMenuSystem::moneyPerDish * (menu ? menu->CountDishes(false) : 0)) * FMath::Min(GetRoleStrength(EStaffRole::Cook), 3.0f);
	}
	if (clubhouse && clubhouse->IsRoomBuilt(TEXT("bar")))
	{
		income += guests * (1.5f + UMenuSystem::moneyPerDish * (menu ? menu->CountDishes(true) : 0)) * FMath::Min(GetRoleStrength(EStaffRole::Bartender), 3.0f);
	}
	// A pro teaches as many lessons as there are takers, up to a full day.
	const int32 lessons = FMath::Min(guests / 5, FMath::RoundToInt(5.0f * GetRoleStrength(EStaffRole::Instructor)));
	return FMath::RoundToInt(income) + lessons * 30;
}

void UStaffSystem::FinishDay(TArray<FString>& outNews)
{
	for (FStaffState& state : roster)
	{
		if (!state.staffData)
		{
			continue;
		}
		const FString name = state.staffData->staffName.ToString();
		if (state.isOffToday)
		{
			state.isOffToday = false;
			state.daysInRow = 0;
			state.morale = FMath::Min(1.0f, state.morale + dayOffMorale);
			continue;
		}
		++state.daysInRow;
		const bool isTired = state.daysInRow > daysBeforeTired;
		state.morale = FMath::Clamp(state.morale + (isTired ? -tiredMoralePerDay : moraleRecoveryPerDay), 0.0f, 1.0f);
		if (state.daysInRow == daysBeforeTired + 1)
		{
			outNews.Add(FString::Printf(TEXT("%s could use a day off"), *name));
		}

		const bool isWorking = state.staffData->role != EStaffRole::Groundskeeper || state.assignedHoleNumber >= 1;
		if (isWorking)
		{
			state.skill = FMath::Min(1.0f, state.skill + skillPerDay * (1.2f - state.skill));
		}
		if (state.askWage == 0 && state.skill >= state.skillAtRaise + skillForRaise)
		{
			// The better they got, the more they ask, in steps of $5.
			const float more = state.wage * (state.skill - state.skillAtRaise) * 2.0f;
			state.askWage = state.wage + 5 * FMath::Max(1, FMath::RoundToInt(more / 5.0f));
			outNews.Add(FString::Printf(TEXT("%s asks for a raise. Answer at the staff board"), *name));
		}
	}
	onRosterChanged.Broadcast();
}

void UStaffSystem::LeaveUnpaid(int32 cash, TArray<FString>& outNews)
{
	const FStaffState* costly = nullptr;
	for (const FStaffState& state : roster)
	{
		costly = state.staffData && (!costly || state.wage > costly->wage) ? &state : costly;
	}
	if (cash >= 0 || !costly)
	{
		return;
	}
	UStaffData* staff = costly->staffData;
	const FString name = staff->staffName.ToString();
	if (cash > -debtPatience)
	{
		outNews.Add(FString::Printf(TEXT("The club is short on cash. %s may have to look for other work"), *name));
		return;
	}
	FireStaff(staff);
	RejectApplicant(staff);
	outNews.Add(FString::Printf(TEXT("The club could not pay %s, who found other work. Hire them back when you can"), *name));
}

FText UStaffSystem::GetRoleName(EStaffRole role)
{
	switch (role)
	{
	case EStaffRole::ProShop:    return NSLOCTEXT("Staff", "Clerk", "Shop clerk");
	case EStaffRole::Instructor: return NSLOCTEXT("Staff", "Pro", "Course pro");
	case EStaffRole::SnackCart:  return NSLOCTEXT("Staff", "Snacks", "Snack cart");
	case EStaffRole::RangePicker: return NSLOCTEXT("Staff", "Range", "Range picker");
	case EStaffRole::Cook:       return NSLOCTEXT("Staff", "Cook", "Cook");
	case EStaffRole::Bartender:  return NSLOCTEXT("Staff", "Bartender", "Bartender");
	default:                     return NSLOCTEXT("Staff", "Keeper", "Groundskeeper");
	}
}

// ---------------------------------------------------------------- Save and load

void UStaffSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.roster.Reset();
	for (const FStaffState& state : roster)
	{
		if (!state.staffData)
		{
			continue;
		}
		FSavedStaff saved;
		saved.staffData = TSoftObjectPtr<UStaffData>(state.staffData.Get());
		saved.assignedHoleNumber = state.assignedHoleNumber;
		saved.morale = state.morale;
		saved.skill = state.skill;
		saved.wage = state.wage;
		saved.skillAtRaise = state.skillAtRaise;
		saved.askWage = state.askWage;
		saved.hasGear = state.hasGear;
		saved.daysInRow = state.daysInRow;
		saved.isOffToday = state.isOffToday;
		save.roster.Add(saved);
	}

	save.rejectedApplicants.Reset();
	for (const TObjectPtr<UStaffData>& rejected : rejectedApplicants)
	{
		if (rejected)
		{
			save.rejectedApplicants.Add(TSoftObjectPtr<UStaffData>(rejected.Get()));
		}
	}
}

void UStaffSystem::ReadFromSave(const UGolfSaveGame& save)
{
	roster.Reset();
	for (const FSavedStaff& saved : save.roster)
	{
		UStaffData* data = saved.staffData.LoadSynchronous();
		if (!data)
		{
			continue;
		}
		FStaffState state;
		state.staffData = data;
		state.assignedHoleNumber = saved.assignedHoleNumber;
		state.morale = saved.morale;
		if (saved.skill >= 0.0f)
		{
			state.skill = saved.skill;
			state.wage = saved.wage;
			state.skillAtRaise = saved.skillAtRaise;
			state.askWage = saved.askWage;
			state.hasGear = saved.hasGear;
			state.daysInRow = saved.daysInRow;
			state.isOffToday = saved.isOffToday;
		}
		else
		{
			FillFromApplication(state);
		}
		roster.Add(state);
	}

	rejectedApplicants.Reset();
	for (const TSoftObjectPtr<UStaffData>& saved : save.rejectedApplicants)
	{
		if (UStaffData* data = saved.LoadSynchronous())
		{
			rejectedApplicants.Add(data);
		}
	}

	onRosterChanged.Broadcast();
}

void UStaffSystem::ResetToNewGame()
{
	roster.Reset();
	rejectedApplicants.Reset();
	onRosterChanged.Broadcast();
}

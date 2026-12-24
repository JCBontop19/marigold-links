// GardenSystem.cpp

#include "Systems/GardenSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

void UGardenSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Super::Initialize(Collection);

	states.Reset();
	compost = 0;
	if (const UCourseManager* course = GetCourse())
	{
		for (const UHoleData* hole : course->GetAllHoleData())
		{
			if (hole && hole->countsForRevenue)
			{
				FGardenState state;
				state.holeNumber = hole->holeNumber;
				state.weedMask = GetStartingWeeds(hole->holeNumber);
				states.Add(state);
			}
		}
	}
}

UCourseManager* UGardenSystem::GetCourse() const
{
	UGameInstance* gameInstance = GetGameInstance();
	return gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
}

FGardenState* UGardenSystem::FindState(int32 holeNumber)
{
	return states.FindByPredicate([holeNumber](const FGardenState& s) { return s.holeNumber == holeNumber; });
}

const FGardenState* UGardenSystem::FindState(int32 holeNumber) const
{
	return states.FindByPredicate([holeNumber](const FGardenState& s) { return s.holeNumber == holeNumber; });
}

bool UGardenSystem::HasWeed(int32 holeNumber, int32 slot) const
{
	const FGardenState* state = FindState(holeNumber);
	return state && slot >= 0 && slot < weedSlots && (state->weedMask & (1 << slot)) != 0;
}

bool UGardenSystem::IsBedPlanted(int32 holeNumber) const
{
	const FGardenState* state = FindState(holeNumber);
	return state && state->isBedPlanted;
}

int32 UGardenSystem::GetWeedCount() const
{
	const UCourseManager* course = GetCourse();
	int32 count = 0;
	for (const FGardenState& state : states)
	{
		if (course && course->IsHoleUnlocked(state.holeNumber))
		{
			count += FMath::CountBits(static_cast<uint64>(state.weedMask));
		}
	}
	return count;
}

float UGardenSystem::GetSatisfactionModifier(int32 holeNumber) const
{
	const FGardenState* state = FindState(holeNumber);
	if (!state)
	{
		return 0.0f;
	}
	return (state->isBedPlanted ? bedBonus : 0.0f) - weedPenalty * FMath::CountBits(static_cast<uint64>(state->weedMask));
}

bool UGardenSystem::PullWeed(int32 holeNumber, int32 slot)
{
	if (!HasWeed(holeNumber, slot))
	{
		return false;
	}
	FindState(holeNumber)->weedMask &= ~(1 << slot);
	compost = FMath::Min(GetCompostRoom(), compost + 1);
	const UMachineSystem* tools = GetGameInstance()->GetSubsystem<UMachineSystem>();
	if (tools && tools->HasUpgrade(TEXT("TwinWeeder")))
	{
		// The wide fork takes the next weed on the hole with it.
		for (int32 other = 0; other < weedSlots; ++other)
		{
			if (HasWeed(holeNumber, other))
			{
				FindState(holeNumber)->weedMask &= ~(1 << other);
				compost = FMath::Min(GetCompostRoom(), compost + 1);
				if (UCourseManager* course = GetCourse())
				{
					course->ApplyConditionChange(holeNumber, EConditionStat::Rough, weedRoughRestore);
				}
				onWeedPulled.Broadcast(holeNumber);
				break;
			}
		}
	}
	if (UCourseManager* course = GetCourse())
	{
		course->ApplyConditionChange(holeNumber, EConditionStat::Rough, weedRoughRestore);
	}
	onGardenChanged.Broadcast(holeNumber);
	onWeedPulled.Broadcast(holeNumber);
	return true;
}

bool UGardenSystem::PlantBed(int32 holeNumber)
{
	FGardenState* state = FindState(holeNumber);
	const UCourseManager* course = GetCourse();
	if (!state || state->isBedPlanted || compost < bedCost || !course || !course->IsHoleUnlocked(holeNumber))
	{
		return false;
	}
	compost -= bedCost;
	state->isBedPlanted = true;
	onGardenChanged.Broadcast(holeNumber);
	return true;
}

int32 UGardenSystem::GetCompostRoom() const
{
	const UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
	return machines ? machines->GetCompostRoom() : UMachineSystem::compostPerBin;
}

bool UGardenSystem::SpendCompost(int32 amount)
{
	if (amount <= 0 || compost < amount)
	{
		return false;
	}
	compost -= amount;
	onGardenChanged.Broadcast(0);
	return true;
}

bool UGardenSystem::FeedHole(int32 holeNumber)
{
	if (!FindState(holeNumber) || IsFed(holeNumber) || !SpendCompost(feedCost))
	{
		return false;
	}
	fedHoles.Add(holeNumber);
	onGardenChanged.Broadcast(holeNumber);
	return true;
}

void UGardenSystem::StartNewDay()
{
	UCourseManager* course = GetCourse();
	if (!course)
	{
		return;
	}
	const TArray<int32> fed = fedHoles;
	fedHoles.Reset();
	for (const int32 holeNumber : fed)
	{
		course->ApplyConditionChange(holeNumber, EConditionStat::Fairway, feedRestore);
		course->ApplyConditionChange(holeNumber, EConditionStat::Green, feedRestore);
		onGardenChanged.Broadcast(holeNumber);
	}
	for (FGardenState& state : states)
	{
		if (!course->IsHoleUnlocked(state.holeNumber))
		{
			continue;
		}
		const float chance = FMath::Lerp(weedChanceNeglected, weedChanceKept,
			course->GetCondition(state.holeNumber, EConditionStat::Rough));
		const int32 before = state.weedMask;
		for (int32 slot = 0; slot < weedSlots; ++slot)
		{
			if (FMath::FRand() < chance)
			{
				state.weedMask |= 1 << slot;
			}
		}
		if (state.weedMask != before)
		{
			onGardenChanged.Broadcast(state.holeNumber);
		}
	}
}

// ---------------------------------------------------------------- Save and load

void UGardenSystem::ResetToNewGame()
{
	compost = 0;
	fedHoles.Reset();
	for (FGardenState& state : states)
	{
		state.weedMask = GetStartingWeeds(state.holeNumber);
		state.isBedPlanted = false;
		onGardenChanged.Broadcast(state.holeNumber);
	}
}

void UGardenSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.gardenStates = states;
	save.compost = compost;
	save.fedHoles = fedHoles;
}

void UGardenSystem::ReadFromSave(const UGolfSaveGame& save)
{
	compost = save.compost;
	fedHoles = save.fedHoles;
	for (FGardenState& state : states)
	{
		const FGardenState* saved = save.gardenStates.FindByPredicate(
			[&state](const FGardenState& s) { return s.holeNumber == state.holeNumber; });
		state.weedMask = saved ? saved->weedMask : 0;
		state.isBedPlanted = saved && saved->isBedPlanted;
		onGardenChanged.Broadcast(state.holeNumber);
	}
}

// ---------------------------------------------------------------- Console

void UGardenSystem::DebugGrowAll()
{
	const UCourseManager* course = GetCourse();
	for (FGardenState& state : states)
	{
		if (course && course->IsHoleUnlocked(state.holeNumber))
		{
			state.weedMask = (1 << weedSlots) - 1;
			onGardenChanged.Broadcast(state.holeNumber);
		}
	}
}

void UGardenSystem::AddCompost(int32 amount)
{
	// More than fits can only come from an old save. It is kept, but nothing is added to it.
	compost = amount > 0 ? FMath::Max(compost, FMath::Min(compost + amount, GetCompostRoom())) : FMath::Max(0, compost + amount);
	onGardenChanged.Broadcast(0);
}

static UGardenSystem* GetGardenFor(UWorld* world)
{
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	return gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
}

static FAutoConsoleCommandWithWorld GolfGrowWeedsCmd(
	TEXT("golf.GrowWeeds"),
	TEXT("golf.GrowWeeds: fill every weed spot on unlocked holes."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* world)
	{
		if (UGardenSystem* garden = GetGardenFor(world)) { garden->DebugGrowAll(); }
	}));

static FAutoConsoleCommandWithWorldAndArgs GolfAddCompostCmd(
	TEXT("golf.AddCompost"),
	TEXT("golf.AddCompost <n>: add compost for testing."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		UGardenSystem* garden = GetGardenFor(world);
		if (garden && args.Num() > 0) { garden->AddCompost(FCString::Atoi(*args[0])); }
	}));

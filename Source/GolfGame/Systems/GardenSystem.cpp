// GardenSystem.cpp

#include "Systems/GardenSystem.h"
#include "Systems/CourseManager.h"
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
	++compost;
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

void UGardenSystem::StartNewDay()
{
	const UCourseManager* course = GetCourse();
	if (!course)
	{
		return;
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
}

void UGardenSystem::ReadFromSave(const UGolfSaveGame& save)
{
	compost = save.compost;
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
	compost = FMath::Max(0, compost + amount);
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

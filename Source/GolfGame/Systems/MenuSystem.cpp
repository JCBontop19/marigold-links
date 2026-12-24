// MenuSystem.cpp

#include "Systems/MenuSystem.h"
#include "Data/GolfSaveGame.h"

bool UMenuSystem::AddDish(const FString& name, int32 icon)
{
	FMenuDish dish;
	dish.name = name.TrimStartAndEnd().Left(maxNameLength);
	dish.icon = FMath::Clamp(icon, 0, iconCount - 1);
	if (dish.name.IsEmpty() || dishes.Num() >= maxDishes
		|| dishes.ContainsByPredicate([&dish](const FMenuDish& other) { return other.name.Equals(dish.name, ESearchCase::IgnoreCase); }))
	{
		return false;
	}
	dishes.Add(dish);
	return true;
}

void UMenuSystem::RemoveDish(int32 index)
{
	if (dishes.IsValidIndex(index))
	{
		dishes.RemoveAt(index);
	}
}

FString UMenuSystem::GetRandomDish() const
{
	return dishes.Num() > 0 ? dishes[FMath::RandHelper(dishes.Num())].name.ToLower() : FString();
}

int32 UMenuSystem::CountDishes(bool isDrink) const
{
	int32 count = 0;
	for (const FMenuDish& dish : dishes)
	{
		count += (dish.icon >= firstDrink) == isDrink ? 1 : 0;
	}
	return count;
}

void UMenuSystem::ResetToNewGame()
{
	dishes.Reset();
}

void UMenuSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.dishes = dishes;
}

void UMenuSystem::ReadFromSave(const UGolfSaveGame& save)
{
	dishes = save.dishes;
}

// ClubhouseSystem.cpp

#include "Systems/ClubhouseSystem.h"
#include "Systems/CourseManager.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"

namespace
{
	bool RectsOverlap(FIntPoint aPos, FIntPoint aSize, FIntPoint bPos, FIntPoint bSize)
	{
		return aPos.X < bPos.X + bSize.X
			&& aPos.X + aSize.X > bPos.X
			&& aPos.Y < bPos.Y + bSize.Y
			&& aPos.Y + aSize.Y > bPos.Y;
	}
}

void UClubhouseSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Super::Initialize(Collection);

	clubhouseTier = 0;
	builtRooms.Reset();
	placedItems.Reset();
	allRooms.Reset();

	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (registry)
	{
		for (URoomData* room : registry->rooms)
		{
			if (room)
			{
				allRooms.Add(room);
			}
		}
	}
}

URoomData* UClubhouseSystem::GetRoomData(FName roomID) const
{
	for (const TObjectPtr<URoomData>& room : allRooms)
	{
		if (room && room->roomID == roomID)
		{
			return room;
		}
	}
	return nullptr;
}

FText UClubhouseSystem::GetLockReason(FName roomID) const
{
	const URoomData* room = GetRoomData(roomID);
	const UCourseManager* course = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCourseManager>() : nullptr;
	return room && course ? course->GetRestoreReason(room->restoredNeeded) : FText::GetEmpty();
}

bool UClubhouseSystem::CanUnlock(FName roomID) const
{
	const URoomData* room = GetRoomData(roomID);
	// Tier gate only, matching Godot. BuildRoom checks "already built" separately.
	return room && clubhouseTier >= room->tierRequired && GetLockReason(roomID).IsEmpty();
}

bool UClubhouseSystem::BuildRoom(FName roomID)
{
	if (!CanUnlock(roomID) || builtRooms.Contains(roomID))
	{
		return false;
	}

	UGameInstance* gameInstance = GetGameInstance();
	UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const URoomData* room = GetRoomData(roomID);
	if (!course || !room || !course->TrySpendCash(room->buildCost))
	{
		return false;
	}

	builtRooms.Add(roomID);
	onRoomBuilt.Broadcast(roomID);
	return true;
}

bool UClubhouseSystem::UpgradeClubhouseTier(int32 cost)
{
	UGameInstance* gameInstance = GetGameInstance();
	UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	if (!course || !course->TrySpendCash(cost))
	{
		return false;
	}

	++clubhouseTier;
	return true;
}

FIntPoint UClubhouseSystem::GetFootprint(const UFurnitureItemData* item, int32 quarterTurns)
{
	if (!item)
	{
		return FIntPoint(1, 1);
	}
	const FIntPoint size(FMath::Max(1, item->footprintSize.X), FMath::Max(1, item->footprintSize.Y));
	return quarterTurns % 2 != 0 ? FIntPoint(size.Y, size.X) : size;
}

bool UClubhouseSystem::CanPlaceItem(const UFurnitureItemData* item, FName roomID, FIntPoint gridPosition, int32 quarterTurns) const
{
	if (!item || !builtRooms.Contains(roomID) || !item->roomTypes.Contains(roomID))
	{
		return false;
	}

	const FIntPoint size = GetFootprint(item, quarterTurns);
	const URoomData* room = GetRoomData(roomID);
	if (room && room->gridSize.X > 0 && room->gridSize.Y > 0
		&& (gridPosition.X < 0 || gridPosition.Y < 0 || gridPosition.X + size.X > room->gridSize.X || gridPosition.Y + size.Y > room->gridSize.Y))
	{
		return false;
	}

	for (const FPlacedItem& existing : placedItems)
	{
		if (existing.roomID == roomID && existing.itemData
			&& RectsOverlap(gridPosition, size, existing.gridPosition, GetFootprint(existing.itemData, existing.quarterTurns)))
		{
			return false;
		}
	}
	return true;
}

int32 UClubhouseSystem::GetComfort() const
{
	int32 total = 0;
	for (const FPlacedItem& placed : placedItems)
	{
		total += placed.itemData ? placed.itemData->comfort : 0;
	}
	return total;
}

int32 UClubhouseSystem::GetDailyIncome(int32 guests) const
{
	// An empty room earns half of the average, a comfortable one twice the average.
	const float comfort = FMath::Clamp(static_cast<float>(GetComfort()) / comfortForFullEffect, 0.0f, 1.0f);
	return FMath::RoundToInt(FMath::Max(0, guests) * builtRooms.Num() * spendPerGuest * FMath::Lerp(0.5f, 2.0f, comfort));
}

float UClubhouseSystem::GetSatisfactionBonus() const
{
	return maxSatisfactionBonus * FMath::Clamp(static_cast<float>(GetComfort()) / comfortForFullEffect, 0.0f, 1.0f);
}

bool UClubhouseSystem::PlaceItem(UFurnitureItemData* item, FName roomID, FIntPoint gridPosition, int32 quarterTurns, bool isFree)
{
	// Every check first. Only when it fits do we charge and add.
	if (!CanPlaceItem(item, roomID, gridPosition, quarterTurns))
	{
		return false;
	}

	if (!isFree)
	{
		UGameInstance* gameInstance = GetGameInstance();
		UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
		if (!course || !course->TrySpendCash(item->cost))
		{
			return false;
		}
	}

	FPlacedItem placed;
	placed.itemData = item;
	placed.roomID = roomID;
	placed.gridPosition = gridPosition;
	placed.quarterTurns = quarterTurns % 4;
	placedItems.Add(placed);
	onItemPlaced.Broadcast(placed);
	return true;
}

bool UClubhouseSystem::RemoveItem(FName roomID, FIntPoint gridPosition)
{
	for (int32 i = 0; i < placedItems.Num(); ++i)
	{
		const FPlacedItem& existing = placedItems[i];
		if (existing.roomID != roomID || !existing.itemData)
		{
			continue;
		}
		// A cell belongs to an item if it falls inside that item's footprint.
		if (RectsOverlap(gridPosition, FIntPoint(1, 1), existing.gridPosition, GetFootprint(existing.itemData, existing.quarterTurns)))
		{
			const FPlacedItem removed = existing;
			placedItems.RemoveAt(i);
			onItemRemoved.Broadcast(removed);
			return true;
		}
	}
	return false;
}

TArray<FPlacedItem> UClubhouseSystem::GetItemsInRoom(FName roomID) const
{
	TArray<FPlacedItem> result;
	for (const FPlacedItem& placed : placedItems)
	{
		if (placed.roomID == roomID)
		{
			result.Add(placed);
		}
	}
	return result;
}

// ---------------------------------------------------------------- Save and load

void UClubhouseSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.clubhouseTier = clubhouseTier;
	save.builtRooms = builtRooms.Array();

	save.placedItems.Reset();
	for (const FPlacedItem& placed : placedItems)
	{
		if (!placed.itemData)
		{
			continue;
		}
		FSavedPlacedItem saved;
		saved.itemData = TSoftObjectPtr<UFurnitureItemData>(placed.itemData.Get());
		saved.roomID = placed.roomID;
		saved.gridPosition = placed.gridPosition;
		saved.quarterTurns = placed.quarterTurns;
		save.placedItems.Add(saved);
	}
}

void UClubhouseSystem::ReadFromSave(const UGolfSaveGame& save)
{
	clubhouseTier = save.clubhouseTier;
	builtRooms = TSet<FName>(save.builtRooms);

	placedItems.Reset();
	for (const FSavedPlacedItem& saved : save.placedItems)
	{
		UFurnitureItemData* data = saved.itemData.LoadSynchronous();
		if (!data)
		{
			continue;
		}
		FPlacedItem placed;
		placed.itemData = data;
		placed.roomID = saved.roomID;
		placed.gridPosition = saved.gridPosition;
		placed.quarterTurns = saved.quarterTurns;
		placedItems.Add(placed);
	}
}

void UClubhouseSystem::ResetToNewGame()
{
	clubhouseTier = 0;
	builtRooms.Reset();
	placedItems.Reset();
}

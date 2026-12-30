// MachineSystem.cpp

#include "Systems/MachineSystem.h"
#include "Systems/CourseManager.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	struct FPaint
	{
		const TCHAR* name;
		const TCHAR* hex;
	};

	const FPaint paints[UMachineSystem::paintCount] =
	{
		{ TEXT("Original"), TEXT("") },
		{ TEXT("Marigold"), TEXT("F59A22") },
		{ TEXT("Brick red"), TEXT("C4532A") },
		{ TEXT("Fairway green"), TEXT("4F8A34") },
		{ TEXT("Teal"), TEXT("2F7F7A") },
		{ TEXT("Sky blue"), TEXT("4E9BC4") },
		{ TEXT("Plum"), TEXT("7A4A7E") },
		{ TEXT("Cream"), TEXT("F7EBD0") },
		{ TEXT("Charcoal"), TEXT("3A3A3E") },
	};

	// In EGolfMachine order: the body material, and the color it has when nobody paints it.
	const FPaint bodies[UMachineSystem::machineCount] =
	{
		{ TEXT("Shutter"), TEXT("2F7F7A") },
		{ TEXT("Terracotta"), TEXT("C4532A") },
		{ TEXT("Marigold"), TEXT("F59A22") },
		{ TEXT("Leaf"), TEXT("4F8A34") },
		{ TEXT("MarigoldB"), TEXT("FFC64A") },
		{ TEXT("Shutter"), TEXT("2F7F7A") },
		{ TEXT("SnackPaint"), TEXT("D8402C") },
		{ TEXT("RangePaint"), TEXT("E0952E") },
	};
}

void UMachineSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	states.SetNum(machineCount);
	buildingPaint.SetNumZeroed(buildingCount);
	fuelUsed.SetNumZeroed(machineCount);
}

FMachineState* UMachineSystem::Find(EGolfMachine machine)
{
	const int32 index = static_cast<int32>(machine);
	return states.IsValidIndex(index) ? &states[index] : nullptr;
}

FMachineState UMachineSystem::GetState(EGolfMachine machine) const
{
	const int32 index = static_cast<int32>(machine);
	return states.IsValidIndex(index) ? states[index] : FMachineState();
}

bool UMachineSystem::IsOwned(EGolfMachine machine) const
{
	if (machine == EGolfMachine::GolfCart)
	{
		return ownsGolfCart;
	}
	if (machine == EGolfMachine::WorkCart)
	{
		return ownsWorkCart;
	}
	if (machine == EGolfMachine::SnackCart)
	{
		return ownsSnackCart;
	}
	if (machine == EGolfMachine::RangeCart)
	{
		return ownsRangeCart;
	}
	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	return IsMower(machine) && course && static_cast<int32>(machine) <= course->GetOwnedEquipmentTier();
}

bool UMachineSystem::AddCart(EGolfMachine cart)
{
	if (!IsCart(cart) || IsOwned(cart))
	{
		return false;
	}
	(cart == EGolfMachine::GolfCart ? ownsGolfCart : cart == EGolfMachine::WorkCart ? ownsWorkCart : cart == EGolfMachine::SnackCart ? ownsSnackCart : ownsRangeCart) = true;
	onMachineChanged.Broadcast(cart);
	return true;
}

void UMachineSystem::ParkAt(EGolfMachine machine, const FVector& location, float yaw)
{
	if (FMachineState* state = Find(machine))
	{
		state->isParkedOut = true;
		state->location = location;
		state->yaw = yaw;
		onMachineChanged.Broadcast(machine);
	}
}

void UMachineSystem::PutInBarn(EGolfMachine machine)
{
	if (FMachineState* state = Find(machine))
	{
		state->isParkedOut = false;
		onMachineChanged.Broadcast(machine);
	}
}

void UMachineSystem::PutAllInBarn()
{
	for (int32 i = 0; i < machineCount; ++i)
	{
		PutInBarn(static_cast<EGolfMachine>(i));
	}
}

FText UMachineSystem::GetName(EGolfMachine machine)
{
	switch (machine)
	{
	case EGolfMachine::PushMower:   return NSLOCTEXT("Machines", "Push", "push mower");
	case EGolfMachine::WalkBehind:  return NSLOCTEXT("Machines", "Walk", "walk-behind mower");
	case EGolfMachine::RidingMower: return NSLOCTEXT("Machines", "Riding", "riding mower");
	case EGolfMachine::ProMower:    return NSLOCTEXT("Machines", "Pro", "pro mower");
	case EGolfMachine::GolfCart:    return NSLOCTEXT("Machines", "Cart", "golf cart");
	case EGolfMachine::WorkCart:    return NSLOCTEXT("Machines", "Work", "work cart");
	case EGolfMachine::SnackCart:   return NSLOCTEXT("Machines", "Snack", "snack cart");
	case EGolfMachine::RangeCart:   return NSLOCTEXT("Machines", "Range", "range cart");
	default:                        return FText::GetEmpty();
	}
}

// ---------------------------------------------------------------- Paint

FText UMachineSystem::GetPaintName(int32 paint)
{
	return FText::FromString(paints[FMath::Clamp(paint, 0, paintCount - 1)].name);
}

const TCHAR* UMachineSystem::GetBodyMaterial(EGolfMachine machine)
{
	return bodies[FMath::Clamp(static_cast<int32>(machine), 0, machineCount - 1)].name;
}

FLinearColor UMachineSystem::GetPaintColor(EGolfMachine machine, int32 paint)
{
	const TCHAR* hex = paint > 0 && paint < paintCount ? paints[paint].hex : bodies[FMath::Clamp(static_cast<int32>(machine), 0, machineCount - 1)].hex;
	return FLinearColor::FromSRGBColor(FColor::FromHex(hex));
}

void UMachineSystem::SetPaint(EGolfMachine machine, int32 paint)
{
	if (FMachineState* state = Find(machine))
	{
		state->paint = FMath::Clamp(paint, 0, paintCount - 1);
		onMachineChanged.Broadcast(machine);
	}
}

FText UMachineSystem::GetPatternName(int32 pattern)
{
	switch (pattern)
	{
	case 1:  return NSLOCTEXT("Machines", "Stripe", "Stripe");
	case 2:  return NSLOCTEXT("Machines", "TwoTone", "Two-tone");
	case 3:  return NSLOCTEXT("Machines", "Checks", "Checks");
	default: return NSLOCTEXT("Machines", "Plain", "Plain");
	}
}

void UMachineSystem::SetPattern(EGolfMachine machine, int32 pattern)
{
	if (FMachineState* state = Find(machine))
	{
		state->pattern = FMath::Clamp(pattern, 0, patternCount - 1);
		onMachineChanged.Broadcast(machine);
	}
}

FText UMachineSystem::GetBuildingName(EGolfBuilding building)
{
	return building == EGolfBuilding::Barn ? NSLOCTEXT("Machines", "Barn", "The barn") : NSLOCTEXT("Machines", "Clubhouse", "The clubhouse");
}

FLinearColor UMachineSystem::GetBuildingColor(EGolfBuilding building, int32 paint)
{
	const TCHAR* hex = paint > 0 && paint < paintCount ? paints[paint].hex : building == EGolfBuilding::Barn ? TEXT("C4532A") : TEXT("F0E2C4");
	return FLinearColor::FromSRGBColor(FColor::FromHex(hex));
}

int32 UMachineSystem::GetBuildingPaint(EGolfBuilding building) const
{
	const int32 index = static_cast<int32>(building);
	return buildingPaint.IsValidIndex(index) ? buildingPaint[index] : 0;
}

void UMachineSystem::SetBuildingPaint(EGolfBuilding building, int32 paint)
{
	const int32 index = static_cast<int32>(building);
	if (buildingPaint.IsValidIndex(index))
	{
		buildingPaint[index] = FMath::Clamp(paint, 0, paintCount - 1);
		onBuildingPainted.Broadcast(building);
	}
}

// ---------------------------------------------------------------- Save and load
// The save subsystem fires onGameLoaded when every system is ready, so nothing is broadcast here.

bool UMachineSystem::AddUpgrade(FName upgrade)
{
	if (upgrade.IsNone() || upgrades.Contains(upgrade))
	{
		return false;
	}
	upgrades.Add(upgrade);
	if (upgrade == TEXT("Barn2") || upgrade == TEXT("Barn3"))
	{
		onBarnGrown.Broadcast(GetBarnLevel());
	}
	return true;
}

float UMachineSystem::GetFuel(EGolfMachine machine) const
{
	const int32 index = static_cast<int32>(machine);
	return NeedsFuel(machine) && fuelUsed.IsValidIndex(index) ? 1.0f - fuelUsed[index] : 1.0f;
}

void UMachineSystem::UseFuel(EGolfMachine machine, float seconds)
{
	const int32 index = static_cast<int32>(machine);
	if (IsCart(machine) && GetBarnLevel() >= 3)
	{
		return;   // the big barn has a charger for the carts
	}
	if (NeedsFuel(machine) && fuelUsed.IsValidIndex(index))
	{
		fuelUsed[index] = FMath::Min(1.0f, fuelUsed[index] + seconds / (tankSeconds * (HasUpgrade(TEXT("BigTank")) ? 2.0f : 1.0f) * (GetBarnLevel() >= 2 ? 1.25f : 1.0f)));
	}
}

int32 UMachineSystem::GetFuelCost() const
{
	float used = 0.0f;
	for (const float each : fuelUsed)
	{
		used += each;
	}
	return used > 0.02f ? FMath::Max(1, FMath::RoundToInt(used * tankPrice)) : 0;
}

bool UMachineSystem::FillTanks()
{
	UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	const int32 cost = GetFuelCost();
	if (cost <= 0 || !course || !course->TrySpendCash(cost))
	{
		return false;
	}
	fuelUsed.Init(0.0f, machineCount);
	return true;
}

void UMachineSystem::ResetToNewGame()
{
	states.Reset();
	states.SetNum(machineCount);
	buildingPaint.Init(0, buildingCount);
	bootsLevel = 0;
	fuelUsed.Init(0.0f, machineCount);
	upgrades.Reset();
	ownsGolfCart = false;
	ownsWorkCart = false;
	ownsSnackCart = false;
	ownsRangeCart = false;
}

void UMachineSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.machines = states;
	save.buildingPaint = buildingPaint;
	save.ownsGolfCart = ownsGolfCart;
	save.bootsLevel = bootsLevel;
	save.fuelUsed = fuelUsed;
	save.upgrades = upgrades;
	save.progressVersion = 1;
	save.ownsWorkCart = ownsWorkCart;
	save.ownsSnackCart = ownsSnackCart;
	save.ownsRangeCart = ownsRangeCart;
}

void UMachineSystem::ReadFromSave(const UGolfSaveGame& save)
{
	states = save.machines;
	states.SetNum(machineCount);
	buildingPaint = save.buildingPaint;
	buildingPaint.SetNumZeroed(buildingCount);
	ownsGolfCart = save.ownsGolfCart;
	bootsLevel = save.bootsLevel;
	fuelUsed = save.fuelUsed;
	fuelUsed.SetNumZeroed(machineCount);
	upgrades = save.upgrades;
	if (save.progressVersion < 1)
	{
		// Everything already bought keeps a roof over it.
		if (save.ownedEquipmentTier >= 2 || ownsGolfCart || save.ownsWorkCart)
		{
			upgrades.AddUnique(TEXT("Barn2"));
		}
		if (save.ownedEquipmentTier >= 3)
		{
			upgrades.AddUnique(TEXT("Barn3"));
		}
	}
	for (const FHoleState& hole : save.holeStates)
	{
		// Restored before landmarks had to be rebuilt: it is already standing.
		const FCourseLandmark* landmark = hole.isRestored ? UCourseManager::GetLandmark(hole.holeNumber) : nullptr;
		if (landmark)
		{
			upgrades.AddUnique(landmark->upgrade);
		}
	}
	ownsWorkCart = save.ownsWorkCart;
	ownsSnackCart = save.ownsSnackCart;
	ownsRangeCart = save.ownsRangeCart;
}

static FAutoConsoleCommandWithWorld GolfCartsCmd(
	TEXT("golf.Carts"),
	TEXT("golf.Carts: own the golf cart and the work cart, for testing (free)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* world)
	{
		UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
		if (UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr)
		{
			machines->AddUpgrade(TEXT("Barn2"));
			machines->AddCart(EGolfMachine::GolfCart);
			machines->AddCart(EGolfMachine::WorkCart);
			machines->AddCart(EGolfMachine::SnackCart);
			machines->AddCart(EGolfMachine::RangeCart);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GolfUpgradeCmd(
	TEXT("golf.Upgrade"),
	TEXT("golf.Upgrade <names>: own these upgrades for testing (free), for example ChippingGreen."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		UMachineSystem* machines = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr;
		for (const FString& name : args)
		{
			if (machines)
			{
				machines->AddUpgrade(FName(*name));
			}
		}
	}));

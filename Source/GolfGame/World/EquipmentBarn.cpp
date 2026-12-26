// EquipmentBarn.cpp

#include "World/EquipmentBarn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AEquipmentBarn::AEquipmentBarn()
{
	PrimaryActorTick.bCanEverTick = false;
	building = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Building"));
	SetRootComponent(building);
	building->SetMobility(EComponentMobility::Movable);   // it grows
	building->SetCollisionProfileName(TEXT("BlockAll"));
}

FTransform AEquipmentBarn::GetSpot(EGolfMachine machine) const
{
	// Bays of about 5 m, with the open doors parked against the posts between them, so everything drives
	// straight out. Cart bodies sit 33 cm to the right of their driver, hence the shift.
	if (machine == EGolfMachine::RangeCart)
	{
		// It lives beside the driving range.
		for (TActorIterator<AActor> it(GetWorld()); it; ++it)
		{
			if (it->ActorHasTag(TEXT("Spot.RangeCart")))
			{
				return it->GetActorTransform();
			}
		}
	}
	const bool isFull = level >= 3;
	FVector spot(0.0, 140.0, 0.0);
	switch (machine)
	{
	case EGolfMachine::PushMower:   spot.X = -640.0; spot.Y = 100.0; break;
	case EGolfMachine::WalkBehind:  spot.X = -520.0; spot.Y = 100.0; break;
	case EGolfMachine::GolfCart:    spot.X = -385.0 + 33.0; break;
	case EGolfMachine::ProMower:    spot.X = 0.0; break;
	case EGolfMachine::RidingMower: spot.X = isFull ? 433.0 : -58.0; break;
	case EGolfMachine::WorkCart:    spot.X = (isFull ? 635.0 : 140.0) + 33.0; break;
	case EGolfMachine::SnackCart:   spot.X = 985.0 + 33.0; break;   // outside, beside the barn
	default: break;
	}
	return FTransform(FRotator(0.0f, 90.0f, 0.0f), spot) * GetActorTransform();
}

void AEquipmentBarn::SetLevel(int32 inLevel)
{
	level = FMath::Clamp(inLevel, 1, 3);
	if (UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Barn/SM_Barn%d.SM_Barn%d"), level, level), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		building->EmptyOverrideMaterials();
		building->SetStaticMesh(mesh);
	}
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		for (int32 size = 2; size <= 3; ++size)
		{
			const bool comes = it->ActorHasTag(*FString::Printf(TEXT("Barn.From%d"), size));
			if (comes || it->ActorHasTag(*FString::Printf(TEXT("Barn.Until%d"), size)))
			{
				const bool isShown = comes == (level >= size);
				it->SetActorHiddenInGame(!isShown);
				it->SetActorEnableCollision(isShown);
			}
		}
	}
}

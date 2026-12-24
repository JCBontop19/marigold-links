// EquipmentBarn.cpp

#include "World/EquipmentBarn.h"
#include "Components/StaticMeshComponent.h"

AEquipmentBarn::AEquipmentBarn()
{
	PrimaryActorTick.bCanEverTick = false;
	building = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Building"));
	SetRootComponent(building);
	building->SetMobility(EComponentMobility::Static);
	building->SetCollisionProfileName(TEXT("BlockAll"));
}

FTransform AEquipmentBarn::GetSpot(EGolfMachine machine) const
{
	// Three bays, with the open doors parked against the posts between them, so everything drives straight out.
	// Cart bodies sit 33 cm to the right of their driver, hence the shift.
	FVector spot(0.0, 140.0, 0.0);
	switch (machine)
	{
	case EGolfMachine::PushMower:   spot.X = -640.0; spot.Y = 100.0; break;
	case EGolfMachine::WalkBehind:  spot.X = -520.0; spot.Y = 100.0; break;
	case EGolfMachine::GolfCart:    spot.X = -385.0 + 33.0; break;
	case EGolfMachine::ProMower:    spot.X = 0.0; break;
	case EGolfMachine::RidingMower: spot.X = 433.0; break;
	case EGolfMachine::WorkCart:    spot.X = 635.0 + 33.0; break;
	default: break;
	}
	return FTransform(FRotator(0.0f, 90.0f, 0.0f), spot) * GetActorTransform();
}

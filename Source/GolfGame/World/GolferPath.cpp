// GolferPath.cpp

#include "World/GolferPath.h"
#include "World/GuestCrowdSubsystem.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"

AGolferPath::AGolferPath()
{
	PrimaryActorTick.bCanEverTick = false;
	spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(spline);
}

void AGolferPath::SetRoute(const TArray<FVector>& worldPoints)
{
	if (worldPoints.Num() < 2)
	{
		return;
	}
	Modify();
	spline->Modify();
	SetActorLocation(worldPoints[0]);
	spline->SetSplinePoints(worldPoints, ESplineCoordinateSpace::World, true);
}

void AGolferPath::BeginPlay()
{
	Super::BeginPlay();
	if (UGuestCrowdSubsystem* crowd = GetWorld()->GetSubsystem<UGuestCrowdSubsystem>())
	{
		crowd->RegisterPath(this);
	}
}

void AGolferPath::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (UGuestCrowdSubsystem* crowd = GetWorld()->GetSubsystem<UGuestCrowdSubsystem>())
	{
		crowd->UnregisterPath(this);
	}
	Super::EndPlay(endPlayReason);
}

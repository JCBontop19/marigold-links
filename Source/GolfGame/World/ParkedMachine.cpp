// ParkedMachine.cpp

#include "World/ParkedMachine.h"
#include "World/RideSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AParkedMachine::AParkedMachine()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(root);

	box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	box->SetupAttachment(root);
	box->SetCanEverAffectNavigation(false);
	box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	box->SetCollisionResponseToAllChannels(ECR_Ignore);
	box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AParkedMachine::Setup(EGolfMachine inMachine, int32 paint, int32 pattern)
{
	machine = inMachine;
	MachineModel::Build(*this, *GetRootComponent(), machine, false, parts);
	SetPaint(paint, pattern);

	FVector center;
	FVector extent;
	MachineModel::GetBounds(machine, center, extent);
	box->SetRelativeLocation(center);
	box->SetBoxExtent(extent);
	if (UMachineSystem::IsRideOn(machine))
	{
		box->SetCollisionObjectType(ECC_WorldDynamic);
		box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

void AParkedMachine::SetPaint(int32 paint, int32 pattern)
{
	MachineModel::Paint(parts, machine, paint, pattern);
}

void AParkedMachine::ShowLoad(bool hasLoad)
{
	for (const FMachinePart& part : parts)
	{
		if (part.kind == EMachinePart::Load && part.mesh.IsValid())
		{
			part.mesh->SetVisibility(hasLoad);
		}
	}
}

bool AParkedMachine::CanInteract_Implementation(APawn* interactor) const
{
	return machine != EGolfMachine::None;
}

FText AParkedMachine::GetInteractPrompt_Implementation(APawn* interactor) const
{
	const FText machineName = UMachineSystem::GetName(machine);
	return UMachineSystem::IsCart(machine) ? FText::Format(NSLOCTEXT("Machines", "Drive", "Press E to drive the {0}"), machineName)
		: UMachineSystem::IsRideOn(machine) ? FText::Format(NSLOCTEXT("Machines", "Climb", "Press E to climb on the {0}"), machineName)
		: FText::Format(NSLOCTEXT("Machines", "Take", "Press E to take the {0}"), machineName);
}

void AParkedMachine::Interact_Implementation(APawn* interactor)
{
	if (URideSubsystem* ride = GetWorld() ? GetWorld()->GetSubsystem<URideSubsystem>() : nullptr)
	{
		ride->Take(machine, interactor);   // this removes the actor
	}
}

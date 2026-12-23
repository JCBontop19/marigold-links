// FurniturePiece.cpp

#include "World/FurniturePiece.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "Data/GolfData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AFurniturePiece::AFurniturePiece()
{
	PrimaryActorTick.bCanEverTick = false;
	body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(body);
	body->SetMobility(EComponentMobility::Movable);
	body->SetCollisionProfileName(TEXT("BlockAll"));
}

void AFurniturePiece::Setup(const FPlacedItem& inPlaced)
{
	placed = inPlaced;
	body->SetStaticMesh(placed.itemData ? placed.itemData->mesh : nullptr);
}

bool AFurniturePiece::CanInteract_Implementation(APawn* interactor) const
{
	const UClubhouseDecorSubsystem* decor = GetWorld() ? GetWorld()->GetSubsystem<UClubhouseDecorSubsystem>() : nullptr;
	return decor && decor->IsArranging();
}

FText AFurniturePiece::GetInteractPrompt_Implementation(APawn* interactor) const
{
	if (!placed.itemData || !CanInteract_Implementation(interactor))
	{
		return FText::GetEmpty();
	}
	return FText::Format(NSLOCTEXT("Furniture", "PickUp", "Press E to pick up the {0}"), FText::FromString(placed.itemData->displayName.ToString().ToLower()));
}

void AFurniturePiece::Interact_Implementation(APawn* interactor)
{
	UClubhouseDecorSubsystem* decor = GetWorld() ? GetWorld()->GetSubsystem<UClubhouseDecorSubsystem>() : nullptr;
	if (decor && decor->IsArranging())
	{
		decor->PickUp(placed);   // this removes the actor
	}
}

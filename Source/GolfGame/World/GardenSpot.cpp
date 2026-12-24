// GardenSpot.cpp

#include "World/GardenSpot.h"
#include "Systems/GardenSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/CourseManager.h"
#include "World/RideSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AGardenSpot::AGardenSpot()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(root);

	baseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	baseMesh->SetupAttachment(root);
	baseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	flowersMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlowersMesh"));
	flowersMesh->SetupAttachment(root);
	flowersMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	interactBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	interactBox->SetupAttachment(root);
	interactBox->SetBoxExtent(FVector(45.0f, 45.0f, 40.0f));
	interactBox->SetRelativeLocation(FVector(0.0f, 0.0f, 35.0f));
	interactBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	interactBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	interactBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

UGardenSystem* AGardenSpot::GetGarden() const
{
	const UGameInstance* gameInstance = GetGameInstance();
	return gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
}

void AGardenSpot::BeginPlay()
{
	Super::BeginPlay();
	if (UGardenSystem* garden = GetGarden())
	{
		garden->onGardenChanged.AddDynamic(this, &AGardenSpot::HandleGardenChanged);
	}
	Refresh();
}

void AGardenSpot::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (UGardenSystem* garden = GetGarden())
	{
		garden->onGardenChanged.RemoveDynamic(this, &AGardenSpot::HandleGardenChanged);
	}
	Super::EndPlay(endPlayReason);
}

void AGardenSpot::HandleGardenChanged(int32 changedHole)
{
	if (changedHole == holeNumber)
	{
		Refresh();
	}
}

void AGardenSpot::Refresh()
{
	const UGardenSystem* garden = GetGarden();
	if (isFlowerBed)
	{
		flowersMesh->SetVisibility(garden && garden->IsBedPlanted(holeNumber));
		return;
	}
	const bool hasWeed = garden && garden->HasWeed(holeNumber, slot);
	baseMesh->SetVisibility(hasWeed);
	flowersMesh->SetVisibility(false);
	interactBox->SetCollisionEnabled(hasWeed ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

bool AGardenSpot::CanInteract_Implementation(APawn* interactor) const
{
	const UGardenSystem* garden = GetGarden();
	if (!garden)
	{
		return false;
	}
	if (!isFlowerBed)
	{
		return garden->HasWeed(holeNumber, slot);
	}
	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	if (garden->IsBedPlanted(holeNumber))
	{
		return !garden->IsFed(holeNumber) && garden->GetCompost() >= UGardenSystem::feedCost;
	}
	return course && course->IsHoleUnlocked(holeNumber)
		&& garden->GetCompost() >= UGardenSystem::bedCost;
}

FText AGardenSpot::GetInteractPrompt_Implementation(APawn* interactor) const
{
	const UGardenSystem* garden = GetGarden();
	if (!garden)
	{
		return FText::GetEmpty();
	}
	if (!isFlowerBed)
	{
		const URideSubsystem* ride = GetWorld() ? GetWorld()->GetSubsystem<URideSubsystem>() : nullptr;
		return ride && ride->IsWorkCartNear(GetActorLocation())
			? NSLOCTEXT("Garden", "PullCart", "Press E to pull the weed (work cart: 2 compost)")
			: NSLOCTEXT("Garden", "Pull", "Press E to pull the weed");
	}
	if (garden->IsBedPlanted(holeNumber))
	{
		return garden->IsFed(holeNumber) ? FText::Format(NSLOCTEXT("Garden", "Fed", "Hole {0} is fed. It will look better in the morning"), holeNumber)
			: garden->GetCompost() >= UGardenSystem::feedCost ? FText::Format(NSLOCTEXT("Garden", "Feed", "Press E to feed hole {0} ({1} compost)"), holeNumber, UGardenSystem::feedCost)
			: FText::Format(NSLOCTEXT("Garden", "FeedShort", "Feeding hole {0} takes {1} compost (you have {2})"), holeNumber, UGardenSystem::feedCost, garden->GetCompost());
	}
	if (garden->GetCompost() < UGardenSystem::bedCost)
	{
		return FText::Format(NSLOCTEXT("Garden", "NeedCompost", "Marigolds need {0} compost (you have {1})"),
			UGardenSystem::bedCost, garden->GetCompost());
	}
	return CanInteract_Implementation(interactor)
		? FText::Format(NSLOCTEXT("Garden", "Plant", "Press E to plant marigolds ({0} compost)"), UGardenSystem::bedCost)
		: NSLOCTEXT("Garden", "Locked", "Unlock this hole first");
}

void AGardenSpot::Interact_Implementation(APawn* interactor)
{
	if (UGardenSystem* garden = GetGarden())
	{
		if (isFlowerBed)
		{
			if (garden->IsBedPlanted(holeNumber) ? garden->FeedHole(holeNumber) : garden->PlantBed(holeNumber))
			{
				UGolfAudioSubsystem::Play(this, TEXT("plant_flowers"));
				URideSubsystem::ShowTool(this, TEXT("Grab"));
			}
		}
		else
		{
			const URideSubsystem* ride = GetWorld() ? GetWorld()->GetSubsystem<URideSubsystem>() : nullptr;
			if (garden->PullWeed(holeNumber, slot))
			{
				URideSubsystem::ShowTool(this, TEXT("Grab"));
				if (ride && ride->IsWorkCartNear(GetActorLocation()))
				{
					garden->AddCompost(1);
				}
			}
		}
	}
}

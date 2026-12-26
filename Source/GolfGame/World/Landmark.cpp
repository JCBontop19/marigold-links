// Landmark.cpp

#include "World/Landmark.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"

ALandmark::ALandmark()
{
	PrimaryActorTick.bCanEverTick = true;
	ruin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ruin"));
	SetRootComponent(ruin);
	ruin->SetCollisionProfileName(TEXT("BlockAll"));
}

bool ALandmark::CanInteract_Implementation(APawn* interactor) const
{
	const UCourseManager* course = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCourseManager>() : nullptr;
	const FCourseLandmark* landmark = UCourseManager::GetLandmark(holeNumber);
	return course && landmark && !course->IsLandmarkReady(holeNumber)
		&& course->GetHoleCondition(holeNumber) >= landmark->offeredAt && course->GetPlayerCash() >= landmark->price;
}

FText ALandmark::GetInteractPrompt_Implementation(APawn* interactor) const
{
	const UCourseManager* course = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCourseManager>() : nullptr;
	const FCourseLandmark* landmark = UCourseManager::GetLandmark(holeNumber);
	if (!course || !landmark || course->IsLandmarkReady(holeNumber))
	{
		return FText::GetEmpty();
	}
	if (course->GetHoleCondition(holeNumber) < landmark->offeredAt)
	{
		return FText::Format(NSLOCTEXT("Landmark", "TooSoon", "Get hole {0} to {1}% first, then the {2} can be rebuilt"),
			holeNumber, FMath::RoundToInt32(landmark->offeredAt * 100.0f), FText::FromString(landmark->name));
	}
	return FText::Format(course->GetPlayerCash() >= landmark->price
		? NSLOCTEXT("Landmark", "Rebuild", "Press E to rebuild the {0} (${1})") : NSLOCTEXT("Landmark", "NoCash", "Rebuilding the {0} costs ${1}"),
		FText::FromString(landmark->name), landmark->price);
}

void ALandmark::Interact_Implementation(APawn* interactor)
{
	UCourseManager* course = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCourseManager>() : nullptr;
	if (!course || !CanInteract_Implementation(interactor) || !course->RebuildLandmark(holeNumber))
	{
		return;
	}
	UGolfAudioSubsystem::Play(this, TEXT("place_furniture"), 0.8f);
	const FName tag(*FString::Printf(TEXT("Upgrade.%s"), *UCourseManager::GetLandmark(holeNumber)->upgrade.ToString()));
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		if (it->ActorHasTag(tag))
		{
			rising = *it;
			risenPlace = it->GetActorLocation();
			riseTime = 0.0f;
			it->SetActorHiddenInGame(false);
		}
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void ALandmark::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	AActor* building = rising.Get();
	if (riseTime < 0.0f || !building)
	{
		return;
	}
	riseTime += deltaTime;
	const float t = FMath::Clamp(riseTime / 1.4f, 0.0f, 1.0f);
	if (UStaticMeshComponent* mesh = building->FindComponentByClass<UStaticMeshComponent>())
	{
		mesh->SetMobility(EComponentMobility::Movable);
	}
	building->SetActorLocation(risenPlace - FVector(0.0, 0.0, 420.0 * FMath::Square(1.0f - t)));
	if (t >= 1.0f)
	{
		riseTime = -1.0f;
		building->SetActorEnableCollision(true);
		UGolfAudioSubsystem::Play(this, TEXT("goal_done"));
	}
}

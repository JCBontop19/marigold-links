// CourseDetails.cpp

#include "World/CourseDetails.h"
#include "World/WeatherSubsystem.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/StaffSystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

bool UCourseDetailsSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UCourseDetailsSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	TMap<int32, AActor*> numbered;
	for (TActorIterator<AActor> it(&inWorld); it; ++it)
	{
		if (it->ActorHasTag(TEXT("HandMin")) || it->ActorHasTag(TEXT("HandHour")))
		{
			hands.Add({ *it, it->GetActorQuat(), it->ActorHasTag(TEXT("HandHour")) });
		}
		else if (it->ActorHasTag(TEXT("Spray")))
		{
			sprays.Add({ *it, static_cast<float>(it->GetActorRotation().Yaw) });
			it->SetActorHiddenInGame(true);
		}
		else if (it->ActorHasTag(TEXT("CarParked")))
		{
			for (const FName& tag : it->Tags)
			{
				const FString number = tag.ToString().RightChop(3);
				if (tag.ToString().StartsWith(TEXT("Car")) && number.IsNumeric())
				{
					numbered.Add(FCString::Atoi(*number), *it);
				}
			}
			it->SetActorHiddenInGame(true);
			it->SetActorEnableCollision(false);
		}
	}
	numbered.KeySort([](int32 a, int32 b) { return a < b; });
	for (const TPair<int32, AActor*>& car : numbered)
	{
		cars.Add(car.Value);
	}
}

int32 UCourseDetailsSubsystem::GetCarCount(float minutes, int32 staff, int32 guests)
{
	// Staff come before opening. Guests arrive over two hours and are gone soon after closing.
	const float here = FMath::Min(FMath::GetMappedRangeValueClamped(FVector2f(400.0f, 540.0f), FVector2f(0.0f, 1.0f), minutes),
		FMath::GetMappedRangeValueClamped(FVector2f(1050.0f, 1160.0f), FVector2f(1.0f, 0.1f), minutes));
	const int32 workers = minutes >= 330.0f ? staff : 0;
	return 1 + workers + FMath::RoundToInt(here * (2.0f + guests * 0.4f));   // the first one is the player's own
}

void UCourseDetailsSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	if (!dayCycle)
	{
		return;
	}
	const float minutes = dayCycle->GetCurrentTimeMinutes();
	const APawn* player = world->GetFirstPlayerController() ? world->GetFirstPlayerController()->GetPawn() : nullptr;

	// Hands turn clockwise, seen from the front of their own face.
	if (FMath::FloorToInt(minutes) != lastMinute)
	{
		lastMinute = FMath::FloorToInt(minutes);
		for (const FHand& hand : hands)
		{
			if (AActor* actor = hand.actor.Get())
			{
				const float angle = hand.isHour ? minutes * 0.5f : minutes * 6.0f;
				actor->SetActorRotation(hand.start * FRotator(FMath::Fmod(angle, 360.0f), 0.0f, 0.0f).Quaternion());
			}
		}
	}

	const UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>();
	const bool shouldSpray = machines && machines->HasUpgrade(TEXT("Sprinklers")) && minutes < sprinklersUntil
		&& UWeatherSubsystem::GetWeather(dayCycle->GetCurrentDay()) != EWeather::Rain;
	if (shouldSpray || isSpraying)
	{
		const float time = static_cast<float>(world->GetTimeSeconds());
		for (int32 i = 0; i < sprays.Num(); ++i)
		{
			AActor* actor = sprays[i].actor.Get();
			if (!actor)
			{
				continue;
			}
			if (shouldSpray != isSpraying)
			{
				actor->SetActorHiddenInGame(!shouldSpray);
			}
			if (shouldSpray && player && FVector::DistSquared2D(player->GetActorLocation(), actor->GetActorLocation()) < FMath::Square(14000.0))
			{
				actor->SetActorRotation(FRotator(0.0f, sprays[i].yaw + 75.0f * FMath::Sin(time * 0.35f + i), 0.0f));
			}
		}
		isSpraying = shouldSpray;
	}

	// Cars come and go one at a time, and never right in front of the player.
	carTimer -= deltaTime;
	if (carTimer > 0.0f || cars.Num() == 0)
	{
		return;
	}
	carTimer = 0.5f;
	const UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	const UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>();
	const UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>();
	if (!staff || !guests || !course)
	{
		return;
	}
	int32 expected = 0;
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		expected += guests->GetExpectedGuests(holeNumber);
	}
	const int32 wanted = FMath::Min(cars.Num(), GetCarCount(minutes, staff->roster.Num(), expected));
	int32 changes = hasCars ? 1 : cars.Num();   // all at once when the level opens
	for (int32 i = 0; i < cars.Num() && changes > 0; ++i)
	{
		AActor* car = cars[i].Get();
		const bool shouldBeHere = i < wanted;
		if (!car || car->IsHidden() != shouldBeHere)
		{
			continue;
		}
		if (hasCars && player && FVector::DistSquared2D(player->GetActorLocation(), car->GetActorLocation()) < FMath::Square(3000.0))
		{
			continue;
		}
		car->SetActorHiddenInGame(!shouldBeHere);
		car->SetActorEnableCollision(shouldBeHere);
		--changes;
	}
	hasCars = true;
}

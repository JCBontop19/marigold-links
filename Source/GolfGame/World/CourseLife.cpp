// CourseLife.cpp

#include "World/CourseLife.h"
#include "World/HoleBlooms.h"
#include "World/WeatherSubsystem.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UStaticMesh* LoadProp(const TCHAR* name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Props/%s.%s"), name, name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ---------------------------------------------------------------- Pond

AKoiPond::AKoiPond()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AKoiPond::BeginPlay()
{
	Super::BeginPlay();
	FRandomStream random(holeNumber * 97 + 5);
	auto add = [this](const TCHAR* name, const FVector& place, float yaw, float size)
	{
		UStaticMeshComponent* mesh = NewObject<UStaticMeshComponent>(this);
		mesh->SetupAttachment(GetRootComponent());
		mesh->SetStaticMesh(LoadProp(name));
		mesh->SetRelativeLocationAndRotation(place, FRotator(0.0f, yaw, 0.0f));
		mesh->SetRelativeScale3D(FVector(size));
		mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		mesh->SetCullDistance(9000.0f);
		mesh->RegisterComponent();
		return mesh;
	};
	static const TCHAR* kinds[] = { TEXT("SM_Koi_A"), TEXT("SM_Koi_B"), TEXT("SM_Koi_C") };
	for (int32 i = 0; i < fishCount; ++i)
	{
		FFish one;
		one.angle = random.FRandRange(0.0f, 2.0f * PI);
		one.speed = random.FRandRange(0.05f, 0.11f) * (i % 3 == 0 ? -1.0f : 1.0f);
		one.width = random.FRandRange(0.35f, 0.95f);
		one.depth = random.FRandRange(24.0f, 42.0f);
		one.ripple = random.FRandRange(-3.0f, 0.5f);
		fish.Add(one);
		UStaticMeshComponent* mesh = add(kinds[i % 3], FVector::ZeroVector, 0.0f, random.FRandRange(1.1f, 1.7f));
		mesh->SetCastShadow(false);
		mesh->SetCustomPrimitiveDataFloat(0, random.FRandRange(0.0f, 10.0f));
		fishMeshes.Add(mesh);

		// Rings on the surface where it comes up for air.
		UStaticMeshComponent* ring = add(TEXT("SM_Ripple"), FVector(0.0, 0.0, 1.0), 0.0f, 1.0f);
		ring->SetCastShadow(false);
		ring->SetCustomPrimitiveDataFloat(0, 1.0f);
		ring->SetVisibility(false);
		ripples.Add(ring);
	}
	static const TCHAR* pads[] = { TEXT("SM_LilyPads_A"), TEXT("SM_LilyPads_B"), TEXT("SM_LilyPads_C") };
	for (int32 i = 0; i < lilies.Num(); ++i)
	{
		plants.Add(add(pads[i % 3], FVector(lilies[i].X, lilies[i].Y, 1.5), random.FRandRange(0.0f, 360.0f), static_cast<float>(lilies[i].Z)));
	}
}

void AKoiPond::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	checkTimer -= deltaTime;
	if (checkTimer <= 0.0f)
	{
		checkTimer = 1.0f;
		const UHazardSystem* hazards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHazardSystem>() : nullptr;
		const bool isCleanNow = !hazards || hazards->GetWaterCondition(holeNumber) >= cleanEnough;
		if (isCleanNow != isClean)
		{
			isClean = isCleanNow;
			for (UStaticMeshComponent* mesh : fishMeshes)
			{
				mesh->SetVisibility(isClean);
			}
			for (UStaticMeshComponent* mesh : ripples)
			{
				mesh->SetVisibility(false);
			}
			for (UStaticMeshComponent* mesh : plants)
			{
				mesh->SetVisibility(isClean);
			}
		}
	}
	const APawn* player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!isClean || !player || FVector::DistSquared2D(player->GetActorLocation(), GetActorLocation()) > FMath::Square(9000.0))
	{
		return;
	}
	age += deltaTime;
	for (int32 i = 0; i < fish.Num(); ++i)
	{
		// Slow uneven loops. They speed up and drift, so no two laps look the same.
		FFish& one = fish[i];
		one.angle += one.speed * deltaTime * (1.0f + 0.6f * FMath::Sin(age * 0.4f + i * 1.7f));
		auto at = [&one, i, this](float angle)
		{
			const float wide = one.width * (1.0f + 0.16f * FMath::Sin(angle * 3.0f + i));
			return FVector(FMath::Cos(angle) * reach.X * wide, FMath::Sin(angle) * reach.Y * wide, -one.depth);
		};
		const FVector place = at(one.angle);
		const FVector ahead = at(one.angle + (one.speed > 0.0f ? 0.03f : -0.03f)) - place;
		fishMeshes[i]->SetRelativeLocationAndRotation(place, FRotator(0.0f, static_cast<float>(ahead.Rotation().Yaw), 0.0f));

		UStaticMeshComponent* ring = ripples[i];
		const float before = one.ripple;
		one.ripple += deltaTime / rippleSeconds;
		if (before < 0.0f && one.ripple >= 0.0f)
		{
			ring->SetRelativeLocation(FVector(place.X, place.Y, 1.0));
			ring->SetVisibility(true);
		}
		if (one.ripple >= 1.0f)
		{
			ring->SetVisibility(false);
			one.ripple = -FMath::FRandRange(0.1f, 1.3f);
		}
		ring->SetCustomPrimitiveDataFloat(0, FMath::Clamp(one.ripple, 0.0f, 1.0f));
	}
}

// ---------------------------------------------------------------- Everything in the air

bool UCourseLifeSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

AStaticMeshActor* UCourseLifeSubsystem::SpawnMesh(const TCHAR* name, const FVector& place) const
{
	UStaticMesh* shape = LoadProp(name);
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* actor = shape ? GetWorld()->SpawnActor<AStaticMeshActor>(place, FRotator::ZeroRotator, params) : nullptr;
	if (actor)
	{
		UStaticMeshComponent* mesh = actor->GetStaticMeshComponent();
		mesh->SetMobility(EComponentMobility::Movable);
		mesh->SetStaticMesh(shape);
		mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		mesh->SetCastShadow(false);
	}
	return actor;
}

void UCourseLifeSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	const UDayCycleSubsystem* dayCycle = world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	const APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	const APawn* pawn = controller ? controller->GetPawn() : nullptr;
	const bool isMenu = world->GetMapName().Contains(TEXT("MainMenu"));
	if (!dayCycle || !controller || (!pawn && !isMenu) || world->IsPaused() || (!isMenu && !world->GetMapName().Contains(TEXT("Lvl_Course"))))
	{
		return;
	}
	age += deltaTime;
	const float hour = dayCycle->GetCurrentTimeMinutes() / 60.0f;
	const UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
	const bool isDry = !weather || weather->GetRain() < 0.2f;
	FVector eye;
	FRotator look;
	controller->GetPlayerViewPoint(eye, look);
	const FVector player = isMenu ? eye + look.Vector() * 900.0 : pawn->GetActorLocation();
	TickButterflies(deltaTime, player, isDry && hour > 6.5f && hour < 19.0f && !UGolfAudioSubsystem::IsIndoors(player));
	TickSky(deltaTime, eye, hour, isMenu ? 1 : dayCycle->GetCurrentDay());
	if (isMenu)
	{
		return;
	}
	partyTimer -= deltaTime;
	if (partyTimer <= 0.0f)
	{
		partyTimer = 2.0f;
		TickParty(dayCycle->GetCurrentDay());
	}
}

void UCourseLifeSubsystem::TickButterflies(float deltaTime, const FVector& player, bool isOut)
{
	constexpr float reach = 2600.0f;
	auto findFlower = [this, &player](FVector& outPlace)
	{
		TArray<const AHoleBlooms*> beds;
		for (TActorIterator<AHoleBlooms> it(GetWorld()); it; ++it)
		{
			beds.Add(*it);
		}
		for (int32 i = beds.Num(); i > 0; --i)
		{
			const int32 pick = FMath::RandHelper(beds.Num());
			if (beds[pick]->FindFlower(player, reach, outPlace))
			{
				return true;
			}
			beds.RemoveAtSwap(pick);
		}
		return false;
	};

	butterflyTimer -= deltaTime;
	if (butterflyTimer <= 0.0f)
	{
		butterflyTimer = 0.6f;
		FVector flower;
		if (isOut && butterflies.Num() < maxButterflies && findFlower(flower))
		{
			static const TCHAR* kinds[] = { TEXT("SM_Butterfly_Monarch"), TEXT("SM_Butterfly_Blue"), TEXT("SM_Butterfly_Swallow"), TEXT("SM_Butterfly_Pink"), TEXT("SM_Butterfly_White") };
			FButterfly one;
			one.flower = flower;
			one.place = flower + FVector(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f), 90.0);
			one.phase = FMath::FRandRange(0.0f, 20.0f);
			one.stay = FMath::FRandRange(4.0f, 12.0f);
			one.actor = SpawnMesh(kinds[FMath::RandHelper(UE_ARRAY_COUNT(kinds))], one.place);
			if (AStaticMeshActor* actor = one.actor.Get())
			{
				actor->SetActorScale3D(FVector(FMath::FRandRange(0.85f, 1.2f)));
				actor->GetStaticMeshComponent()->SetCustomPrimitiveDataFloat(0, one.phase);
				butterflies.Add(one);
			}
		}
	}

	for (int32 i = butterflies.Num() - 1; i >= 0; --i)
	{
		FButterfly& one = butterflies[i];
		AStaticMeshActor* actor = one.actor.Get();
		if (!actor || !isOut || FVector::DistSquared2D(one.place, player) > FMath::Square(reach * 1.4))
		{
			if (actor)
			{
				actor->Destroy();
			}
			butterflies.RemoveAtSwap(i);
			continue;
		}
		one.stay -= deltaTime;
		if (one.stay <= 0.0f)
		{
			one.stay = FMath::FRandRange(5.0f, 14.0f);
			findFlower(one.flower);
		}
		// Dances around its flower, never in a straight line.
		const float t = age + one.phase;
		const FVector wanted = one.flower + FVector(FMath::Sin(t * 0.9f) * 85.0 + FMath::Sin(t * 2.3f) * 35.0, FMath::Cos(t * 0.7f) * 85.0 + FMath::Sin(t * 1.9f + 1.0f) * 40.0,
			75.0 + FMath::Sin(t * 1.3f) * 30.0 + FMath::Sin(t * 5.1f) * 9.0);
		const FVector before = one.place;
		one.place = FMath::VInterpTo(one.place, wanted, deltaTime, 1.6f);
		const FVector heading = one.place - before;
		const float yaw = heading.SizeSquared2D() > 0.0001 ? static_cast<float>(heading.Rotation().Yaw) : static_cast<float>(actor->GetActorRotation().Yaw);
		actor->SetActorLocationAndRotation(one.place, FMath::RInterpTo(actor->GetActorRotation(), FRotator(12.0f, yaw, 0.0f), deltaTime, 5.0f));
	}
}

void UCourseLifeSubsystem::TickSky(float deltaTime, const FVector& eye, float hour, int32 day)
{
	// Balloons: up on clear mornings, gone by late morning. Not every day, or they stop being special.
	const bool isBalloonDay = UWeatherSubsystem::GetWeather(day) == EWeather::Sunny && (day <= 1 || FRandomStream(day * 53 + 3).FRand() < 0.6f);
	const bool isUp = isBalloonDay && hour >= 5.8f && hour < 10.5f;
	if (isUp && balloons.Num() == 0)
	{
		static const TCHAR* kinds[] = { TEXT("SM_Balloon_A"), TEXT("SM_Balloon_B"), TEXT("SM_Balloon_C") };
		static const FVector starts[] = { FVector(20000.0, -62000.0, 9500.0), FVector(98000.0, -30000.0, 13500.0), FVector(52000.0, 58000.0, 16500.0) };
		for (int32 i = 0; i < balloonCount; ++i)
		{
			if (AStaticMeshActor* actor = SpawnMesh(kinds[i], starts[i]))
			{
				actor->SetActorRotation(FRotator(0.0f, i * 71.0f, 0.0f));
				balloons.Add(actor);
			}
		}
	}
	for (int32 i = balloons.Num() - 1; i >= 0; --i)
	{
		AStaticMeshActor* actor = balloons[i].Get();
		if (!actor)
		{
			balloons.RemoveAt(i);
			continue;
		}
		// After the morning they climb away.
		const FVector drift(150.0 + i * 25.0, 70.0 - i * 40.0, isUp ? FMath::Sin(age * 0.11f + i * 2.0f) * 60.0 : 700.0);
		actor->SetActorLocation(actor->GetActorLocation() + drift * deltaTime);
		actor->AddActorWorldRotation(FRotator(0.0f, deltaTime * 0.8f, 0.0f));
		if (!isUp && actor->GetActorLocation().Z > 60000.0)
		{
			actor->Destroy();
			balloons.RemoveAt(i);
		}
	}

	const UWeatherSubsystem* weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();
	const float strength = weather && !UGolfAudioSubsystem::IsIndoors(eye) ? weather->GetRainbow() : 0.0f;
	if (strength > 0.0f && !rainbow.IsValid())
	{
		rainbow = SpawnMesh(TEXT("SM_Rainbow"), eye);
		if (AStaticMeshActor* arc = rainbow.Get())
		{
			rainbowPaint = arc->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0);
		}
	}
	if (AStaticMeshActor* arc = rainbow.Get())
	{
		arc->SetActorHiddenInGame(strength <= 0.0f);
		if (UMaterialInstanceDynamic* paint = rainbowPaint.Get())
		{
			paint->SetScalarParameterValue(TEXT("Strength"), strength);
		}
		// Always opposite the sun, and as far away as you go toward it, like a real one.
		FVector away = FVector::ForwardVector;
		for (TActorIterator<ADirectionalLight> it(GetWorld()); it; ++it)
		{
			away = it->GetActorForwardVector().GetSafeNormal2D();
			break;
		}
		constexpr double distance = 70000.0;
		arc->SetActorLocationAndRotation(FVector(eye.X, eye.Y, 0.0) + away * distance - FVector(0.0, 0.0, 9000.0), FRotator(0.0f, static_cast<float>(away.Rotation().Yaw) + 90.0f, 0.0f));
	}
}

// Anything tagged Party: flag strings for a tournament, and for good once every hole is restored.
void UCourseLifeSubsystem::TickParty(int32 day)
{
	const UCourseManager* course = GetWorld()->GetGameInstance()->GetSubsystem<UCourseManager>();
	const bool isParty = UGuestSystem::IsTournamentDay(day) || (course && course->GetRestoredCount() >= 9);
	if (partyShown == (isParty ? 1 : 0))
	{
		return;
	}
	partyShown = isParty ? 1 : 0;
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		if (it->ActorHasTag(TEXT("Party")))
		{
			it->SetActorHiddenInGame(!isParty);
			it->SetActorEnableCollision(isParty);
		}
	}
}

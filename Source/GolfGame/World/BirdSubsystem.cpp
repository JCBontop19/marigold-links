// BirdSubsystem.cpp

#include "World/BirdSubsystem.h"
#include "World/CourseDecor.h"
#include "World/GuestGolfer.h"
#include "World/WeatherSubsystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr int32 bathItem = 5;            // in UCourseDecorSystem::items
	constexpr float bathRim = 84.0f;         // cm, where the feet go
	constexpr float shyDistance = 480.0f;
	constexpr float farAway = 6500.0f;

	const TCHAR* birdKinds[] = { TEXT("Goldfinch"), TEXT("Robin"), TEXT("Bluebird") };

	UStaticMesh* LoadBird(const TCHAR* kind, const TCHAR* part)
	{
		const FString name = FString::Printf(TEXT("SM_%s%s"), kind, part);
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Garden/%s.%s"), *name, *name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ---------------------------------------------------------------- One bird

ABird::ABird()
{
	PrimaryActorTick.bCanEverTick = false;
	body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	body->SetMobility(EComponentMobility::Movable);
	body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(body);
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* wing = CreateDefaultSubobject<UStaticMeshComponent>(i == 0 ? TEXT("WingRight") : TEXT("WingLeft"));
		wing->SetupAttachment(body);
		wing->SetRelativeLocation(FVector(1.0, i == 0 ? 2.4 : -2.4, 1.6));
		wing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		wing->SetCastShadow(false);
		wings.Add(wing);
	}
}

void ABird::Setup(int32 inKind)
{
	const TCHAR* kind = birdKinds[FMath::Clamp(inKind, 0, static_cast<int32>(UE_ARRAY_COUNT(birdKinds)) - 1)];
	sitting = LoadBird(kind, TEXT(""));
	flying = LoadBird(kind, TEXT("_Fly"));
	for (UStaticMeshComponent* wing : wings)
	{
		wing->SetStaticMesh(LoadBird(kind, TEXT("_Wing")));
	}
	SetActorScale3D(FVector(1.35));   // a touch bigger than life, so they can be seen
	age = FMath::FRandRange(0.0f, 10.0f);
	stay = FMath::FRandRange(12.0f, 45.0f);
}

void ABird::ShowFlying(bool isFlying)
{
	body->SetStaticMesh(isFlying ? flying : sitting);
	for (UStaticMeshComponent* wing : wings)
	{
		wing->SetVisibility(isFlying);
	}
}

void ABird::FlyTo(const FVector& from, const FVector& to, bool inIsLeaving)
{
	start = from;
	end = to;
	isLeaving = inIsLeaving;
	const float length = static_cast<float>(FVector::Dist(from, to));
	flightSeconds = FMath::Max(0.8f, length / 750.0f);
	arc = inIsLeaving ? 0.0f : FMath::Clamp(length * 0.10f, 30.0f, 260.0f);
	flight = 0.0f;
	hop = -1.0f;
	SetActorLocation(from);
	ShowFlying(true);
}

bool ABird::Update(float deltaTime, const FVector& player)
{
	age += deltaTime;
	if (IsFlying())
	{
		flight += deltaTime;
		const float t = FMath::Clamp(flight / flightSeconds, 0.0f, 1.0f);
		const float along = isLeaving ? t * t * 0.35f + t * 0.65f : FMath::InterpEaseOut(0.0f, 1.0f, t, 1.5f);
		const FVector before = GetActorLocation();
		// Small birds fly in waves: a burst of flapping up, a short glide down.
		const float wave = FMath::Sin(flight * 5.2f) * 14.0f * FMath::Sin(PI * t);
		const FVector now = FMath::Lerp(start, end, along) + FVector(0.0, 0.0, FMath::Sin(PI * t) * arc + wave);
		const FVector heading = now - before;
		const float yaw = heading.SizeSquared2D() > 0.01 ? static_cast<float>(heading.Rotation().Yaw) : static_cast<float>(GetActorRotation().Yaw);
		const float brake = !isLeaving && t > 0.85f ? (t - 0.85f) / 0.15f : 0.0f;
		SetActorLocationAndRotation(now, FRotator(FMath::Clamp(static_cast<float>(heading.Rotation().Pitch), -35.0f, 35.0f) + brake * 30.0f, yaw, 0.0f));
		const float flap = FMath::Sin(flight * 62.0f) * (FMath::Sin(flight * 5.2f) > -0.55f || brake > 0.0f ? 52.0f : 6.0f) + 12.0f;
		for (int32 i = 0; i < wings.Num(); ++i)
		{
			// Hinged at the shoulder. The left one is the right one mirrored.
			wings[i]->SetRelativeRotation(FRotator(0.0f, 0.0f, i == 0 ? -flap : flap));
			wings[i]->SetRelativeScale3D(FVector(1.0, i == 0 ? 1.0 : -1.0, 1.0));
		}
		if (t >= 1.0f)
		{
			if (isLeaving)
			{
				return false;
			}
			flight = -1.0f;
			SetActorLocationAndRotation(end, FRotator(0.0f, yaw, 0.0f));
			ShowFlying(false);
			nextHop = FMath::FRandRange(0.6f, 2.0f);
		}
		return true;
	}

	stay -= deltaTime;
	const FVector here = GetActorLocation();
	const bool isScared = FVector::DistSquared(here, player) < FMath::Square(shyDistance);
	if (isScared || stay <= 0.0f)
	{
		FVector away = (here - player).GetSafeNormal2D();
		away = away.IsNearlyZero() ? FVector::ForwardVector : away.RotateAngleAxis(FMath::FRandRange(-50.0f, 50.0f), FVector::UpVector);
		if (isScared)
		{
			UGolfAudioSubsystem::Play(this, TEXT("bird_flutter"), 0.5f, 0.12f);
		}
		isOnBath = false;
		FlyTo(here, here + away * 5200.0 + FVector(0.0, 0.0, FMath::FRandRange(1300.0f, 2200.0f)), true);
		return true;
	}

	if (hop >= 0.0f)
	{
		hop += deltaTime / 0.16f;
		const float t = FMath::Min(hop, 1.0f);
		SetActorLocation(FMath::Lerp(hopFrom, hopTo, t) + FVector(0.0, 0.0, FMath::Sin(PI * t) * 4.0));
		if (hop >= 1.0f)
		{
			hop = -1.0f;
			nextHop = FMath::FRand() < 0.6f ? 0.05f : FMath::FRandRange(0.8f, 3.5f);   // a few in a row, then a look around
		}
		return true;
	}
	nextHop -= deltaTime;
	if (nextHop <= 0.0f)
	{
		const float yaw = static_cast<float>(GetActorRotation().Yaw) + FMath::FRandRange(-55.0f, 55.0f);
		SetActorRotation(FRotator(0.0f, yaw, 0.0f));
		hopFrom = here;
		hopTo = here;
		if (!isOnBath)
		{
			hopTo = here + FRotator(0.0f, yaw, 0.0f).Vector() * FMath::FRandRange(6.0f, 14.0f);
			float z = 0.0f;
			if (AGuestGolfer::FindGround(GetWorld(), hopTo, z) && FMath::Abs(z - here.Z) < 12.0f)
			{
				hopTo.Z = z;
			}
			else
			{
				hopTo = here;
			}
		}
		hop = 0.0f;
	}
	else
	{
		// Pecks at the ground, or dips into the bath.
		const float peck = FMath::Max(0.0f, FMath::Sin(age * 2.3f) - 0.72f) / 0.28f;
		SetActorRotation(FRotator(-38.0f * peck, static_cast<float>(GetActorRotation().Yaw), 0.0f));
	}
	return true;
}

// ---------------------------------------------------------------- All of them

bool UBirdSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

bool UBirdSubsystem::FindPerch(const FVector& player, const FVector& ahead, FVector& outSpot, bool& outIsBath) const
{
	const UWorld* world = GetWorld();
	const UCourseDecorSystem* decor = world->GetGameInstance()->GetSubsystem<UCourseDecorSystem>();
	outIsBath = false;
	if (decor && FMath::FRand() < 0.6f)
	{
		for (const FCourseDecor& piece : decor->GetPieces())
		{
			const double distance = FVector::DistSquared2D(piece.location, player);
			if (piece.item != bathItem || distance < FMath::Square(shyDistance + 200.0) || distance > FMath::Square(4500.0))
			{
				continue;
			}
			const FVector rim = piece.location + FVector(0.0, 0.0, bathRim) + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * 39.5;
			const bool isTaken = birds.ContainsByPredicate([&piece](const ABird* bird) { return bird && bird->IsOnBath() && FVector::DistSquared2D(bird->GetActorLocation(), piece.location) < 10000.0; });
			if (!isTaken || FMath::FRand() < 0.3f)
			{
				outSpot = rim;
				outIsBath = true;
				return true;
			}
		}
	}
	for (int32 attempt = 0; attempt < 5; ++attempt)
	{
		// Mostly where the player is looking.
		const FVector direction = ahead.RotateAngleAxis(FMath::FRandRange(-75.0f, 75.0f), FVector::UpVector);
		FVector spot = player + direction * FMath::FRandRange(900.0f, 3000.0f);
		TArray<FHitResult> hits;
		world->LineTraceMultiByObjectType(hits, spot + FVector(0.0, 0.0, 2500.0), spot - FVector(0.0, 0.0, 2500.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		for (const FHitResult& hit : hits)
		{
			const AActor* actor = hit.GetActor();
			if (!actor || actor->GetClass()->GetName().Contains(TEXT("Volume")) || actor->GetClass()->GetName().Contains(TEXT("Zone")))
			{
				continue;
			}
			// Open grass only: the first thing under the sky has to be the ground itself.
			if (actor->GetClass()->GetName().Contains(TEXT("Landscape")) && hit.ImpactNormal.Z > 0.9)
			{
				outSpot = hit.ImpactPoint;
				return true;
			}
			break;
		}
	}
	return false;
}

void UBirdSubsystem::AddBird(const FVector& player, const FVector& ahead)
{
	FVector spot;
	bool isBath = false;
	if (!FindPerch(player, ahead, spot, isBath))
	{
		return;
	}
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector from = spot + ahead.RotateAngleAxis(FMath::FRandRange(-60.0f, 60.0f), FVector::UpVector) * 4200.0 + FVector(0.0, 0.0, 1700.0);
	if (ABird* bird = GetWorld()->SpawnActor<ABird>(from, FRotator::ZeroRotator, params))
	{
		bird->Setup(FMath::RandHelper(static_cast<int32>(UE_ARRAY_COUNT(birdKinds))));
		bird->SetOnBath(isBath);
		bird->FlyTo(from, spot, false);
		birds.Add(bird);
	}
}

void UBirdSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
	if (!pawn || !world->GetGameInstance() || world->IsPaused() || !world->GetMapName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	const FVector player = pawn->GetActorLocation();
	for (int32 i = birds.Num() - 1; i >= 0; --i)
	{
		ABird* bird = birds[i];
		if (!bird || !bird->Update(deltaTime, player) || FVector::DistSquared2D(bird->GetActorLocation(), player) > FMath::Square(farAway + 2500.0f))
		{
			if (bird)
			{
				bird->Destroy();
			}
			birds.RemoveAt(i);
		}
	}

	timer -= deltaTime;
	if (timer > 0.0f)
	{
		return;
	}
	timer = FMath::FRandRange(1.2f, 4.0f);
	const UDayCycleSubsystem* dayCycle = world->GetGameInstance()->GetSubsystem<UDayCycleSubsystem>();
	const UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
	const float hour = dayCycle ? dayCycle->GetCurrentTimeMinutes() / 60.0f : 12.0f;
	const int32 wanted = hour < 5.5f || hour > 19.5f || (weather && weather->GetRain() > 0.3f) || UGolfAudioSubsystem::IsIndoors(player) ? 0 : maxBirds;
	if (birds.Num() < wanted)
	{
		const FVector ahead = pawn->GetControlRotation().Vector().GetSafeNormal2D();
		AddBird(player, ahead.IsNearlyZero() ? FVector::ForwardVector : ahead);
	}
}

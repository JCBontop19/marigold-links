// RangeSubsystem.cpp

#include "World/RangeSubsystem.h"
#include "World/ClubCart.h"
#include "World/GuestGolfer.h"
#include "World/RideSubsystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 placedPerTick = 60;      // each one needs the height of the ground
	constexpr double discsAhead = 185.0;     // from the middle of the cart to the discs
	constexpr double discsReach = 70.0;
	constexpr double discsHalfWidth = 150.0;
	constexpr float ballScale = 1.8f;        // a real ball is hard to see from the seat
}

bool URangeSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

bool URangeSubsystem::FindRange()
{
	if (!hasLooked)
	{
		hasLooked = true;
		int32 stalls = 0;
		for (TActorIterator<AStaticMeshActor> it(GetWorld()); it; ++it)
		{
			const UStaticMesh* mesh = it->GetStaticMeshComponent()->GetStaticMesh();
			const FString name = mesh ? mesh->GetName() : FString();
			if (name == TEXT("SM_RangeStall"))
			{
				tee += it->GetActorLocation();
				++stalls;
			}
			else if (name == TEXT("SM_RangeFlag"))
			{
				targets.Add(it->GetActorLocation());
			}
		}
		tee = stalls > 0 ? tee / stalls : tee;
		targets.Sort([this](const FVector& a, const FVector& b) { return FVector::DistSquared2D(a, tee) < FVector::DistSquared2D(b, tee); });
		if (stalls == 0)
		{
			targets.Reset();
		}
	}
	return targets.Num() > 0;
}

void URangeSubsystem::Scatter(int32 count)
{
	places.Reset();
	isLying.Init(true, count);
	placed = 0;
	shown = count;
	if (balls)
	{
		balls->ClearInstances();
	}
	else
	{
		UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/Jobs/SM_GolfBall.SM_GolfBall"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		AActor* owner = GetWorld()->SpawnActor<AActor>();
		if (!mesh || !owner)
		{
			return;
		}
		balls = NewObject<UInstancedStaticMeshComponent>(owner);
		balls->SetMobility(EComponentMobility::Movable);
		balls->SetStaticMesh(mesh);
		if (UMaterialInterface* white = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Jobs/M_BallWhite.M_BallWhite"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			balls->SetMaterial(0, white);
		}
		balls->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		balls->SetCastShadow(false);
		balls->SetCullDistances(7000, 9000);
		owner->SetRootComponent(balls);
		balls->RegisterComponent();
	}

	// Most land round a flag, a few anywhere. Everybody hits the short one, not everybody the long one.
	FRandomStream random(4711);
	const auto spread = [&random]() { return (random.FRand() + random.FRand() + random.FRand()) / 1.5f - 1.0f; };
	for (int32 i = 0; i < count; ++i)
	{
		const float roll = random.FRand();
		const FVector& flag = targets[roll < 0.45f ? 0 : roll < 0.8f ? FMath::Min(1, targets.Num() - 1) : targets.Num() - 1];
		const FVector toFlag = (flag - tee) * FVector(1.0, 1.0, 0.0);
		const FVector side = FVector(-toFlag.Y, toFlag.X, 0.0).GetSafeNormal();
		const bool isStray = random.FRand() < 0.12f;
		const double along = isStray ? random.FRandRange(0.35f, 1.1f) : 1.0 + spread() * 0.16;
		places.Add(tee + toFlag * along + side * spread() * (isStray ? 1900.0 : 1300.0));
	}
}

void URangeSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	UExtrasSystem* extras = gameInstance ? gameInstance->GetSubsystem<UExtrasSystem>() : nullptr;
	if (!extras || !FindRange())
	{
		return;
	}
	if (extras->GetRangeBalls() != shown)
	{
		Scatter(extras->GetRangeBalls());   // the evening is over, or another game was loaded
	}
	if (!balls)
	{
		return;
	}
	if (placed < places.Num())
	{
		TArray<FTransform> batch;
		for (int32 i = 0; i < placedPerTick && placed < places.Num(); ++i, ++placed)
		{
			float z = 0.0f;
			FVector& place = places[placed];
			place.Z = AGuestGolfer::FindGround(world, FVector(place.X, place.Y, 1000.0), z) ? z + 2.1 * ballScale - 0.3 : place.Z;
			batch.Add(FTransform(FQuat::Identity, place, FVector(isLying[placed] ? ballScale : 0.001f)));
		}
		balls->AddInstances(batch, false, true);
		return;
	}

	clink = FMath::Max(0.0f, clink - deltaTime);
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const APawn* player = world->GetFirstPlayerController() ? world->GetFirstPlayerController()->GetPawn() : nullptr;
	if (ride && player && ride->GetMachineInUse() == EGolfMachine::RangeCart)
	{
		if (player->GetVelocity().SizeSquared2D() > FMath::Square(40.0))
		{
			const int32 found = PickAt(player->GetActorLocation(), player->GetActorForwardVector());
			pickedNow += found;
			if (found > 0 && clink <= 0.0f)
			{
				clink = 0.09f;
				UGolfAudioSubsystem::Play(this, TEXT("golf_putt"), 0.35f, 0.12f);
			}
		}
	}
	else
	{
		pickedNow = 0;
	}
	for (TActorIterator<AClubCart> it(world); it; ++it)
	{
		if (it->GetMachine() == EGolfMachine::RangeCart)
		{
			PickAt(it->GetActorLocation(), it->GetActorForwardVector());
		}
	}
}

int32 URangeSubsystem::PickAt(const FVector& cart, const FVector& forward)
{
	const FVector2D ahead = FVector2D(forward).GetSafeNormal();
	const FVector2D middle = FVector2D(cart) + ahead * discsAhead;
	int32 found = 0;
	for (int32 i = 0; i < places.Num(); ++i)
	{
		if (!isLying[i])
		{
			continue;
		}
		const FVector2D offset = FVector2D(places[i]) - middle;
		if (FMath::Abs(FVector2D::DotProduct(offset, ahead)) < discsReach && FMath::Abs(FVector2D::CrossProduct(ahead, offset)) < discsHalfWidth)
		{
			isLying[i] = false;
			++found;
			balls->UpdateInstanceTransform(i, FTransform(FQuat::Identity, places[i], FVector(0.001)), true, false, true);
		}
	}
	if (found > 0)
	{
		balls->MarkRenderStateDirty();
		shown -= found;
		GetWorld()->GetGameInstance()->GetSubsystem<UExtrasSystem>()->PickRangeBalls(found);
	}
	return found;
}

FText URangeSubsystem::GetHudLine() const
{
	const UWorld* world = GetWorld();
	const APawn* player = world && world->GetFirstPlayerController() ? world->GetFirstPlayerController()->GetPawn() : nullptr;
	if (!player || targets.Num() == 0 || FVector::DistSquared2D(player->GetActorLocation(), (tee + targets.Last()) * 0.5) > FMath::Square(FVector::Dist2D(tee, targets.Last()) * 0.5 + 4000.0))
	{
		return FText::GetEmpty();
	}
	return shown > 0
		? FText::Format(NSLOCTEXT("Range", "Left", "Range balls: {0} picked up, {1} left on the grass"), pickedNow, shown)
		: NSLOCTEXT("Range", "Clean", "Every ball is picked up. All the buckets are full");
}

const TArray<FVector2D>& URangeSubsystem::GetRoute()
{
	if (route.Num() == 0 && FindRange())
	{
		const FVector2D start(tee);
		const FVector2D axis = FVector2D(targets.Last() - tee);
		const double length = axis.Size();
		const FVector2D ahead = axis / length;
		const FVector2D side(-ahead.Y, ahead.X);
		// Seven bends out and seven back in between them, with room to turn at both ends.
		constexpr int32 steps = 160;
		const double from = length * 0.30;
		const double to = length * 1.05;
		for (int32 i = 0; i < steps * 2; ++i)
		{
			const double t = i * UE_DOUBLE_TWO_PI / (steps * 2);
			const double along = FMath::Lerp(from, to, 0.5 - 0.5 * FMath::Cos(t));
			route.Add(start + ahead * along + side * (1150.0 * FMath::Sin(t * 15.0) * 0.75 + 420.0 * FMath::Sin(t)));
		}
	}
	return route;
}

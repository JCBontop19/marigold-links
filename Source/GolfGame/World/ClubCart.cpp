// ClubCart.cpp

#include "World/ClubCart.h"
#include "World/GolferPath.h"
#include "World/GuestGolfer.h"
#include "Data/GolfData.h"
#include "Algo/BinarySearch.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr float cartTopSpeed = 460.0f;       // cm per second, about 10 mph
	constexpr float cartPickUp = 170.0f;
	constexpr float cartBrakes = 240.0f;

	// The model's origin is by the driver's hands. Everything here turns around the middle of the cart.
	const FVector modelOffset(80.0, -33.0, 0.0);
	constexpr double seatX = -118.0;
	constexpr double passengerY = 66.0;
}

AClubCart::AClubCart()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(root);
	model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
	model->SetupAttachment(root);
	model->SetRelativeLocation(modelOffset);
	box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	box->SetupAttachment(root);
	box->SetCanEverAffectNavigation(false);
	box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	box->SetCollisionObjectType(ECC_WorldDynamic);
	box->SetCollisionResponseToAllChannels(ECR_Ignore);
	box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void AClubCart::Build(EGolfMachine inMachine, int32 paint)
{
	machine = inMachine;
	MachineModel::Build(*this, *model, machine, false, parts);
	// The player's trailer is only for the player's own cart.
	for (int32 i = parts.Num() - 1; i >= 0; --i)
	{
		if (parts[i].kind == EMachinePart::Trailer)
		{
			if (UStaticMeshComponent* trailer = parts[i].mesh.Get())
			{
				trailer->DestroyComponent();
			}
			parts.RemoveAt(i);
		}
	}
	MachineModel::Paint(parts, machine, paint);
	FVector center;
	FVector extent;
	MachineModel::GetBounds(machine, center, extent);
	box->SetRelativeLocation(center + modelOffset);
	box->SetBoxExtent(extent - FVector(8.0, 8.0, 0.0));

	// The same electric hum the player's cart has, heard from close by.
	if (USoundBase* hum = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_cart_loop.S_cart_loop"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UAudioComponent* audio = NewObject<UAudioComponent>(this, TEXT("Hum"));
		audio->SetupAttachment(GetRootComponent());
		audio->SetSound(hum);
		audio->bOverrideAttenuation = true;
		audio->AttenuationOverrides.FalloffDistance = 1800.0f;
		audio->AttenuationOverrides.AttenuationShapeExtents = FVector(150.0);
		audio->SetVolumeMultiplier(0.001f);
		audio->RegisterComponent();
		audio->Play();
	}
}

void AClubCart::SetRoute(const TArray<FVector2D>& points)
{
	route = points;
	lengths.Reset();
	float total = 0.0f;
	for (int32 i = 0; i < route.Num(); ++i)
	{
		total += i > 0 ? static_cast<float>(FVector2D::Distance(route[i - 1], route[i])) : 0.0f;
		lengths.Add(total);
	}
}

FVector2D AClubCart::PointAt(float distance) const
{
	const float total = lengths.Last();
	const float wanted = isLoop ? FMath::Fmod(distance + total, total) : FMath::Clamp(distance, 0.0f, total);
	const int32 next = FMath::Clamp(Algo::UpperBound(lengths, wanted), 1, route.Num() - 1);
	const float share = (wanted - lengths[next - 1]) / FMath::Max(1.0f, lengths[next] - lengths[next - 1]);
	return FMath::Lerp(route[next - 1], route[next], share);
}

AGuestGolfer* AClubCart::AddRider(UClass* personClass, bool isDriver)
{
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGuestGolfer* person = GetWorld()->SpawnActor<AGuestGolfer>(personClass, GetActorTransform(), params);
	if (person)
	{
		riders.Add(person);
	}
	return person;
}

bool AClubCart::StartRentals(const UHoleData& hole, AGolferPath* golferPath, UClass* golferClass, int32 paint, const TArray<FVector2D>& out, const TArray<FVector2D>& home)
{
	if (hole.cartRoute.Num() < 3 || hole.cartStops.Num() == 0 || hole.cartStops.Num() != hole.cartShots.Num() || !golferPath || !golferClass)
	{
		return false;
	}
	holeNumber = hole.holeNumber;
	TArray<FVector2D> all = out;
	all.Append(hole.cartRoute);
	all.Append(home);
	SetRoute(all);
	for (const int32 stop : hole.cartStops)
	{
		stopAt.Add(lengths[FMath::Clamp(out.Num() + stop, 0, lengths.Num() - 1)]);
	}
	if (out.Num() > 0)
	{
		outUntil = lengths[out.Num()];
		homeFrom = lengths[out.Num() + hole.cartRoute.Num() - 1];
	}
	Build(EGolfMachine::GolfCart, paint);
	Settle(0.0f);
	for (int32 i = 0; i < 2; ++i)
	{
		if (AGuestGolfer* golfer = AddRider(golferClass, i == 0))
		{
			golfer->StartRide(this, modelOffset + FVector(seatX, i * passengerY, 0.0), i == 0, golferPath, hole.cartShots, i == 0 ? -95.0f : 95.0f);
		}
	}
	return true;
}

void AClubCart::StartWaiting(const FVector2D& place, const FVector2D& facing, int32 paint)
{
	isWaiting = true;
	SetRoute({ place - facing * 200.0, place, place + facing * 200.0 });
	along = 200.0f;
	Build(EGolfMachine::GolfCart, paint);
	Settle(0.0f);
	SetActorTickInterval(0.5f);
}

bool AClubCart::StartLoop(EGolfMachine inMachine, const TArray<FVector2D>& loop, UClass* personClass, const FString& staffName)
{
	if (loop.Num() < 3 || !personClass)
	{
		return false;
	}
	isLoop = true;
	SetRoute(loop);
	Build(inMachine, 0);
	Settle(0.0f);
	if (AGuestGolfer* driver = AddRider(personClass, true))
	{
		driver->StartDriving(this, modelOffset + FVector(seatX, 0.0, 0.0), staffName);
	}
	return true;
}

bool AClubCart::StartRangeRound(const TArray<FVector2D>& loop, UClass* personClass, const FString& staffName)
{
	return StartLoop(EGolfMachine::RangeCart, loop, personClass, staffName);
}

bool AClubCart::IsFarFromPlayer(double distanceCm) const
{
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* player = controller ? controller->GetPawn() : nullptr;
	return !player || FVector::DistSquared2D(player->GetActorLocation(), GetActorLocation()) > FMath::Square(distanceCm);
}

bool AClubCart::IsOnScreen() const
{
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	FVector eye = FVector::ZeroVector;
	FRotator gaze;
	if (controller)
	{
		controller->GetPlayerViewPoint(eye, gaze);   // the camera, which is not always where the player stands
	}
	if (!controller || FVector::DistSquared2D(eye, GetActorLocation()) > FMath::Square(25000.0))
	{
		return false;
	}
	return FVector::DistSquared2D(eye, GetActorLocation()) < FMath::Square(3000.0)
		|| FVector::DotProduct(gaze.Vector().GetSafeNormal2D(), (GetActorLocation() - eye).GetSafeNormal2D()) > 0.45;
}

bool AClubCart::StartSnackRound(const TArray<FVector2D>& loop, const TArray<FVector2D>& stopsNear, UClass* personClass, const FString& staffName)
{
	if (!StartLoop(EGolfMachine::SnackCart, loop, personClass, staffName))
	{
		return false;
	}
	for (const FVector2D& place : stopsNear)
	{
		int32 best = 0;
		for (int32 i = 1; i < route.Num(); ++i)
		{
			best = FVector2D::DistSquared(route[i], place) < FVector2D::DistSquared(route[best], place) ? i : best;
		}
		stopAt.Add(lengths[best]);
	}
	stopAt.Sort();
	return true;
}

void AClubCart::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	for (const TWeakObjectPtr<AGuestGolfer>& rider : riders)
	{
		if (AGuestGolfer* person = rider.Get())
		{
			person->Destroy();
		}
	}
	riders.Reset();
	Super::EndPlay(endPlayReason);
}

void AClubCart::HurryUp()
{
	isHurrying = true;
	for (const TWeakObjectPtr<AGuestGolfer>& rider : riders)
	{
		if (AGuestGolfer* person = rider.Get())
		{
			person->HurryUp();
		}
	}
}

// The player, somebody on foot, or another cart is in the way.
bool AClubCart::IsBlocked() const
{
	const FVector forward = GetActorForwardVector();
	const auto isAhead = [this, &forward](const FVector& place, double reach, double width)
	{
		const FVector offset = place - GetActorLocation();
		const double ahead = FVector::DotProduct(offset, forward);
		return ahead > 90.0 && ahead < reach && FMath::Abs(FVector::CrossProduct(forward, offset).Z) < width && FMath::Abs(offset.Z) < 400.0;
	};
	const double reach = 330.0 + speed * 0.8;
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* player = controller ? controller->GetPawn() : nullptr;
	if (player && isAhead(player->GetActorLocation(), reach, 170.0))
	{
		return true;
	}
	for (TActorIterator<AClubCart> it(GetWorld()); it; ++it)
	{
		if (*it != this && !it->isWaiting && isAhead(it->GetActorLocation(), reach + 260.0, 190.0) && FVector::DotProduct(it->GetActorForwardVector(), forward) > -0.2)
		{
			return true;
		}
	}
	for (TActorIterator<AGuestGolfer> it(GetWorld()); it; ++it)
	{
		if (!it->GetAttachParentActor() && isAhead(it->GetActorLocation(), reach, 120.0))
		{
			return true;
		}
	}
	return false;
}

void AClubCart::Settle(float deltaTime)
{
	const FVector2D here = PointAt(along);
	const FVector2D ahead = PointAt(along + 120.0f) - PointAt(along - 120.0f);
	const float yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ahead.Y, ahead.X)));
	const FRotator heading(0.0f, yaw, 0.0f);

	groundTimer -= deltaTime;
	if (groundTimer <= 0.0f)
	{
		// Every frame up close, a few times a second far away.
		const APlayerController* controller = GetWorld()->GetFirstPlayerController();
		const APawn* player = controller ? controller->GetPawn() : nullptr;
		FVector eye = FVector::ZeroVector;
		FRotator gaze;
		if (controller)
		{
			controller->GetPlayerViewPoint(eye, gaze);   // the camera, which is not always where the player stands
		}
		groundTimer = controller && FVector::DistSquared2D(eye, FVector(here, 0.0)) < FMath::Square(8000.0) ? 0.0f : 0.2f;
		float z = height;
		if (!hasSettled)
		{
			AGuestGolfer::FindGround(GetWorld(), FVector(here.X, here.Y, 500.0), z);
			height = z;
		}
		else if (AGuestGolfer::FindGround(GetWorld(), FVector(here.X, here.Y, height), z) && FMath::Abs(z - height) > 80.0f)
		{
			height = z;   // slipped under a hill or off a ledge: back up onto the course
		}
		TArray<const AActor*> ignored;
		ignored.Add(this);
		ignored.Add(player);
		for (const TWeakObjectPtr<AGuestGolfer>& rider : riders)
		{
			ignored.Add(rider.Get());
		}
		const FVector origin = FVector(here.X, here.Y, hasSettled ? height : z) + heading.RotateVector(modelOffset);
		const float originHeight = MachineModel::StandOnGround(*GetWorld(), machine, origin, yaw, ignored, wantedPitch, wantedRoll);
		wantedHeight = originHeight - static_cast<float>(modelOffset.X) * FMath::Tan(FMath::DegreesToRadians(wantedPitch));
	}
	// Up close the wheels stay on the path. Easing slowly would leave them behind on every slope, in the ground.
	const float ease = hasSettled ? deltaTime : 100.0f;
	const float grip = groundTimer <= 0.0f ? 45.0f : 12.0f;
	height = FMath::Max(FMath::FInterpTo(height, wantedHeight, ease, grip), groundTimer <= 0.0f ? wantedHeight - 0.5f : -UE_BIG_NUMBER);
	pitch = FMath::FInterpTo(pitch, wantedPitch, ease, grip * 0.6f);
	roll = FMath::FInterpTo(roll, wantedRoll, ease, grip * 0.6f);
	hasSettled = true;
	const float turned = deltaTime > 0.0f ? FRotator::NormalizeAxis(yaw - static_cast<float>(GetActorRotation().Yaw)) / deltaTime : 0.0f;
	steering = FMath::FInterpTo(steering, FMath::Clamp(turned / 45.0f, -1.0f, 1.0f), deltaTime, 5.0f);
	SetActorLocationAndRotation(FVector(here.X, here.Y, height), FRotator(pitch, yaw, roll));
}

void AClubCart::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (isWaiting && checksLeft > 0)
	{
		--checksLeft;
		hasSettled = false;
		groundTimer = 0.0f;
		Settle(0.0f);
	}
	if (route.Num() < 3 || deltaTime <= 0.0f || isWaiting)
	{
		return;
	}
	const float total = lengths.Last();
	float wanted = 0.0f;
	if (isOut)
	{
		// Everybody has to be back in their seat.
		isOut = riders.ContainsByPredicate([](const TWeakObjectPtr<AGuestGolfer>& rider) { return rider.IsValid() && !rider->IsSeated(); });
		waiting = isOut ? 0.0f : 0.7f;
	}
	else if (waiting > 0.0f)
	{
		waiting -= deltaTime;
	}
	else
	{
		float target = stopAt.IsValidIndex(nextStop) ? stopAt[nextStop] : total;
		if (isLoop && !stopAt.IsValidIndex(nextStop))
		{
			target = total + (stopAt.Num() > 0 ? FMath::Max(stopAt[0], 100.0f) : 1.0e6f);   // round and round, never "arrived"
		}
		const float left = target - along;
		if (left < 12.0f)
		{
			speed = 0.0f;
			if (stopAt.IsValidIndex(nextStop))
			{
				if (isLoop)
				{
					waiting = 14.0f;   // somebody always wants something at a tee
				}
				else if (!isHurrying)
				{
					isOut = true;
					for (const TWeakObjectPtr<AGuestGolfer>& rider : riders)
					{
						if (AGuestGolfer* golfer = rider.Get())
						{
							golfer->HopOut(nextStop);
						}
					}
				}
				++nextStop;
			}
			else
			{
				if (homeFrom > total || IsFarFromPlayer(1500.0) || GetGameTimeSinceCreation() > 1200.0f)
				{
					Destroy();   // round the bend and off to the next tee, or back in its bay
				}
				return;
			}
		}
		else
		{
			// Slower round bends, and rolling to a stop.
			const FVector2D now = (PointAt(along + 90.0f) - PointAt(along - 90.0f)).GetSafeNormal();
			const FVector2D soon = (PointAt(along + 420.0f) - PointAt(along + 240.0f)).GetSafeNormal();
			const float bend = static_cast<float>(FMath::Clamp(FVector2D::DotProduct(now, soon), 0.0, 1.0));
			wanted = cartTopSpeed * (isHurrying ? 1.25f : 1.0f) * FMath::Lerp(0.36f, 1.0f, FMath::Square(bend));
			wanted = FMath::Min(wanted, FMath::Sqrt(2.0f * cartBrakes * 0.7f * left) + 12.0f);
			wanted = IsBlocked() ? 0.0f : wanted;
		}
	}
	const bool isBetween = along < outUntil - 3000.0f || (along > homeFrom + 1500.0f && along < total - 3500.0f);
	if (isBetween && wanted > 0.0f && IsFarFromPlayer(9000.0) && !IsOnScreen())
	{
		// Nobody can see it on the way there, so it does not have to take minutes. Never past the player.
		const APawn* player = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		const float leap = FMath::Min(5200.0f * deltaTime, along < outUntil ? outUntil - along : total - along);
		if (!player || FVector2D::DistSquared(PointAt(along + leap + 400.0f), FVector2D(player->GetActorLocation())) > FMath::Square(8500.0))
		{
			along += leap;
		}
	}
	speed = FMath::FInterpConstantTo(speed, wanted, deltaTime, wanted < speed ? cartBrakes * 1.6f : cartPickUp);
	along += speed * deltaTime;
	if (isLoop && along >= total)
	{
		along -= total;
		nextStop = 0;
	}
	Settle(deltaTime);

	for (FMachinePart& part : parts)
	{
		UStaticMeshComponent* mesh = part.mesh.Get();
		if (!mesh)
		{
			continue;
		}
		if (part.kind == EMachinePart::Wheel && part.radius > 0.0f)
		{
			part.angle = FMath::Fmod(part.angle + FMath::RadiansToDegrees(speed / part.radius) * deltaTime, 360.0f);
			mesh->SetRelativeRotation(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(steering * part.steers * 26.0f)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(part.angle)));
		}
	}
	if (UAudioComponent* hum = FindComponentByClass<UAudioComponent>())
	{
		const float share = FMath::Clamp(speed / 1400.0f, 0.0f, 1.0f);
		hum->SetVolumeMultiplier(share > 0.01f ? 0.16f + 0.4f * share : 0.001f);
		hum->SetPitchMultiplier(0.62f + 0.75f * share);
	}
}

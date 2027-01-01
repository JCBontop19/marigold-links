// MowerModelComponent.cpp

#include "World/MowerModelComponent.h"
#include "Systems/PeopleSystem.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "World/PlayerBody.h"
#include "World/RideSubsystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UMowerModelComponent::UMowerModelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMowerModelComponent::BeginPlay()
{
	Super::BeginPlay();

	// The blocks the Blueprint was first built from.
	TArray<UStaticMeshComponent*> blocks;
	GetOwner()->GetComponents(blocks);
	for (UStaticMeshComponent* block : blocks)
	{
		block->SetVisibility(false);
	}

	const UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr)
	{
		machines->onMachineChanged.AddUniqueDynamic(this, &UMowerModelComponent::HandleMachineChanged);
	}
	if (UPeopleSystem* people = gameInstance ? gameInstance->GetSubsystem<UPeopleSystem>() : nullptr)
	{
		// Other clothes, other sleeves.
		people->onManagerChanged.AddWeakLambda(this, [this]()
		{
			for (const FMachinePart& part : parts)
			{
				if (part.kind == EMachinePart::Hands || part.kind == EMachinePart::SteerHands)
				{
					UPeopleSystem::PaintSleeves(part.mesh.Get());
				}
			}
		});
	}
	lastYaw = static_cast<float>(GetOwner()->GetActorRotation().Yaw);
}

FVector UMowerModelComponent::GetStandingLocation() const
{
	return GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * GetReach();
}

void UMowerModelComponent::HandleMachineChanged(EGolfMachine machine)
{
	if (machine == shown)
	{
		const UGameInstance* gameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
		const UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
		const FMachineState state = machines ? machines->GetState(shown) : FMachineState();
		MachineModel::Paint(parts, shown, state.paint, state.pattern);
	}
}

void UMowerModelComponent::ShowMachine(EGolfMachine machine)
{
	MachineModel::Clear(parts);
	shown = machine;
	if (MachineModel::Build(*GetOwner(), *this, machine, true, parts))
	{
		HandleMachineChanged(machine);
		SetShown(!isHidden);
	}
}

void UMowerModelComponent::SetShown(bool shouldShow)
{
	isHidden = !shouldShow;
	for (const FMachinePart& part : parts)
	{
		if (UStaticMeshComponent* mesh = part.mesh.Get())
		{
			mesh->SetVisibility(shouldShow);
		}
	}
}

void UMowerModelComponent::TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction)
{
	Super::TickComponent(deltaTime, tickType, thisTickFunction);
	const UWorld* world = GetWorld();
	const AActor* owner = GetOwner();
	const URideSubsystem* ride = world ? world->GetSubsystem<URideSubsystem>() : nullptr;
	if (!ride || !owner || deltaTime <= 0.0f)
	{
		return;
	}

	if (ride->GetMachineInUse() != shown)
	{
		ShowMachine(ride->GetMachineInUse());
	}
	const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const bool shouldShow = !UGolfAudioSubsystem::IsIndoors(owner->GetActorLocation()) && !(decor && decor->IsBusy());
	if (shouldShow == isHidden)
	{
		SetShown(shouldShow);
	}

	// The attached mower has no velocity of its own, the player moving it does.
	const AActor* driver = owner->GetAttachParentActor() ? owner->GetAttachParentActor() : owner;
	const float forward = static_cast<float>(FVector::DotProduct(driver->GetVelocity(), owner->GetActorForwardVector()));
	const float yaw = static_cast<float>(owner->GetActorRotation().Yaw);
	const float turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(lastYaw, yaw) / deltaTime, -240.0f, 240.0f);
	lastYaw = yaw;
	if (isHidden || parts.Num() == 0)
	{
		return;
	}

	const bool isRideOn = UMachineSystem::IsRideOn(shown);
	const bool hasEngine = shown >= EGolfMachine::WalkBehind && UMachineSystem::IsMower(shown);
	const UGolfAudioSubsystem* audio = world->GetSubsystem<UGolfAudioSubsystem>();
	const float engine = audio && hasEngine ? audio->GetEngineLevel() : 0.0f;

	// It trails a little behind a turn and tips with it. The heavy ones hardly do.
	const float weight = isRideOn ? 0.35f : 1.0f;
	lean = FMath::FInterpTo(lean, turn / 240.0f, deltaTime, 6.0f);
	shakeTime += deltaTime * (isRideOn ? 62.0f : 85.0f);
	const float shake = engine * (isRideOn ? 0.10f : 0.22f);
	const float bump = FMath::Clamp(FMath::Abs(forward) / 600.0f, 0.0f, 1.0f) * 0.35f * weight * FMath::PerlinNoise1D(static_cast<float>(world->GetTimeSeconds()) * 7.0f);
	const FRotator tilt = ride->HasBarn() ? ride->GetGroundTilt() : FRotator::ZeroRotator;
	const float height = ride->HasBarn() ? ride->GetGroundHeight() : 0.0f;
	const float trail = isRideOn ? 0.0f : lean * 6.0f;
	SetRelativeLocationAndRotation(
		FVector(GetReach(), isRideOn ? 0.0 : -lean * 5.0, FMath::Sin(shakeTime) * shake + bump + height),
		FRotator(static_cast<float>(tilt.Pitch) + bump * 0.6f, -trail, static_cast<float>(tilt.Roll) + lean * 2.5f * weight));

	steering = ride->IsRiding() ? ride->GetSteering() : FMath::FInterpTo(steering, turn / 160.0f, deltaTime, 6.0f);
	reelSpeed = FMath::FInterpTo(reelSpeed, shown == EGolfMachine::PushMower ? FMath::Abs(forward) / 13.0f * 90.0f : engine >= 0.7f ? 1500.0f : 0.0f, deltaTime, 5.0f);
	const FVector column = FVector(-0.5, 0.0, 0.86).GetSafeNormal();   // the steering column points up at the driver
	const UGameInstance* gameInstance = world->GetGameInstance();
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	if (USpotLightComponent* lamp = parts[0].lamp.Get())
	{
		const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
		const float minutes = dayCycle ? dayCycle->GetCurrentTimeMinutes() : 720.0f;
		lamp->SetIntensity(minutes < 6.5f * 60.0f || minutes > 19.0f * 60.0f ? 350.0f : 0.0f);
	}
	const UPlayerBodySubsystem* body = world->GetSubsystem<UPlayerBodySubsystem>();
	const bool hasLooseHands = !(body && body->IsOut());   // the character has hands of their own
	for (FMachinePart& part : parts)
	{
		UStaticMeshComponent* mesh = part.mesh.Get();
		if (!mesh)
		{
			continue;
		}
		if (part.kind == EMachinePart::Hands || part.kind == EMachinePart::SteerHands)
		{
			mesh->SetVisibility(hasLooseHands);
		}
		switch (part.kind)
		{
		case EMachinePart::Wheel:
			part.angle = FMath::Fmod(part.angle + FMath::RadiansToDegrees(forward / part.radius) * deltaTime, 360.0f);
			mesh->SetRelativeRotation(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(steering * part.steers * 26.0f)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(part.angle)));
			break;
		case EMachinePart::Reel:
			part.angle = FMath::Fmod(part.angle + reelSpeed * deltaTime, 360.0f);
			mesh->SetRelativeRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(part.angle)));
			break;
		case EMachinePart::Steer:
		case EMachinePart::SteerHands:
			mesh->SetRelativeRotation(FQuat(column, FMath::DegreesToRadians(steering * 30.0f)));
			break;
		case EMachinePart::Load:
			mesh->SetVisibility(garden && garden->GetCompost() > 0);
			break;
		default:
			break;
		}
	}
}

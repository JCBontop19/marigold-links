// MowerModelComponent.cpp

#include "World/MowerModelComponent.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GolfSaveSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	// Where each turning part sits (cm, x forward), from the model files.
	struct FMowerPart
	{
		int32 tier;
		const TCHAR* mesh;
		FVector offset;
		float radius;     // 0 = a reel
	};

	const FMowerPart mowerParts[] =
	{
		{ 0, TEXT("Wheel"), FVector(0.0, -27.5, 13.0), 13.0f },
		{ 0, TEXT("Wheel"), FVector(0.0, 27.5, 13.0), 13.0f },
		{ 0, TEXT("Reel"), FVector(0.0, 0.0, 13.0), 0.0f },

		{ 1, TEXT("Wheel"), FVector(21.0, -30.0, 9.0), 9.0f },
		{ 1, TEXT("Wheel"), FVector(21.0, 30.0, 9.0), 9.0f },
		{ 1, TEXT("WheelB"), FVector(-22.0, -30.5, 12.5), 12.5f },
		{ 1, TEXT("WheelB"), FVector(-22.0, 30.5, 12.5), 12.5f },

		{ 2, TEXT("Wheel"), FVector(24.0, -115.0, 10.0), 10.0f },
		{ 2, TEXT("Wheel"), FVector(24.0, 115.0, 10.0), 10.0f },
		{ 2, TEXT("WheelB"), FVector(-62.0, -50.0, 30.0), 30.0f },
		{ 2, TEXT("WheelB"), FVector(-62.0, 50.0, 30.0), 30.0f },
		{ 2, TEXT("WheelR"), FVector(-166.0, -42.0, 19.0), 19.0f },
		{ 2, TEXT("WheelR"), FVector(-166.0, 42.0, 19.0), 19.0f },

		{ 3, TEXT("Wheel"), FVector(-58.0, -66.0, 34.0), 34.0f },
		{ 3, TEXT("Wheel"), FVector(-58.0, 66.0, 34.0), 34.0f },
		{ 3, TEXT("WheelB"), FVector(-172.0, -58.0, 26.0), 26.0f },
		{ 3, TEXT("WheelB"), FVector(-172.0, 58.0, 26.0), 26.0f },
		{ 3, TEXT("Reel"), FVector(10.0, -100.0, 15.0), 0.0f },
		{ 3, TEXT("Reel"), FVector(10.0, 0.0, 15.0), 0.0f },
		{ 3, TEXT("Reel"), FVector(10.0, 100.0, 15.0), 0.0f },
		{ 3, TEXT("Reel"), FVector(-116.0, -52.0, 15.0), 0.0f },
		{ 3, TEXT("Reel"), FVector(-116.0, 52.0, 15.0), 0.0f },
	};
}

UMowerModelComponent::UMowerModelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMowerModelComponent::BeginPlay()
{
	Super::BeginPlay();

	const UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
	{
		course->onEquipmentTierChanged.AddDynamic(this, &UMowerModelComponent::HandleTierChanged);
	}
	if (UGolfSaveSubsystem* saves = gameInstance ? gameInstance->GetSubsystem<UGolfSaveSubsystem>() : nullptr)
	{
		saves->onGameLoaded.AddDynamic(this, &UMowerModelComponent::HandleGameLoaded);
	}
	lastYaw = static_cast<float>(GetOwner()->GetActorRotation().Yaw);
	HandleGameLoaded();
}

void UMowerModelComponent::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	const UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
	{
		course->onEquipmentTierChanged.RemoveAll(this);
	}
	if (UGolfSaveSubsystem* saves = gameInstance ? gameInstance->GetSubsystem<UGolfSaveSubsystem>() : nullptr)
	{
		saves->onGameLoaded.RemoveAll(this);
	}
	Super::EndPlay(endPlayReason);
}

void UMowerModelComponent::HandleTierChanged(int32 newTier)
{
	BuildModel(newTier);
}

void UMowerModelComponent::HandleGameLoaded()
{
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	BuildModel(course ? course->GetOwnedEquipmentTier() : 0);
}

UStaticMeshComponent* UMowerModelComponent::AddPart(const FString& meshName, const FVector& offset)
{
	UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Mower/%s.%s"), *meshName, *meshName), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* part = NewObject<UStaticMeshComponent>(GetOwner());
	part->SetStaticMesh(mesh);
	part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	part->SetCanEverAffectNavigation(false);
	part->SetupAttachment(this);
	part->SetRelativeLocation(offset);
	part->RegisterComponent();
	part->SetVisibility(isShown);
	parts.Add(part);
	return part;
}

void UMowerModelComponent::BuildModel(int32 tier)
{
	tier = FMath::Clamp(tier, 0, 3);
	if (tier == shownTier)
	{
		return;
	}

	// The new model first: if its mesh is missing, whatever is there stays.
	TArray<TObjectPtr<UStaticMeshComponent>> oldParts = parts;
	parts.Reset();
	if (!AddPart(FString::Printf(TEXT("SM_Mower%d"), tier), FVector::ZeroVector))
	{
		parts = oldParts;
		return;
	}
	for (UStaticMeshComponent* part : oldParts)
	{
		if (part)
		{
			part->DestroyComponent();
		}
	}
	spinners.Reset();
	shownTier = tier;
	for (const FMowerPart& entry : mowerParts)
	{
		if (entry.tier != tier)
		{
			continue;
		}
		if (UStaticMeshComponent* part = AddPart(FString::Printf(TEXT("SM_Mower%d_%s"), tier, entry.mesh), entry.offset))
		{
			FSpinner spinner;
			spinner.part = part;
			spinner.radius = entry.radius;
			spinner.isReel = entry.radius <= 0.0f;
			spinners.Add(spinner);
		}
	}

	// The blocks the Blueprint was first built from.
	TArray<UStaticMeshComponent*> meshes;
	GetOwner()->GetComponents(meshes);
	for (UStaticMeshComponent* mesh : meshes)
	{
		if (!parts.Contains(mesh))
		{
			mesh->SetVisibility(false);
		}
	}
}

void UMowerModelComponent::TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction)
{
	Super::TickComponent(deltaTime, tickType, thisTickFunction);
	const UWorld* world = GetWorld();
	const AActor* owner = GetOwner();
	if (!world || !owner || deltaTime <= 0.0f)
	{
		return;
	}

	const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const bool shouldShow = !UGolfAudioSubsystem::IsIndoors(owner->GetActorLocation()) && !(decor && decor->IsBusy());
	if (shouldShow != isShown)
	{
		isShown = shouldShow;
		for (UStaticMeshComponent* part : parts)
		{
			if (part)
			{
				part->SetVisibility(isShown);
			}
		}
	}

	// The attached mower has no velocity of its own, the player pushing it does.
	const AActor* driver = owner->GetAttachParentActor() ? owner->GetAttachParentActor() : owner;
	const float forward = static_cast<float>(FVector::DotProduct(driver->GetVelocity(), owner->GetActorForwardVector()));
	const float yaw = static_cast<float>(owner->GetActorRotation().Yaw);
	const float turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(lastYaw, yaw) / deltaTime, -240.0f, 240.0f);
	lastYaw = yaw;
	if (!isShown)
	{
		return;
	}

	const UGolfAudioSubsystem* audio = world->GetSubsystem<UGolfAudioSubsystem>();
	const float engine = audio ? audio->GetEngineLevel() : 0.0f;

	// It trails a little behind a turn and tips with it. The heavy ones hardly do.
	const float weight = shownTier >= 2 ? 0.35f : 1.0f;
	lean = FMath::FInterpTo(lean, turn / 240.0f, deltaTime, 6.0f);
	shakeTime += deltaTime * (shownTier >= 2 ? 62.0f : 85.0f);
	const float shake = shownTier > 0 ? engine * (shownTier >= 2 ? 0.10f : 0.22f) : 0.0f;
	const float bump = FMath::Clamp(FMath::Abs(forward) / 600.0f, 0.0f, 1.0f) * 0.35f * weight * FMath::PerlinNoise1D(static_cast<float>(world->GetTimeSeconds()) * 7.0f);
	// The two you push sit a little further out, so the handle is in view at arm's length.
	SetRelativeLocationAndRotation(
		FVector(shownTier < 2 ? 28.0f : 0.0f, -lean * 5.0f * weight, FMath::Sin(shakeTime) * shake + bump),
		FRotator(bump * 0.6f, -lean * 6.0f * weight, lean * 2.5f * weight));

	reelSpeed = FMath::FInterpTo(reelSpeed, shownTier == 0 ? FMath::Abs(forward) / 13.0f * 90.0f : engine >= 0.7f ? 1500.0f : 0.0f, deltaTime, 5.0f);
	for (FSpinner& spinner : spinners)
	{
		if (UStaticMeshComponent* part = spinner.part.Get())
		{
			const float degrees = spinner.isReel ? reelSpeed * deltaTime : FMath::RadiansToDegrees(forward / spinner.radius) * deltaTime;
			spinner.angle = FMath::Fmod(spinner.angle + degrees, 360.0f);
			part->SetRelativeRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(spinner.angle)));
		}
	}
}

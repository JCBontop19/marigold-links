// HoleBlooms.cpp

#include "World/HoleBlooms.h"
#include "Systems/CourseManager.h"
#include "Systems/CourseShapeRenderer.h"
#include "Systems/HoleCoverageZone.h"
#include "Systems/MachineSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LandscapeProxy.h"

AHoleBlooms::AHoleBlooms()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 2.0f;
	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	root->SetMobility(EComponentMobility::Static);
	SetRootComponent(root);
}

void AHoleBlooms::OnConstruction(const FTransform& transform)
{
	Super::OnConstruction(transform);
	Build();
}

void AHoleBlooms::BeginPlay()
{
	Super::BeginPlay();
	if (parts.Num() == 0)
	{
		Build();
	}
	ShowStages(0);
	Tick(0.0f);
}

void AHoleBlooms::Build()
{
	for (UInstancedStaticMeshComponent* part : parts)
	{
		if (part)
		{
			part->DestroyComponent();
		}
	}
	parts.Reset();
	partStages.Reset();

	for (const FBloomSet& set : sets)
	{
		if (!set.mesh || set.places.Num() == 0)
		{
			continue;
		}
		UInstancedStaticMeshComponent* part = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		part->SetMobility(EComponentMobility::Static);
		part->SetStaticMesh(set.mesh);
		part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		part->SetCanEverAffectNavigation(false);
		part->SetCullDistances(set.cullDistance * 3 / 4, set.cullDistance);
		part->SetupAttachment(GetRootComponent());
		part->RegisterComponent();
		part->AddInstances(set.places, false, true);
		parts.Add(part);
		partStages.Add(FMath::Clamp(set.stage, 0, 2));
	}
	stagesShown = 3;
}

void AHoleBlooms::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	if (!course)
	{
		return;
	}
	// Behind the main menu the course is at its best.
	const bool isMenu = GetWorld()->GetMapName().Contains(TEXT("MainMenu"));
	const float condition = isMenu || course->IsRestored(holeNumber) ? 1.0f : course->GetHoleCondition(holeNumber);
	int32 wanted = 0;
	for (int32 stage = 0; stage < 3; ++stage)
	{
		const float needed = stageCondition[stage] - (stagesShown > stage ? stageSlack : 0.0f);
		wanted += condition >= needed ? 1 : 0;
	}
	if (wanted != stagesShown)
	{
		ShowStages(wanted);
	}
}

void AHoleBlooms::ShowStages(int32 count)
{
	stagesShown = count;
	for (int32 i = 0; i < parts.Num(); ++i)
	{
		if (parts[i])
		{
			parts[i]->SetVisibility(partStages[i] < count);
		}
	}
}

bool AHoleBlooms::FindFlower(const FVector& around, float reachCm, FVector& outPlace) const
{
	// A few random tries are enough: when there is little in bloom, butterflies are rare too.
	for (int32 attempt = 0; attempt < 12; ++attempt)
	{
		const UInstancedStaticMeshComponent* part = parts.Num() > 0 ? parts[FMath::RandHelper(parts.Num())].Get() : nullptr;
		FTransform place;
		if (part && part->IsVisible() && part->GetInstanceCount() > 0 && part->GetInstanceTransform(FMath::RandHelper(part->GetInstanceCount()), place, true)
			&& FVector::DistSquared2D(place.GetLocation(), around) < FMath::Square(reachCm))
		{
			outPlace = place.GetLocation();
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------- Parts that come with an upgrade

bool UUpgradePartsSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UUpgradePartsSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	timer -= deltaTime;
	if (timer > 0.0f)
	{
		return;
	}
	timer = 0.5f;

	UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	if (!machines || machines->GetUpgradeCount() == lastOwned)
	{
		return;
	}
	lastOwned = machines->GetUpgradeCount();

	bool hasShapes = false;
	for (TActorIterator<AActor> it(world); it; ++it)
	{
		const bool isPart = it->Tags.ContainsByPredicate([](const FName& tag) { return tag.ToString().StartsWith(TEXT("Upgrade.")) || tag.ToString().StartsWith(TEXT("Until.")); });
		if (!isPart)
		{
			continue;
		}
		const bool isShown = IsPartShown(**it);
		if (it->IsA<AHoleCoverageZone>())
		{
			// Mowed ground: its shape is drawn again, and the long grass stays off it.
			hasShapes = true;
			ALandscapeProxy::RemoveExclusionBox(*it);
			if (isShown)
			{
				FVector2D center, half;
				float yaw = 0.0f, radius = 0.0f;
				FLinearColor channel;
				CastChecked<AHoleCoverageZone>(*it)->GetShapeParams(center, half, yaw, radius, channel);
				const FVector place(center.X, center.Y, it->GetActorLocation().Z);
				const FVector reach = FRotator(0.0f, yaw, 0.0f).RotateVector(FVector(half.X, half.Y, 0.0)).GetAbs();
				const double side = FMath::Min(half.X, half.Y) >= FMath::Max(half.X, half.Y) * 0.6 ? 0.86 : 1.0;   // round ones a little inside
				ALandscapeProxy::AddExclusionBox(*it, FBox(place - FVector(reach.X * side, reach.Y * side, 1500.0), place + FVector(reach.X * side, reach.Y * side, 1500.0)));
			}
			continue;
		}
		it->SetActorHiddenInGame(!isShown);
		it->SetActorEnableCollision(isShown);
		if (it->ActorHasTag(TEXT("ClearGrass")))
		{
			// No blades through the floor. A target point clears a square of its own scale, in meters each way.
			ALandscapeProxy::RemoveExclusionBox(*it);
			if (isShown)
			{
				const UStaticMeshComponent* mesh = it->FindComponentByClass<UStaticMeshComponent>();
				const FVector reach = mesh ? mesh->Bounds.BoxExtent : it->GetActorScale3D() * 100.0;
				const FVector middle = mesh ? mesh->Bounds.Origin : it->GetActorLocation();
				ALandscapeProxy::AddExclusionBox(*it, FBox(middle - FVector(reach.X, reach.Y, 1500.0), middle + FVector(reach.X, reach.Y, 1500.0)));
			}
		}
	}
	if (hasShapes)
	{
		FCourseShapeRenderer::RequestRebuild(world);
	}
}

bool UUpgradePartsSubsystem::IsPartShown(const AActor& actor)
{
	const UGameInstance* gameInstance = actor.GetGameInstance();
	const UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	if (!machines)
	{
		return true;   // in the editor everything is there
	}
	for (const FName& tag : actor.Tags)
	{
		const FString text = tag.ToString();
		const bool comes = text.StartsWith(TEXT("Upgrade."));
		if ((comes || text.StartsWith(TEXT("Until."))) && machines->HasUpgrade(*text.RightChop(comes ? 8 : 6)) != comes)
		{
			return false;
		}
	}
	return true;
}

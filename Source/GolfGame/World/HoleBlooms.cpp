// HoleBlooms.cpp

#include "World/HoleBlooms.h"
#include "Systems/CourseManager.h"
#include "Systems/MachineSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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
	const float condition = course->IsRestored(holeNumber) ? 1.0f : course->GetHoleCondition(holeNumber);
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

	for (TActorIterator<AActor> it(world); it; ++it)
	{
		for (const FName& tag : it->Tags)
		{
			const FString text = tag.ToString();
			const bool comes = text.StartsWith(TEXT("Upgrade."));
			if (!comes && !text.StartsWith(TEXT("Until.")))
			{
				continue;
			}
			const bool isShown = machines->HasUpgrade(*text.RightChop(comes ? 8 : 6)) == comes;
			it->SetActorHiddenInGame(!isShown);
			it->SetActorEnableCollision(isShown);
		}
	}
}

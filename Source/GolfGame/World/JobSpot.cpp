// JobSpot.cpp

#include "World/JobSpot.h"
#include "Systems/HoleCoverageZone.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "World/GuestGolfer.h"
#include "World/RideSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/TextRenderComponent.h"
#include "Data/GolfData.h"
#include "Engine/TextRenderActor.h"
#include "Internationalization/Regex.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/GolfPrefs.h"
#include "EngineUtils.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"

namespace
{
	UCourseJobsSystem* GetJobs(const AActor* actor)
	{
		const UGameInstance* gameInstance = actor ? actor->GetGameInstance() : nullptr;
		return gameInstance ? gameInstance->GetSubsystem<UCourseJobsSystem>() : nullptr;
	}

	UMachineSystem* GetMachines(const AActor* actor)
	{
		const UGameInstance* gameInstance = actor ? actor->GetGameInstance() : nullptr;
		return gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	}
}

// ---------------------------------------------------------------- Spot

AJobSpot::AJobSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	mesh->SetupAttachment(GetRootComponent());
	mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mesh->SetCanEverAffectNavigation(false);

	// Answers the look trace only, so it never stops the player or a mower.
	interactBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	interactBox->SetupAttachment(GetRootComponent());
	interactBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	interactBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	interactBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void AJobSpot::Setup(const FCourseJob& job)
{
	jobId = job.id;
	kind = job.kind;
	static const TCHAR* names[] = { TEXT("SM_Divot"), TEXT("SM_BallMark"), TEXT("SM_LostBall"), TEXT("SM_Litter"), nullptr };
	if (const TCHAR* name = names[static_cast<int32>(kind)])
	{
		const FString path = kind == ECourseJob::Litter ? FString::Printf(TEXT("%s%d"), name, job.id % 3) : FString(name);
		mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Jobs/%s.%s"), *path, *path), nullptr, LOAD_NoWarn | LOAD_Quiet));
		interactBox->SetBoxExtent(FVector(38.0, 38.0, 24.0));
		interactBox->SetRelativeLocation(FVector(0.0, 0.0, 16.0));
	}
	else
	{
		interactBox->SetBoxExtent(FVector(24.0, 24.0, 115.0));   // the whole flagstick
		interactBox->SetRelativeLocation(FVector(0.0, 0.0, 115.0));
	}
}

bool AJobSpot::CanInteract_Implementation(APawn* interactor) const
{
	const UCourseJobsSystem* jobs = GetJobs(this);
	return jobs && jobs->FindJob(jobId) && (kind != ECourseJob::Litter || jobs->GetCarriedLitter() < jobs->GetLitterRoom());
}

FText AJobSpot::GetInteractPrompt_Implementation(APawn* interactor) const
{
	switch (kind)
	{
	case ECourseJob::Divot:    return NSLOCTEXT("Jobs", "Divot", "Press E to fill the divot");
	case ECourseJob::BallMark: return NSLOCTEXT("Jobs", "BallMark", "Press E to fix the ball mark");
	case ECourseJob::LostBall: return NSLOCTEXT("Jobs", "Ball", "Press E to pick up the lost ball");
	case ECourseJob::Cup:      return NSLOCTEXT("Jobs", "Cup", "Press E to move the cup to fresh grass");
	default:                   return CanInteract_Implementation(interactor) ? NSLOCTEXT("Jobs", "Litter", "Press E to pick up the litter")
		: NSLOCTEXT("Jobs", "LitterFull", "Your hands are full. Empty them at a bin");
	}
}

void AJobSpot::Interact_Implementation(APawn* interactor)
{
	UCourseJobsSystem* jobs = GetJobs(this);
	const ECourseJob done = kind;   // this actor goes away with the job
	const UObject* world = GetWorld();
	if (jobs && jobs->DoJob(jobId))
	{
		URideSubsystem::ShowTool(world, TEXT("Grab"));
		UGolfAudioSubsystem::Play(world, done == ECourseJob::Divot || done == ECourseJob::Cup ? TEXT("plant_flowers")
			: done == ECourseJob::LostBall ? TEXT("golf_putt") : TEXT("pull_weed"), 0.6f);
	}
}

// ---------------------------------------------------------------- Station

static bool HasCompostRoom(const UObject* context)
{
	const UWorld* world = context->GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	return garden && garden->GetCompost() < garden->GetCompostRoom();
}

void AJobStation::RefreshTee()
{
	const UCourseJobsSystem* jobs = GetJobs(this);
	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const bool isDressed = jobs && jobs->IsTeeDressed(holeNumber);
	const bool isShown = isDressed || (course && course->IsHoleUnlocked(holeNumber) && course->GetRestoredCount() >= UCourseJobsSystem::teeRestored);
	const TCHAR* name = isDressed ? TEXT("SM_TeeFlowers") : TEXT("SM_TeePeg");
	mesh->SetMobility(EComponentMobility::Movable);
	mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Jobs/%s.%s"), name, name), nullptr, LOAD_NoWarn | LOAD_Quiet));
	SetActorHiddenInGame(!isShown);
	SetActorEnableCollision(isShown);
}

AJobStation::AJobStation()
{
	PrimaryActorTick.bCanEverTick = false;
	mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(mesh);
}

void AJobStation::SetupPin(int32 inHoleNumber)
{
	kind = EJobStation::Pin;
	holeNumber = inHoleNumber;
	mesh->SetMobility(EComponentMobility::Movable);
	mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UBoxComponent* box = NewObject<UBoxComponent>(this);
	box->SetupAttachment(mesh);
	box->SetBoxExtent(FVector(24.0, 24.0, 115.0));
	box->SetRelativeLocation(FVector(0.0, 0.0, 115.0));
	box->SetCollisionResponseToAllChannels(ECR_Ignore);
	box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	box->RegisterComponent();
}

bool AJobStation::CanInteract_Implementation(APawn* interactor) const
{
	const UCourseJobsSystem* jobs = GetJobs(this);
	const UMachineSystem* machines = GetMachines(this);
	if (!jobs || !machines)
	{
		return false;
	}
	switch (kind)
	{
	case EJobStation::Bin:        return jobs->GetCarriedLitter() > 0;
	case EJobStation::CompostBin: return jobs->GetClippings() > 0 && HasCompostRoom(this);
	case EJobStation::Tee:        return !jobs->IsTeeDressed(holeNumber);
	case EJobStation::FuelCan:    return machines->GetFuelCost() > 0;
	case EJobStation::Pin:        return true;
	default:                      return jobs->GetSharpness() < 0.99f;
	}
}

FText AJobStation::GetInteractPrompt_Implementation(APawn* interactor) const
{
	const UCourseJobsSystem* jobs = GetJobs(this);
	const UMachineSystem* machines = GetMachines(this);
	if (!jobs || !machines)
	{
		return FText::GetEmpty();
	}
	const bool canUse = CanInteract_Implementation(interactor);
	switch (kind)
	{
	case EJobStation::Bin:
		return canUse ? FText::Format(NSLOCTEXT("Jobs", "Empty", "Press E to empty your hands ({0} pieces)"), jobs->GetCarriedLitter())
			: NSLOCTEXT("Jobs", "Bin", "Litter goes in here");
	case EJobStation::CompostBin:
		return canUse ? FText::Format(NSLOCTEXT("Jobs", "Clippings", "Press E to take {0} compost from the grass clippings"), jobs->GetClippings())
			: !HasCompostRoom(this) ? FText::Format(NSLOCTEXT("Jobs", "BinsFull", "The compost bins are full ({0}). Use some, or build a bigger barn"), machines->GetCompostRoom())
			: NSLOCTEXT("Jobs", "NoClippings", "Compost bin. Mowed grass fills it overnight");
	case EJobStation::Tee:
		return canUse ? FText::Format(NSLOCTEXT("Jobs", "DressTee", "Press E to put flowers at this tee (${0}). Golfers like it"), UCourseJobsSystem::teePrice) : FText::GetEmpty();
	case EJobStation::Pin:
	{
		if (jobs->FindCupJob(holeNumber))
		{
			return NSLOCTEXT("Jobs", "Cup", "Press E to move the cup to fresh grass");
		}
		const int32 pin = jobs->GetPin(holeNumber);
		return FText::Format(NSLOCTEXT("Jobs", "Pin", "Press E to move the pin to {0} spot"),
			pin == 0 ? NSLOCTEXT("Jobs", "ToMedium", "a medium") : pin == 1 ? NSLOCTEXT("Jobs", "ToHard", "a hard") : NSLOCTEXT("Jobs", "ToEasy", "an easy"));
	}
	case EJobStation::FuelCan:
		return canUse ? FText::Format(NSLOCTEXT("Jobs", "Fuel", "Press E to fill every tank (${0})"), machines->GetFuelCost())
			: NSLOCTEXT("Jobs", "FuelFull", "Every tank is full");
	default:
		return canUse ? FText::Format(NSLOCTEXT("Jobs", "Sharpen", "Press E to sharpen the blades ({0}% sharp)"), FMath::RoundToInt(jobs->GetSharpness() * 100.0f))
			: NSLOCTEXT("Jobs", "Sharp", "The blades are sharp");
	}
}

void AJobStation::Interact_Implementation(APawn* interactor)
{
	UCourseJobsSystem* jobs = GetJobs(this);
	UMachineSystem* machines = GetMachines(this);
	if (!jobs || !machines)
	{
		return;
	}
	const TCHAR* sound = TEXT("pull_weed");
	bool isDone = false;
	switch (kind)
	{
	case EJobStation::Bin:        isDone = jobs->EmptyLitter(); break;
	case EJobStation::CompostBin: isDone = jobs->TakeClippings(); sound = TEXT("plant_flowers"); break;
	case EJobStation::Tee:        isDone = jobs->DressTee(holeNumber); sound = TEXT("plant_flowers"); break;
	case EJobStation::FuelCan:    isDone = machines->FillTanks(); sound = TEXT("clean_water"); break;
	case EJobStation::Pin:
		sound = TEXT("plant_flowers");
		if (const FCourseJob* cup = jobs->FindCupJob(holeNumber))
		{
			isDone = jobs->DoJob(cup->id);
		}
		else
		{
			jobs->SetPin(holeNumber, (jobs->GetPin(holeNumber) + 1) % UCourseJobsSystem::pinCount);
			isDone = true;
		}
		break;
	default:                      isDone = jobs->SharpenBlades(); sound = TEXT("rake_sand"); break;
	}
	if (isDone)
	{
		URideSubsystem::ShowTool(this, TEXT("Grab"));
		UGolfAudioSubsystem::Play(this, sound, 0.7f);
	}
}

// ---------------------------------------------------------------- Subsystem

bool UJobSpotSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UJobSpotSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	UGameInstance* gameInstance = inWorld.GetGameInstance();
	UCourseJobsSystem* jobs = gameInstance ? gameInstance->GetSubsystem<UCourseJobsSystem>() : nullptr;
	if (!jobs || !inWorld.GetMapName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}

	// The flag of a hole is the one standing on its green.
	TArray<AActor*> flagActors;
	for (TActorIterator<AActor> it(&inWorld); it; ++it)
	{
		if (it->ActorHasTag(TEXT("Flagstick")))
		{
			flagActors.Add(*it);
		}
	}
	for (TActorIterator<AHoleCoverageZone> it(&inWorld); it; ++it)
	{
		if (it->stat != EConditionStat::Green || it->holeNumber < 1 || it->ActorHasTag(TEXT("GreenPart")))
		{
			continue;
		}
		for (AActor* actor : flagActors)
		{
			if (FVector::DistSquared2D(actor->GetActorLocation(), it->GetActorLocation()) < FMath::Square(900.0))
			{
				FFlag& flag = flags.Add_GetRef({ it->holeNumber, actor, actor->GetActorLocation() });
				if (AJobStation* station = inWorld.SpawnActor<AJobStation>(flag.start, FRotator::ZeroRotator))
				{
					station->SetupPin(flag.holeNumber);
					flag.station = station;
				}
				break;
			}
		}
	}
	for (TActorIterator<AJobStation> it(&inWorld); it; ++it)
	{
		if (it->kind == EJobStation::Tee)
		{
			tees.Add(*it);
		}
	}
	for (TActorIterator<ATextRenderActor> it(&inWorld); it; ++it)
	{
		signs.Add(*it, it->GetTextRender()->Text.ToString());
	}
	for (TActorIterator<AActor> it(&inWorld); it; ++it)
	{
		UStaticMeshComponent* board = it->FindComponentByClass<UStaticMeshComponent>();
		const FString shape = board && board->GetStaticMesh() ? board->GetStaticMesh()->GetName() : FString();
		if (shape == TEXT("SM_TeeMap") || shape == TEXT("SM_CourseMap"))
		{
			for (int32 slot = 0; slot < board->GetNumMaterials(); ++slot)
			{
				float unused = 0.0f;
				if (board->GetMaterial(slot) && board->GetMaterial(slot)->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Meters")), unused))
				{
					maps.Add(board->CreateDynamicMaterialInstance(slot));
				}
			}
		}
	}
	unitsHandle = FGolfPrefs::Get().onUnitsChanged.AddUObject(this, &UJobSpotSubsystem::RefreshSigns);
	if (UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>())
	{
		namesHandle = course->onNamesChanged.AddUObject(this, &UJobSpotSubsystem::RefreshSigns);
	}
	jobs->onJobsChanged.AddDynamic(this, &UJobSpotSubsystem::HandleJobsChanged);
	jobs->HandleCourseReady();
	RefreshSigns();
}

void UJobSpotSubsystem::Deinitialize()
{
	FGolfPrefs::Get().onUnitsChanged.Remove(unitsHandle);
	const UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
	{
		course->onNamesChanged.Remove(namesHandle);
	}
	if (UCourseJobsSystem* jobs = gameInstance ? gameInstance->GetSubsystem<UCourseJobsSystem>() : nullptr)
	{
		jobs->onJobsChanged.RemoveDynamic(this, &UJobSpotSubsystem::HandleJobsChanged);
	}
	Super::Deinitialize();
}

// The signs are written in meters in the level. Players see yards unless they asked for meters.
static FString InPlayersUnits(const FString& words)
{
	if (FGolfPrefs::Get().useMeters)
	{
		return words;
	}
	FRegexMatcher found(FRegexPattern(TEXT("(\\d+) m\\b")), words);
	if (!found.FindNext())
	{
		return words;
	}
	const int32 yards = FMath::RoundToInt32(FCString::Atof(*found.GetCaptureGroup(1)) * 1.09361f);
	return words.Left(found.GetMatchBeginning()) + FString::Printf(TEXT("%d yd"), yards) + words.Mid(found.GetMatchEnding());
}

void UJobSpotSubsystem::RefreshSigns()
{
	// The maps on the tee signs and on the office wall have both versions in their material.
	for (const TWeakObjectPtr<UMaterialInstanceDynamic>& map : maps)
	{
		if (map.IsValid())
		{
			map->SetScalarParameterValue(TEXT("Meters"), FGolfPrefs::Get().useMeters ? 1.0f : 0.0f);
		}
	}
	const UCourseManager* course = GetWorld()->GetGameInstance()->GetSubsystem<UCourseManager>();
	for (const TPair<TWeakObjectPtr<ATextRenderActor>, FString>& sign : signs)
	{
		if (!sign.Key.IsValid() || !course)
		{
			continue;
		}
		FString words = InPlayersUnits(sign.Value);
		for (const UHoleData* hole : course->GetAllHoleData())
		{
			if (hole && !hole->displayName.IsEmpty())
			{
				words.ReplaceInline(*hole->displayName.ToString(), *course->GetHoleName(hole->holeNumber), ESearchCase::IgnoreCase);
			}
		}
		// Long names get smaller letters so they stay on the board.
		constexpr float letterSize = 17.0f;
		constexpr float boardWidth = 150.0f;
		UTextRenderComponent* letters = sign.Key->GetTextRender();
		letters->SetWorldSize(letterSize);
		letters->SetText(FText::FromString(words));
		const float width = letters->GetTextLocalSize().Y;
		if (width > boardWidth)
		{
			letters->SetWorldSize(letterSize * boardWidth / width);
		}
	}
}

void UJobSpotSubsystem::PlaceFlags(const UCourseJobsSystem& system)
{
	// A fresh cup is cut a step or two from the old one, in the part of the green the pin stands in.
	static const FVector2D places[UCourseJobsSystem::cupSpots] = { FVector2D(0.0, 0.0), FVector2D(85.0, 40.0), FVector2D(-65.0, 75.0), FVector2D(30.0, -95.0) };
	static const TCHAR* colors[UCourseJobsSystem::pinCount] = { TEXT("Red"), TEXT("Cream"), TEXT("Gold") };
	const UCourseManager* course = GetWorld()->GetGameInstance()->GetSubsystem<UCourseManager>();
	for (const FFlag& flag : flags)
	{
		AActor* actor = flag.actor.Get();
		if (!actor)
		{
			continue;
		}
		const FVector2D offset = places[system.GetCupSpot(flag.holeNumber)];
		const int32 pin = system.GetPin(flag.holeNumber);
		const UHoleData* hole = course ? course->GetHoleData(flag.holeNumber) : nullptr;
		FVector spot = flag.start;
		if (hole && hole->pins.IsValidIndex(pin))
		{
			spot.X = hole->pins[pin].X;
			spot.Y = hole->pins[pin].Y;
		}
		spot += FVector(offset.X, offset.Y, 0.0);
		float z = 0.0f;
		if (AGuestGolfer::FindGround(GetWorld(), spot, z))
		{
			spot.Z = z;
		}
		actor->SetActorLocation(spot);
		if (AJobStation* station = flag.station.Get())
		{
			station->SetActorLocation(spot);
		}
		if (UStaticMeshComponent* stick = actor->FindComponentByClass<UStaticMeshComponent>())
		{
			const int32 cloth = stick->GetMaterialIndex(TEXT("Flag"));
			const FString path = FString::Printf(TEXT("/Game/Models/Props/MI_Flag_%s.MI_Flag_%s"), colors[pin], colors[pin]);
			if (cloth != INDEX_NONE)
			{
				stick->SetMaterial(cloth, LoadObject<UMaterialInterface>(nullptr, *path));
			}
		}
	}
}

void UJobSpotSubsystem::HandleJobsChanged()
{
	UWorld* world = GetWorld();
	const UCourseJobsSystem* system = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UCourseJobsSystem>() : nullptr;
	if (!system)
	{
		return;
	}
	PlaceFlags(*system);
	for (const TWeakObjectPtr<AJobStation>& tee : tees)
	{
		if (tee.IsValid())
		{
			tee->RefreshTee();
		}
	}
	RefreshSigns();   // a loaded game can bring other names

	TSet<int32> shown;
	for (int32 i = spots.Num() - 1; i >= 0; --i)
	{
		AJobSpot* spot = spots[i].Get();
		if (spot && system->FindJob(spot->GetJobId()))
		{
			shown.Add(spot->GetJobId());
			continue;
		}
		if (spot)
		{
			spot->Destroy();
		}
		spots.RemoveAt(i);
	}
	for (const FCourseJob& job : system->GetJobs())
	{
		if (shown.Contains(job.id) || job.kind == ECourseJob::Cup)
		{
			continue;   // the flagstick itself offers the cup job
		}
		const FVector place = job.location;
		FActorSpawnParameters params;
		params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AJobSpot* spot = world->SpawnActor<AJobSpot>(place, FRotator(0.0f, job.yaw, 0.0f), params))
		{
			spot->Setup(job);
			spots.Add(spot);
		}
	}
}

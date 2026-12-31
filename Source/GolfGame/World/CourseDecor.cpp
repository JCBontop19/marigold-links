// CourseDecor.cpp

#include "World/CourseDecor.h"
#include "World/GuestGolfer.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "World/PhotoMode.h"
#include "World/RideSubsystem.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/HoleCoverageZone.h"
#include "Data/GolfSaveGame.h"
#include "UI/DecorPanel.h"
#include "UI/GolfUIManager.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"

const UCourseDecorSystem::FItem UCourseDecorSystem::items[itemCount] =
{
	{ TEXT("Marigold patch"), TEXT("Course/SM_MarigoldPatch"), 25, 1.0f, 70.0f, false, 8, 0 },
	{ TEXT("Round bush"), TEXT("Garden/SM_RoundBush"), 35, 1.0f, 70.0f, false, 12, 0 },
	{ TEXT("Flower pot"), TEXT("Clubhouse/SM_Planter"), 40, 0.8f, 60.0f, false, 14, 1 },
	{ TEXT("Garden lantern"), TEXT("Garden/SM_GardenLantern"), 45, 1.0f, 40.0f, true, 0, 1 },
	{ TEXT("Bench"), TEXT("Course/SM_Bench"), 60, 1.0f, 110.0f, false, 0, 1 },
	{ TEXT("Bird bath"), TEXT("Garden/SM_BirdBath"), 80, 1.0f, 60.0f, false, 0, 1 },
	{ TEXT("Orange tree"), TEXT("Interior/SM_In_F_OrangeTree"), 90, 1.25f, 80.0f, false, 0, 1 },
	{ TEXT("Garden stone"), TEXT("Nature/SM_ShoreStone_C"), 20, 1.0f, 60.0f, false, 0, 0 },
	{ TEXT("Big rock"), TEXT("Nature/SM_Boulder_Mid"), 55, 0.7f, 130.0f, false, 0, 1 },
	{ TEXT("Garden chair"), TEXT("Props/SM_GardenChair"), 65, 1.0f, 60.0f, false, 0, 0, true },
	{ TEXT("Birdhouse"), TEXT("Props/SM_Birdhouse"), 50, 1.0f, 40.0f, false, 0, 1, true },
	{ TEXT("Umbrella table"), TEXT("Props/SM_UmbrellaSet"), 240, 1.0f, 185.0f, false, 0, 2, true }
};

const UCourseDecorSystem::FPaint UCourseDecorSystem::paints[paintCount] =
{
	{ TEXT("red"), TEXT("CF3F2C") }, { TEXT("orange"), TEXT("EDA42A") }, { TEXT("teal"), TEXT("2F8F80") }, { TEXT("blue"), TEXT("3A6FC0") },
	{ TEXT("pink"), TEXT("DC6A94") }, { TEXT("purple"), TEXT("7A55B8") }, { TEXT("green"), TEXT("4F8F3A") }, { TEXT("cream"), TEXT("FDF1D8") }
};

void UCourseDecorSystem::ApplyPaint(UStaticMeshComponent& mesh, int32 color)
{
	const int32 slot = mesh.GetMaterialIndex(TEXT("Paint"));
	const UStaticMesh* shape = mesh.GetStaticMesh();
	if (slot == INDEX_NONE || !shape)
	{
		return;
	}
	mesh.SetMaterial(slot, shape->GetMaterial(slot));   // the ghost has another one on
	if (UMaterialInstanceDynamic* material = mesh.CreateDynamicMaterialInstance(slot))
	{
		material->SetVectorParameterValue(TEXT("Tint"), FLinearColor::FromSRGBColor(FColor::FromHex(paints[FMath::Clamp(color, 0, paintCount - 1)].hex)));
	}
}

static UStaticMesh* LoadItemMesh(int32 item)
{
	const FString path = UCourseDecorSystem::items[item].mesh;
	const FString name = FPaths::GetBaseFilename(path);
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/%s.%s"), *path, *name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

// ---------------------------------------------------------------- What stands where

const FCourseDecor* UCourseDecorSystem::FindPiece(int32 id) const
{
	return pieces.FindByPredicate([id](const FCourseDecor& piece) { return piece.id == id; });
}

bool UCourseDecorSystem::Place(int32 item, const FVector& location, float yaw, bool isFree, bool payCompost, int32 color)
{
	UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	UGardenSystem* garden = GetGameInstance()->GetSubsystem<UGardenSystem>();
	if (item < 0 || item >= itemCount || pieces.Num() >= maxPieces || !course || !garden
		|| (!isFree && !(payCompost ? garden->SpendCompost(items[item].compost) : course->TrySpendCash(items[item].cost))))
	{
		return false;
	}
	FCourseDecor piece;
	piece.id = nextId++;
	piece.item = item;
	piece.location = location;
	piece.yaw = yaw;
	piece.color = color;
	pieces.Add(piece);
	onDecorChanged.Broadcast();
	return true;
}

bool UCourseDecorSystem::CanAfford(int32 item, bool payCompost) const
{
	const UCourseManager* course = GetGameInstance()->GetSubsystem<UCourseManager>();
	const UGardenSystem* garden = GetGameInstance()->GetSubsystem<UGardenSystem>();
	if (item < 0 || item >= itemCount || !course || !garden || !course->GetRestoreReason(items[item].restored).IsEmpty())
	{
		return false;
	}
	return payCompost ? items[item].compost > 0 && garden->GetCompost() >= items[item].compost : course->GetPlayerCash() >= items[item].cost;
}

bool UCourseDecorSystem::Remove(int32 id)
{
	if (pieces.RemoveAll([id](const FCourseDecor& piece) { return piece.id == id; }) == 0)
	{
		return false;
	}
	onDecorChanged.Broadcast();
	return true;
}

float UCourseDecorSystem::GetMood(int32 holeNumber) const
{
	int32 count = 0;
	for (const FCourseDecor& piece : pieces)
	{
		int32 nearest = 0;
		double best = TNumericLimits<double>::Max();
		for (const TPair<int32, FVector>& green : greens)
		{
			const double distance = FVector::DistSquared2D(green.Value, piece.location);
			if (distance < best)
			{
				best = distance;
				nearest = green.Key;
			}
		}
		count += nearest == holeNumber ? 1 : 0;
	}
	return FMath::Min(maxMood, count * moodPerPiece);
}

void UCourseDecorSystem::ResetToNewGame()
{
	pieces.Reset();
	onDecorChanged.Broadcast();
}

void UCourseDecorSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.courseDecor = pieces;
}

void UCourseDecorSystem::ReadFromSave(const UGolfSaveGame& save)
{
	// Clears what stands on the course first: every game counts its pieces from 1.
	pieces.Reset();
	onDecorChanged.Broadcast();
	pieces = save.courseDecor;
	pieces.RemoveAll([](const FCourseDecor& piece) { return piece.item < 0 || piece.item >= itemCount; });
	nextId = 1;
	for (const FCourseDecor& piece : pieces)
	{
		nextId = FMath::Max(nextId, piece.id + 1);
	}
	onDecorChanged.Broadcast();
}

// ---------------------------------------------------------------- One piece

ADecorPiece::ADecorPiece()
{
	PrimaryActorTick.bCanEverTick = false;
	mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	mesh->SetMobility(EComponentMobility::Movable);
	SetRootComponent(mesh);
}

void ADecorPiece::Setup(const FCourseDecor& piece)
{
	pieceId = piece.id;
	const UCourseDecorSystem::FItem& item = UCourseDecorSystem::items[piece.item];
	mesh->SetStaticMesh(LoadItemMesh(piece.item));
	if (item.hasColors)
	{
		UCourseDecorSystem::ApplyPaint(*mesh, piece.color);
	}
	SetActorScale3D(FVector(item.scale));
	if (item.hasLight)
	{
		UPointLightComponent* light = NewObject<UPointLightComponent>(this);
		light->SetupAttachment(mesh);
		light->SetRelativeLocation(FVector(0.0, 0.0, 118.0));
		light->SetIntensityUnits(ELightUnits::Candelas);
		light->SetIntensity(6.0f);
		light->SetAttenuationRadius(700.0f);
		light->SetLightColor(FLinearColor(1.0f, 0.72f, 0.38f));
		light->SetCastShadows(false);
		light->RegisterComponent();
	}
}

bool ADecorPiece::CanInteract_Implementation(APawn* interactor) const
{
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	return !ride || !ride->IsRiding();
}

FText ADecorPiece::GetInteractPrompt_Implementation(APawn* interactor) const
{
	const UCourseDecorSystem* system = GetGameInstance()->GetSubsystem<UCourseDecorSystem>();
	const FCourseDecor* piece = system ? system->FindPiece(pieceId) : nullptr;
	const UCourseDecorSubsystem* world = GetWorld()->GetSubsystem<UCourseDecorSubsystem>();
	return piece && CanInteract_Implementation(interactor) && !(world && world->IsPlacing())
		? FText::Format(NSLOCTEXT("Decor", "Move", "Press E to move the {0}"), FText::FromString(FString(UCourseDecorSystem::items[piece->item].name).ToLower()))
		: FText::GetEmpty();
}

void ADecorPiece::Interact_Implementation(APawn* interactor)
{
	UCourseDecorSubsystem* world = GetWorld()->GetSubsystem<UCourseDecorSubsystem>();
	if (world && !world->IsPlacing())
	{
		world->PickUp(pieceId);
	}
}

// ---------------------------------------------------------------- Placing

bool UCourseDecorSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UCourseDecorSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	UCourseDecorSystem* system = inWorld.GetGameInstance() ? inWorld.GetGameInstance()->GetSubsystem<UCourseDecorSystem>() : nullptr;
	if (!system || !inWorld.GetMapName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	TMap<int32, FVector> greens;
	for (TActorIterator<AHoleCoverageZone> it(&inWorld); it; ++it)
	{
		if (it->stat == EConditionStat::Green && it->holeNumber > 0 && !it->ActorHasTag(TEXT("GreenPart")))
		{
			greens.Add(it->holeNumber, it->GetActorLocation());
		}
	}
	system->SetGreens(greens);
	system->onDecorChanged.AddDynamic(this, &UCourseDecorSubsystem::HandleDecorChanged);
	HandleDecorChanged();
}

void UCourseDecorSubsystem::Deinitialize()
{
	const UWorld* world = GetWorld();
	if (UCourseDecorSystem* system = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UCourseDecorSystem>() : nullptr)
	{
		system->onDecorChanged.RemoveDynamic(this, &UCourseDecorSubsystem::HandleDecorChanged);
	}
	Super::Deinitialize();
}

void UCourseDecorSubsystem::HandleDecorChanged()
{
	const UCourseDecorSystem* system = GetWorld()->GetGameInstance()->GetSubsystem<UCourseDecorSystem>();
	TSet<int32> shown;
	for (int32 i = actors.Num() - 1; i >= 0; --i)
	{
		ADecorPiece* actor = actors[i].Get();
		if (actor && system->FindPiece(actor->GetPieceId()))
		{
			shown.Add(actor->GetPieceId());
			continue;
		}
		if (actor)
		{
			actor->Destroy();
		}
		actors.RemoveAt(i);
	}
	for (const FCourseDecor& piece : system->GetPieces())
	{
		if (!shown.Contains(piece.id))
		{
			FActorSpawnParameters params;
			params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			// The ground may have changed since it was placed.
			FVector place = piece.location;
			float ground = 0.0f;
			if (AGuestGolfer::FindGround(GetWorld(), place, ground) && FMath::Abs(ground - place.Z) > 6.0 && FMath::Abs(ground - place.Z) < 600.0)
			{
				place.Z = ground;
			}
			if (ADecorPiece* actor = GetWorld()->SpawnActor<ADecorPiece>(place, FRotator(0.0f, piece.yaw, 0.0f), params))
			{
				actor->Setup(piece);
				actors.Add(actor);
			}
		}
	}
}

void UCourseDecorSubsystem::StartPlacing(int32 item, bool payCompost)
{
	Stop(true);
	isPayingCompost = payCompost;
	if (item < 0 || item >= UCourseDecorSystem::itemCount)
	{
		return;
	}
	heldItem = item;
	hasSpot = false;
	ghost = GetWorld()->SpawnActor<AStaticMeshActor>();
	if (ghost)
	{
		UStaticMeshComponent* mesh = ghost->GetStaticMeshComponent();
		mesh->SetMobility(EComponentMobility::Movable);
		mesh->SetStaticMesh(LoadItemMesh(item));
		mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		mesh->SetCastShadow(false);
		ghost->SetActorScale3D(FVector(UCourseDecorSystem::items[item].scale));
		ghost->SetActorHiddenInGame(true);
	}
}

void UCourseDecorSubsystem::PickUp(int32 id)
{
	UCourseDecorSystem* system = GetWorld()->GetGameInstance()->GetSubsystem<UCourseDecorSystem>();
	const FCourseDecor* piece = system ? system->FindPiece(id) : nullptr;
	if (!piece)
	{
		return;
	}
	const FCourseDecor from = *piece;
	StartPlacing(from.item);
	system->Remove(id);
	movedFrom = from;
	isMoving = true;
	heldYaw = from.yaw;
	heldColor = from.color;
	UGolfAudioSubsystem::Play(this, TEXT("place_furniture"), 0.5f);
}

void UCourseDecorSubsystem::Stop(bool putBack)
{
	if (ghost)
	{
		ghost->Destroy();
		ghost = nullptr;
	}
	if (putBack && isMoving && heldItem >= 0)
	{
		GetWorld()->GetGameInstance()->GetSubsystem<UCourseDecorSystem>()->Place(movedFrom.item, movedFrom.location, movedFrom.yaw, true, false, movedFrom.color);
	}
	heldItem = -1;
	isMoving = false;
}

void UCourseDecorSubsystem::PutBackHeld()
{
	if (isMoving)
	{
		Stop(true);
	}
}

FText UCourseDecorSubsystem::GetProblem(const FVector& location, const FVector& normal, const AActor* ground, int32 item) const
{
	const float radius = UCourseDecorSystem::items[item].radius;
	if (!ground || !ground->GetClass()->GetName().Contains(TEXT("Landscape")))
	{
		return NSLOCTEXT("Decor", "NotGrass", "It has to stand on the grass");
	}
	if (normal.Z < 0.86)
	{
		return NSLOCTEXT("Decor", "Steep", "Too steep here");
	}
	for (TActorIterator<AHoleCoverageZone> it(GetWorld()); it; ++it)
	{
		const UBoxComponent* box = it->FindComponentByClass<UBoxComponent>();
		if (!box)
		{
			continue;
		}
		const FVector local = box->GetComponentTransform().InverseTransformPositionNoScale(location);
		const FVector half = box->GetScaledBoxExtent();
		// The mowed shapes have round ends, so measure like a rounded box.
		const double corner = FMath::Min(half.X, half.Y);
		const double outX = FMath::Max(0.0, FMath::Abs(local.X) - (half.X - corner));
		const double outY = FMath::Max(0.0, FMath::Abs(local.Y) - (half.Y - corner));
		if (FMath::Sqrt(outX * outX + outY * outY) < corner + radius * 0.6)
		{
			return NSLOCTEXT("Decor", "Fairway", "Fairways, greens and tees stay clear");
		}
	}
	// Paths, bridges, buildings and signs: nothing solid within reach.
	TArray<FOverlapResult> near;
	FCollisionQueryParams query;
	query.AddIgnoredActor(ground);
	query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	GetWorld()->OverlapMultiByObjectType(near, location + FVector(0.0, 0.0, radius * 0.5 + 15.0), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(FVector(radius * 0.8, radius * 0.8, radius * 0.5 + 25.0)), query);
	for (const FOverlapResult& other : near)
	{
		const AActor* actor = other.GetActor();
		if (actor && !actor->GetClass()->GetName().Contains(TEXT("Landscape")) && !actor->IsA<AHoleCoverageZone>() && !actor->GetClass()->GetName().Contains(TEXT("Volume")))
		{
			return NSLOCTEXT("Decor", "Blocked", "Something is in the way");
		}
	}
	for (const TWeakObjectPtr<ADecorPiece>& other : actors)
	{
		if (other.IsValid() && FVector::DistSquared2D(other->GetActorLocation(), location) < FMath::Square(radius + 40.0f))
		{
			return NSLOCTEXT("Decor", "Close", "Too close to the last one");
		}
	}
	return FText::GetEmpty();
}

void UCourseDecorSubsystem::Aim(const APlayerController& controller)
{
	FVector eye;
	FRotator look;
	controller.GetPlayerViewPoint(eye, look);
	FCollisionQueryParams query;
	query.AddIgnoredActor(controller.GetPawn());
	FHitResult hit;
	hasSpot = GetWorld()->LineTraceSingleByObjectType(hit, eye, eye + look.Vector() * 1100.0, FCollisionObjectQueryParams(ECC_WorldStatic), query);
	if (!ghost)
	{
		return;
	}
	ghost->SetActorHiddenInGame(!hasSpot);
	if (!hasSpot)
	{
		problem = NSLOCTEXT("Decor", "Far", "Look at the ground nearby");
		return;
	}
	spot = hit.ImpactPoint;
	problem = GetProblem(spot, hit.ImpactNormal, hit.GetActor(), heldItem);
	ghost->SetActorLocationAndRotation(spot, FRotator(0.0f, heldYaw, 0.0f));
	UStaticMeshComponent* mesh = ghost->GetStaticMeshComponent();
	if (UMaterialInterface* material = LoadObject<UMaterialInterface>(nullptr, problem.IsEmpty() ? TEXT("/Game/Models/Clubhouse/MI_GhostGood.MI_GhostGood") : TEXT("/Game/Models/Clubhouse/MI_GhostBad.MI_GhostBad")))
	{
		for (int32 i = 0; i < mesh->GetNumMaterials(); ++i)
		{
			mesh->SetMaterial(i, material);
		}
	}
	if (UCourseDecorSystem::items[heldItem].hasColors && problem.IsEmpty())
	{
		UCourseDecorSystem::ApplyPaint(*mesh, heldColor);
	}
}

void UCourseDecorSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	const APawn* pawn = controller ? controller->GetPawn() : nullptr;
	if (!pawn || world->IsPaused() || !world->GetName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	const bool isIndoors = UGolfAudioSubsystem::IsIndoors(pawn->GetActorLocation());
	const UClubhouseDecorSubsystem* rooms = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const UPhotoModeSubsystem* photo = world->GetSubsystem<UPhotoModeSubsystem>();
	const bool isBusy = isIndoors || (rooms && rooms->IsBusy()) || (ride && ride->GetMachineInUse() != EGolfMachine::None) || (photo && photo->IsOn());
	if (!IsPlacing())
	{
		if (!isBusy && controller->WasInputKeyJustPressed(EKeys::B))
		{
			if (UGolfUIManager* ui = world->GetGameInstance()->GetSubsystem<UGolfUIManager>())
			{
				ui->ShowPanel(UDecorPanel::StaticClass(), nullptr);
			}
		}
		return;
	}
	if (isBusy || controller->WasInputKeyJustPressed(EKeys::Q) || controller->WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		Stop(true);
		return;
	}
	const float turn = (controller->IsInputKeyDown(EKeys::R) ? 110.0f : 0.0f) * deltaTime;
	heldYaw = FRotator::NormalizeAxis(heldYaw + turn + (controller->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 15.0f : 0.0f) - (controller->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 15.0f : 0.0f));
	if (UCourseDecorSystem::items[heldItem].hasColors && controller->WasInputKeyJustPressed(EKeys::C))
	{
		heldColor = (heldColor + 1) % UCourseDecorSystem::paintCount;
		UGolfAudioSubsystem::Play(this, TEXT("ui_click"), 0.6f);
	}
	Aim(*controller);

	UCourseDecorSystem* system = world->GetGameInstance()->GetSubsystem<UCourseDecorSystem>();
	UCourseManager* course = world->GetGameInstance()->GetSubsystem<UCourseManager>();
	if (isMoving && controller->WasInputKeyJustPressed(EKeys::X) && course)
	{
		course->AddCash(UCourseDecorSystem::items[heldItem].cost / 2);
		Stop(false);
		return;
	}
	if (controller->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		if (hasSpot && problem.IsEmpty() && system && system->Place(heldItem, spot, heldYaw, isMoving, isPayingCompost, heldColor))
		{
			UGolfAudioSubsystem::Play(this, TEXT("place_furniture"), 0.7f);
			if (isMoving || !system->CanAfford(heldItem, isPayingCompost))
			{
				Stop(false);
			}
			// Otherwise stay in hand: flowers rarely come alone.
		}
		else
		{
			UGolfAudioSubsystem::Play(this, TEXT("ui_error"), 0.6f);
		}
	}
}

FText UCourseDecorSubsystem::GetHudPrompt() const
{
	if (!IsPlacing())
	{
		return FText::GetEmpty();
	}
	if (!problem.IsEmpty())
	{
		return problem;
	}
	const UCourseDecorSystem::FItem& item = UCourseDecorSystem::items[heldItem];
	if (item.hasColors)
	{
		const FText color = FText::FromString(UCourseDecorSystem::paints[heldColor].name);
		return isMoving
			? FText::Format(NSLOCTEXT("Decor", "HudMoveColor", "Click to put it down, C for another color ({0}), R to turn, X to sell for ${1}, Q to put it back"), color, item.cost / 2)
			: FText::Format(NSLOCTEXT("Decor", "HudPlaceColor", "{0}, ${1}.  Click to put it down, C for another color ({2}), R to turn, Q to stop"), FText::FromString(item.name), item.cost, color);
	}
	return isMoving
		? FText::Format(NSLOCTEXT("Decor", "HudMove", "Click to put it down, R to turn, X to sell for ${0}, Q to put it back"), item.cost / 2)
		: FText::Format(NSLOCTEXT("Decor", "HudPlace", "{0}, {1}.  Click to put it down, R to turn, Q to stop"), FText::FromString(item.name),
			isPayingCompost ? FText::Format(NSLOCTEXT("Decor", "InCompost", "{0} compost"), item.compost) : FText::Format(NSLOCTEXT("Decor", "InCash", "${0}"), item.cost));
}

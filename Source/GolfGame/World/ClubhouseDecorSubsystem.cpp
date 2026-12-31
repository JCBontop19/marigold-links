// ClubhouseDecorSubsystem.cpp

#include "World/ClubhouseDecorSubsystem.h"
#include "World/FurniturePiece.h"
#include "Data/GolfData.h"
#include "Interaction/InteractionComponent.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GolfSaveSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

bool UClubhouseDecorSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

UClubhouseSystem* UClubhouseDecorSubsystem::GetClubhouse() const
{
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	return gameInstance ? gameInstance->GetSubsystem<UClubhouseSystem>() : nullptr;
}

void UClubhouseDecorSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	if (UClubhouseSystem* clubhouse = GetClubhouse())
	{
		clubhouse->onRoomBuilt.AddDynamic(this, &UClubhouseDecorSubsystem::HandleRoomBuilt);
		clubhouse->onItemPlaced.AddDynamic(this, &UClubhouseDecorSubsystem::HandleItemPlaced);
		clubhouse->onItemRemoved.AddDynamic(this, &UClubhouseDecorSubsystem::HandleItemRemoved);
	}
	UGameInstance* gameInstance = inWorld.GetGameInstance();
	if (UGolfSaveSubsystem* saves = gameInstance ? gameInstance->GetSubsystem<UGolfSaveSubsystem>() : nullptr)
	{
		saves->onGameLoaded.AddDynamic(this, &UClubhouseDecorSubsystem::RebuildAll);
	}
	RebuildAll();
}

void UClubhouseDecorSubsystem::Deinitialize()
{
	if (UClubhouseSystem* clubhouse = GetClubhouse())
	{
		clubhouse->onRoomBuilt.RemoveAll(this);
		clubhouse->onItemPlaced.RemoveAll(this);
		clubhouse->onItemRemoved.RemoveAll(this);
	}
	const UWorld* world = GetWorld();
	UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (UGolfSaveSubsystem* saves = gameInstance ? gameInstance->GetSubsystem<UGolfSaveSubsystem>() : nullptr)
	{
		saves->onGameLoaded.RemoveAll(this);
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------- Showing what is there

void UClubhouseDecorSubsystem::RebuildAll()
{
	// A load replaces everything, so anything in hand belongs to the game that was just left.
	isMoving = false;
	StopHolding();
	Finish();

	for (AFurniturePiece* piece : pieces)
	{
		if (piece)
		{
			piece->Destroy();
		}
	}
	pieces.Reset();

	if (const UClubhouseSystem* clubhouse = GetClubhouse())
	{
		for (const TObjectPtr<URoomData>& room : clubhouse->allRooms)
		{
			if (room)
			{
				for (const FPlacedItem& piece : clubhouse->GetItemsInRoom(room->roomID))
				{
					SpawnPiece(piece);
				}
			}
		}
	}
	ApplyRoomActors();
}

void UClubhouseDecorSubsystem::ApplyRoomActors()
{
	const UClubhouseSystem* clubhouse = GetClubhouse();
	if (!clubhouse)
	{
		return;
	}
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		for (const FName& tag : it->Tags)
		{
			TArray<FString> words;
			tag.ToString().ParseIntoArray(words, TEXT("."));
			if (words.Num() == 3 && words[0] == TEXT("Room"))
			{
				const bool isOpen = clubhouse->IsRoomBuilt(FName(*words[1]));
				const bool shouldShow = isOpen == (words[2] == TEXT("Open"));
				it->SetActorHiddenInGame(!shouldShow);
				it->SetActorEnableCollision(shouldShow);
			}
		}
	}
}

FTransform UClubhouseDecorSubsystem::GetPieceTransform(const FPlacedItem& piece) const
{
	const UClubhouseSystem* clubhouse = GetClubhouse();
	const URoomData* room = clubhouse ? clubhouse->GetRoomData(piece.roomID) : nullptr;
	const FIntPoint size = UClubhouseSystem::GetFootprint(piece.itemData, piece.quarterTurns);
	const FVector offset((piece.gridPosition.X + size.X * 0.5) * URoomData::cellSizeCm, (piece.gridPosition.Y + size.Y * 0.5) * URoomData::cellSizeCm, 0.0);
	return FTransform(FRotator(0.0f, piece.quarterTurns * 90.0f, 0.0f), (room ? room->gridOrigin : FVector::ZeroVector) + offset);
}

void UClubhouseDecorSubsystem::SpawnPiece(const FPlacedItem& piece)
{
	if (!piece.itemData || !piece.itemData->mesh)
	{
		return;
	}
	if (AFurniturePiece* actor = GetWorld()->SpawnActor<AFurniturePiece>(AFurniturePiece::StaticClass(), GetPieceTransform(piece)))
	{
		actor->Setup(piece);
		pieces.Add(actor);
	}
}

void UClubhouseDecorSubsystem::HandleRoomBuilt(FName roomID)
{
	ApplyRoomActors();
}

void UClubhouseDecorSubsystem::HandleItemPlaced(FPlacedItem newItem)
{
	SpawnPiece(newItem);
}

void UClubhouseDecorSubsystem::HandleItemRemoved(FPlacedItem oldItem)
{
	for (int32 i = pieces.Num() - 1; i >= 0; --i)
	{
		const FPlacedItem* shown = pieces[i] ? &pieces[i]->GetPlaced() : nullptr;
		if (!shown || (shown->roomID == oldItem.roomID && shown->gridPosition == oldItem.gridPosition))
		{
			if (pieces[i])
			{
				pieces[i]->Destroy();
			}
			pieces.RemoveAt(i);
		}
	}
}

// ---------------------------------------------------------------- Placing and moving

bool UClubhouseDecorSubsystem::IsPlayerInOpenRoom() const
{
	const APawn* pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	const UClubhouseSystem* clubhouse = GetClubhouse();
	if (!pawn || !clubhouse)
	{
		return false;
	}
	const FVector where = pawn->GetActorLocation();
	for (const TObjectPtr<URoomData>& room : clubhouse->allRooms)
	{
		if (room && room->gridSize.X > 0 && clubhouse->IsRoomBuilt(room->roomID))
		{
			const FVector corner = room->gridOrigin;
			const FBox box(corner - FVector(150.0, 420.0, 200.0),
				corner + FVector(room->gridSize.X * URoomData::cellSizeCm + 150.0, room->gridSize.Y * URoomData::cellSizeCm + 420.0, 500.0));
			if (box.IsInsideOrOn(where))
			{
				return true;
			}
		}
	}
	return false;
}

// With no reach the player cannot press E on a desk behind the piece being placed.
void UClubhouseDecorSubsystem::SetPlayerReach(bool canReach)
{
	const APawn* pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	UInteractionComponent* interaction = pawn ? pawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	if (!interaction)
	{
		return;
	}
	if (!canReach && savedReach <= 0.0f)
	{
		savedReach = interaction->interactRange;
		interaction->interactRange = 0.0f;
	}
	else if (canReach && savedReach > 0.0f)
	{
		interaction->interactRange = savedReach;
		savedReach = 0.0f;
	}
}

void UClubhouseDecorSubsystem::SetHeld(UFurnitureItemData* item, bool isMove)
{
	StopHolding();
	if (!item || !item->mesh)
	{
		return;
	}
	heldItem = item;
	isMoving = isMove;
	canPutDown = false;

	ghost = GetWorld()->SpawnActor<AStaticMeshActor>();
	if (ghost)
	{
		UStaticMeshComponent* mesh = ghost->GetStaticMeshComponent();
		mesh->SetMobility(EComponentMobility::Movable);
		mesh->SetStaticMesh(item->mesh);
		mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		mesh->SetCastShadow(false);
		ghost->SetActorHiddenInGame(true);   // until the first aim
	}
	ghostLooksGood = false;
	SetPlayerReach(false);
}

void UClubhouseDecorSubsystem::StopHolding()
{
	heldItem = nullptr;
	canPutDown = false;
	if (ghost)
	{
		ghost->Destroy();
		ghost = nullptr;
	}
	SetPlayerReach(true);
}

void UClubhouseDecorSubsystem::StartPlacing(UFurnitureItemData* item)
{
	isArranging = false;
	heldTurns = 0;
	SetHeld(item, false);
}

void UClubhouseDecorSubsystem::StartArranging()
{
	StopHolding();
	isArranging = true;
}

void UClubhouseDecorSubsystem::PickUp(const FPlacedItem& piece)
{
	const FPlacedItem taken = piece;   // the actor that owns this reference is about to go
	UClubhouseSystem* clubhouse = GetClubhouse();
	if (clubhouse && clubhouse->RemoveItem(taken.roomID, taken.gridPosition))
	{
		movedFrom = taken;
		heldTurns = taken.quarterTurns;
		SetHeld(taken.itemData, true);
		skipPress = true;   // the press that picked it up must not put it straight down
	}
}

void UClubhouseDecorSubsystem::PutBackHeld()
{
	if (!isMoving || !heldItem)
	{
		return;
	}
	const FPlacedItem from = movedFrom;
	StopHolding();
	isMoving = false;
	if (UClubhouseSystem* clubhouse = GetClubhouse())
	{
		clubhouse->PlaceItem(from.itemData, from.roomID, from.gridPosition, from.quarterTurns, true);
	}
}

void UClubhouseDecorSubsystem::Finish()
{
	isArranging = false;
	SetPlayerReach(true);
}

void UClubhouseDecorSubsystem::PutDown()
{
	UClubhouseSystem* clubhouse = GetClubhouse();
	UFurnitureItemData* item = heldItem;
	if (!clubhouse || !item)
	{
		return;
	}
	if (!canPutDown || !clubhouse->PlaceItem(item, aimed.roomID, aimed.gridPosition, heldTurns, isMoving))
	{
		UGolfAudioSubsystem::Play(this, TEXT("ui_error"), 0.7f);
		return;
	}

	// Another one of the same straight away, so a room of tables is not a walk to the stand each time.
	const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const bool wasMove = isMoving;
	if (wasMove || !course || course->GetPlayerCash() < item->cost)
	{
		StopHolding();
		isMoving = false;
	}
}

void UClubhouseDecorSubsystem::AimGhost(const APlayerController* controller, const APawn* pawn)
{
	const UClubhouseSystem* clubhouse = GetClubhouse();
	if (!clubhouse || !ghost || !heldItem)
	{
		return;
	}

	// Where the view meets the floor, never more than 9 m away.
	FVector eye;
	FRotator look;
	controller->GetPlayerViewPoint(eye, look);
	const FVector direction = look.Vector();
	const double floorZ = pawn->GetActorLocation().Z - 96.0;
	const double reach = direction.Z < -0.05 ? FMath::Min((floorZ - eye.Z) / direction.Z, 900.0) : 900.0;
	const FVector point = eye + direction * reach;

	// The nearest open room that takes this piece.
	const FIntPoint size = UClubhouseSystem::GetFootprint(heldItem, heldTurns);
	const float cell = URoomData::cellSizeCm;
	double best = TNumericLimits<double>::Max();
	aimed = FPlacedItem();
	aimed.itemData = heldItem;
	aimed.quarterTurns = heldTurns;
	for (const TObjectPtr<URoomData>& room : clubhouse->allRooms)
	{
		if (!room || room->gridSize.X < size.X || room->gridSize.Y < size.Y || !clubhouse->IsRoomBuilt(room->roomID) || !heldItem->roomTypes.Contains(room->roomID))
		{
			continue;
		}
		const FVector local = (point - room->gridOrigin) / cell;
		const FIntPoint corner(
			FMath::Clamp(FMath::RoundToInt32(local.X - size.X * 0.5), 0, room->gridSize.X - size.X),
			FMath::Clamp(FMath::RoundToInt32(local.Y - size.Y * 0.5), 0, room->gridSize.Y - size.Y));
		const double distance = FVector2D::Distance(FVector2D(local.X, local.Y), FVector2D(corner.X + size.X * 0.5, corner.Y + size.Y * 0.5));
		if (distance < best)
		{
			best = distance;
			aimed.roomID = room->roomID;
			aimed.gridPosition = corner;
		}
	}
	if (aimed.roomID.IsNone())
	{
		canPutDown = false;
		ghost->SetActorHiddenInGame(true);
		return;
	}

	const FTransform transform = GetPieceTransform(aimed);
	ghost->SetActorHiddenInGame(false);
	ghost->SetActorTransform(transform);

	// Not on top of the player, or they would be stuck inside it.
	const FVector gap = (pawn->GetActorLocation() - transform.GetLocation()).GetAbs();
	const bool isOnPlayer = gap.X < size.X * cell * 0.5 + 35.0 && gap.Y < size.Y * cell * 0.5 + 35.0;
	const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const bool canPay = isMoving || (course && course->GetPlayerCash() >= heldItem->cost);
	canPutDown = !isOnPlayer && canPay && clubhouse->CanPlaceItem(heldItem, aimed.roomID, aimed.gridPosition, heldTurns);

	UStaticMeshComponent* mesh = ghost->GetStaticMeshComponent();
	if (canPutDown != ghostLooksGood || mesh->OverrideMaterials.Num() == 0)
	{
		ghostLooksGood = canPutDown;
		UMaterialInterface* material = LoadObject<UMaterialInterface>(nullptr, canPutDown
			? TEXT("/Game/Models/Clubhouse/MI_GhostGood.MI_GhostGood") : TEXT("/Game/Models/Clubhouse/MI_GhostBad.MI_GhostBad"));
		for (int32 slot = 0; material && slot < mesh->GetNumMaterials(); ++slot)
		{
			mesh->SetMaterial(slot, material);
		}
	}
}

void UClubhouseDecorSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (!IsBusy())
	{
		return;
	}
	const APlayerController* controller = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	const APawn* pawn = controller ? controller->GetPawn() : nullptr;
	if (!pawn || GetWorld()->IsPaused())
	{
		return;
	}

	const bool wantsToStop = controller->WasInputKeyJustPressed(EKeys::Q) || controller->WasInputKeyJustPressed(EKeys::RightMouseButton);
	const bool hasLeft = !IsPlayerInOpenRoom();
	if (!heldItem)
	{
		if (wantsToStop || hasLeft)
		{
			Finish();
		}
		return;
	}

	if (wantsToStop || hasLeft)
	{
		const bool wasMove = isMoving;
		const FPlacedItem from = movedFrom;
		StopHolding();
		isMoving = false;
		if (wasMove)
		{
			if (UClubhouseSystem* clubhouse = GetClubhouse())
			{
				clubhouse->PlaceItem(from.itemData, from.roomID, from.gridPosition, from.quarterTurns, true);
			}
		}
		if (hasLeft)
		{
			Finish();
		}
		return;
	}

	if (controller->WasInputKeyJustPressed(EKeys::R))
	{
		heldTurns = (heldTurns + 1) % 4;
	}
	AimGhost(controller, pawn);
	if (isMoving && controller->WasInputKeyJustPressed(EKeys::X))
	{
		const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
		const int32 price = heldItem->cost / 2;   // like the garden pieces
		StopHolding();
		isMoving = false;
		if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
		{
			course->AddCash(price);
		}
		return;
	}
	if (skipPress)
	{
		skipPress = false;
		return;
	}
	if (controller->WasInputKeyJustPressed(EKeys::LeftMouseButton) || controller->WasInputKeyJustPressed(EKeys::E))
	{
		PutDown();
	}
}

FText UClubhouseDecorSubsystem::GetHudPrompt(bool hasFocus) const
{
	if (heldItem)
	{
		return isMoving
			? FText::Format(NSLOCTEXT("Furniture", "Moving", "{0}.  Click to put it down, R to turn, X to sell for ${1}, Q to put it back"), heldItem->displayName, heldItem->cost / 2)
			: FText::Format(NSLOCTEXT("Furniture", "Placing", "{0}, ${1}.  Click to put it down, R to turn, Q to stop"), heldItem->displayName, heldItem->cost);
	}
	if (isArranging && !hasFocus)
	{
		return NSLOCTEXT("Furniture", "Arranging", "Look at some furniture to pick it up.  Q when you're done");
	}
	return FText::GetEmpty();
}

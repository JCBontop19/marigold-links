// RideSubsystem.cpp

#include "World/RideSubsystem.h"
#include "Systems/PeopleSystem.h"
#include "World/PlayerBody.h"
#include "World/RangeSubsystem.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "UI/StaffBoardPanel.h"
#include "World/CourseDecor.h"
#include "World/EquipmentBarn.h"
#include "World/GuestGolfer.h"
#include "World/MachineModel.h"
#include "World/MowerModelComponent.h"
#include "World/ParkedMachine.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GolfSaveSubsystem.h"
#include "Systems/MachineSystem.h"
#include "UI/CourseMapPanel.h"
#include "UI/GolfUIManager.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// How each machine drives. Mowers take their speed from the equipment data.
	struct FDriveFeel
	{
		float speedFactor;      // times walking speed, carts only
		float acceleration;     // cm per second, per second
		float turnRate;         // degrees per second at a good turning speed
		float pivot;            // how much of that is left when barely rolling
	};

	FDriveFeel GetFeel(EGolfMachine machine)
	{
		switch (machine)
		{
		case EGolfMachine::RidingMower: return { 1.0f, 700.0f, 88.0f, 0.45f };
		case EGolfMachine::ProMower:    return { 1.0f, 600.0f, 78.0f, 0.40f };
		case EGolfMachine::WorkCart:    return { 1.8f, 480.0f, 70.0f, 0.0f };
		case EGolfMachine::SnackCart:   return { 1.9f, 480.0f, 72.0f, 0.0f };
		case EGolfMachine::RangeCart:   return { 1.9f, 480.0f, 74.0f, 0.0f };
		default:                        return { 2.4f, 620.0f, 76.0f, 0.0f };
		}
	}

	float Axis(const APlayerController& controller, const FKey& plus, const FKey& plusArrow, const FKey& minus, const FKey& minusArrow, const FKey& stick)
	{
		const float keys = (controller.IsInputKeyDown(plus) || controller.IsInputKeyDown(plusArrow) ? 1.0f : 0.0f)
			- (controller.IsInputKeyDown(minus) || controller.IsInputKeyDown(minusArrow) ? 1.0f : 0.0f);
		const float tilt = controller.GetInputAnalogKeyState(stick);
		return FMath::Clamp(keys + (FMath::Abs(tilt) > 0.2f ? tilt : 0.0f), -1.0f, 1.0f);
	}
}

bool URideSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

UMachineSystem* URideSubsystem::GetMachines() const
{
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	return gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
}

ACharacter* URideSubsystem::GetDriver() const
{
	return Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

UMowerModelComponent* URideSubsystem::FindModel(const APawn* pawn) const
{
	TArray<AActor*> carried;
	if (pawn)
	{
		pawn->GetAttachedActors(carried, true, true);
	}
	for (const AActor* actor : carried)
	{
		if (UMowerModelComponent* model = actor ? actor->FindComponentByClass<UMowerModelComponent>() : nullptr)
		{
			return model;
		}
	}
	return nullptr;
}

void URideSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	UGameInstance* gameInstance = inWorld.GetGameInstance();
	UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	for (TActorIterator<AEquipmentBarn> it(&inWorld); it; ++it)
	{
		barn = *it;
		break;
	}
	if (course)
	{
		course->SetMowerInUse(barn ? UCourseManager::noMower : UCourseManager::bestMower);
	}
	if (!barn || !gameInstance)
	{
		return;
	}
	if (UMachineSystem* machines = GetMachines())
	{
		machines->onMachineChanged.AddDynamic(this, &URideSubsystem::HandleMachineChanged);
		machines->onBuildingPainted.AddDynamic(this, &URideSubsystem::HandleBuildingPainted);
		machines->onBarnGrown.AddDynamic(this, &URideSubsystem::HandleBarnGrown);
	}
	if (course)
	{
		course->onEquipmentTierChanged.AddDynamic(this, &URideSubsystem::HandleTierChanged);
	}
	if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
	{
		dayCycle->onDayStarted.AddDynamic(this, &URideSubsystem::HandleDayStarted);
	}
	if (UGolfSaveSubsystem* saves = gameInstance->GetSubsystem<UGolfSaveSubsystem>())
	{
		saves->onGameLoaded.AddDynamic(this, &URideSubsystem::HandleGameLoaded);
	}
	RebuildAll();
}

void URideSubsystem::Deinitialize()
{
	const UWorld* world = GetWorld();
	if (UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr)
	{
		if (UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>())
		{
			machines->onMachineChanged.RemoveAll(this);
			machines->onBuildingPainted.RemoveAll(this);
			machines->onBarnGrown.RemoveAll(this);
		}
		if (UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>())
		{
			course->onEquipmentTierChanged.RemoveAll(this);
		}
		if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
		{
			dayCycle->onDayStarted.RemoveAll(this);
		}
		if (UGolfSaveSubsystem* saves = gameInstance->GetSubsystem<UGolfSaveSubsystem>())
		{
			saves->onGameLoaded.RemoveAll(this);
		}
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------- Asking

EGolfMachine URideSubsystem::GetMachineInUse() const
{
	if (barn)
	{
		return inUse;
	}
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	return static_cast<EGolfMachine>(FMath::Clamp(course ? course->GetOwnedEquipmentTier() : 0, 0, 3));
}

bool URideSubsystem::IsRiding() const
{
	return barn && UMachineSystem::IsRideOn(inUse);
}

bool URideSubsystem::CanMow(const UObject* worldContext)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	const URideSubsystem* ride = world ? world->GetSubsystem<URideSubsystem>() : nullptr;
	return !ride || UMachineSystem::IsMower(ride->GetMachineInUse());
}

FText URideSubsystem::GetHudPrompt() const
{
	const UMachineSystem* machines = GetWorld()->GetGameInstance()->GetSubsystem<UMachineSystem>();
	if (IsRiding() && machines && machines->GetFuel(inUse) <= 0.0f)
	{
		return NSLOCTEXT("Machines", "NoFuel", "Out of fuel. Fill up at the can by the barn");
	}
	if (inUse == EGolfMachine::RangeCart)
	{
		const URangeSubsystem* range = GetWorld()->GetSubsystem<URangeSubsystem>();
		const FText balls = range ? range->GetHudLine() : FText::GetEmpty();
		if (!balls.IsEmpty())
		{
			return balls;
		}
	}
	if (customers > 0)
	{
		return FText::Format(NSLOCTEXT("Machines", "Serve", "F   Sell snacks to {0} {0}|plural(one=golfer,other=golfers)"), customers);
	}
	if (!IsHolding() || sinceTaken > 5.0f)
	{
		return FText::GetEmpty();
	}
	return IsRiding() ? NSLOCTEXT("Machines", "ClimbOff", "Press E to climb off")
		: NSLOCTEXT("Machines", "LetGo", "Press E to let go");
}

bool URideSubsystem::IsWorkCartNear(const FVector& location) const
{
	for (const AParkedMachine* machine : parked)
	{
		if (machine && machine->GetMachine() == EGolfMachine::WorkCart)
		{
			return FVector::DistSquared2D(machine->GetActorLocation(), location) < FMath::Square(1500.0);
		}
	}
	return false;
}

// ---------------------------------------------------------------- What stands where

void URideSubsystem::RebuildAll()
{
	for (AParkedMachine* machine : parked)
	{
		if (machine)
		{
			machine->Destroy();
		}
	}
	parked.Reset();
	if (const UMachineSystem* machines = GetMachines(); machines && barn)
	{
		barn->SetLevel(machines->GetBarnLevel());
	}
	for (int32 i = 0; i < UMachineSystem::machineCount; ++i)
	{
		ShowParked(static_cast<EGolfMachine>(i));
	}
	HandleBuildingPainted(EGolfBuilding::Barn);
	HandleBuildingPainted(EGolfBuilding::Clubhouse);
}

void URideSubsystem::HandleBarnGrown(int32 level)
{
	RebuildAll();
}

void URideSubsystem::HandleBuildingPainted(EGolfBuilding building)
{
	const UMachineSystem* machines = GetMachines();
	if (!machines || !barn)
	{
		return;
	}
	const int32 paint = machines->GetBuildingPaint(building);
	const FLinearColor color = UMachineSystem::GetBuildingColor(building, paint);
	const auto coat = [paint](const AActor* actor, const TCHAR* material, const FLinearColor& tint)
	{
		TArray<UStaticMeshComponent*> meshes;
		actor->GetComponents(meshes);
		for (UStaticMeshComponent* mesh : meshes)
		{
			MachineModel::PaintMesh(*mesh, material, paint > 0, tint);
		}
	};
	if (building == EGolfBuilding::Barn)
	{
		coat(barn, TEXT("BarnBoard"), color);
		coat(barn, TEXT("BarnTrim"), FLinearColor(color.R * 0.7f, color.G * 0.7f, color.B * 0.7f));   // the strips over the joins, a shade darker
		return;
	}
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		if (it->ActorHasTag(TEXT("Paint.Clubhouse")))
		{
			coat(*it, TEXT("Plaster"), color);
		}
	}
}

void URideSubsystem::RemoveParked(EGolfMachine machine)
{
	for (int32 i = parked.Num() - 1; i >= 0; --i)
	{
		if (!parked[i] || parked[i]->GetMachine() == machine)
		{
			if (parked[i])
			{
				parked[i]->Destroy();
			}
			parked.RemoveAt(i);
		}
	}
}

void URideSubsystem::ShowParked(EGolfMachine machine)
{
	const UMachineSystem* machines = GetMachines();
	if (!barn || !machines || machine == inUse || lent.Contains(machine) || !machines->IsOwned(machine))
	{
		return;
	}
	const FMachineState state = machines->GetState(machine);
	FTransform place = barn->GetSpot(machine);
	const bool isAtRange = machine == EGolfMachine::RangeCart && !state.isParkedOut;
	if (state.isParkedOut || isAtRange)
	{
		const FVector spot = isAtRange ? place.GetLocation() : state.location;
		const float yaw = isAtRange ? static_cast<float>(place.Rotator().Yaw) : state.yaw;
		float pitch = 0.0f;
		float roll = 0.0f;
		TArray<const AActor*> ignored;
		ignored.Add(GetDriver());
		const float height = MachineModel::StandOnGround(*GetWorld(), machine, spot, yaw, ignored, pitch, roll);
		place = FTransform(FRotator(pitch, yaw, roll), FVector(spot.X, spot.Y, height));
	}
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AParkedMachine* actor = GetWorld()->SpawnActor<AParkedMachine>(AParkedMachine::StaticClass(), place, params))
	{
		actor->Setup(machine, state.paint, state.pattern);
		parked.Add(actor);
	}
}

void URideSubsystem::SetLent(EGolfMachine machine, bool isLent)
{
	if (isLent)
	{
		lent.AddUnique(machine);
		RemoveParked(machine);
	}
	else if (lent.Remove(machine) > 0)
	{
		RemoveParked(machine);
		ShowParked(machine);
	}
}

TArray<AGuestGolfer*> URideSubsystem::FindCustomers() const
{
	TArray<AGuestGolfer*> found;
	const ACharacter* driver = GetDriver();
	if (!driver)
	{
		return found;
	}
	FVector cart = driver->GetActorLocation();
	if (inUse != EGolfMachine::SnackCart)
	{
		// On foot it works from right beside the parked cart.
		const TObjectPtr<AParkedMachine>* standing = parked.FindByPredicate([](const TObjectPtr<AParkedMachine>& machine) { return machine && machine->GetMachine() == EGolfMachine::SnackCart; });
		if (IsHolding() || !standing || FVector::DistSquared2D((*standing)->GetActorLocation(), cart) > FMath::Square(420.0))
		{
			return found;
		}
		cart = (*standing)->GetActorLocation();
	}
	for (TActorIterator<AGuestGolfer> it(GetWorld()); it; ++it)
	{
		if (it->WantsSnack() && FVector::DistSquared(it->GetActorLocation(), cart) < FMath::Square(1300.0))
		{
			found.Add(*it);
		}
	}
	return found;
}

void URideSubsystem::ServeCustomers()
{
	int32 total = 0;
	for (AGuestGolfer* golfer : FindCustomers())
	{
		total += golfer->BuySnack();
	}
	if (total > 0)
	{
		GetWorld()->GetGameInstance()->GetSubsystem<UExtrasSystem>()->SellSnacks(total);
		UGolfAudioSubsystem::Play(this, TEXT("shop_bell"), 0.7f, 0.03f);
		UGolfAudioSubsystem::Play(this, TEXT("cash_gain"), 0.6f, 0.03f);
	}
	customers = 0;
}

void URideSubsystem::HandleMachineChanged(EGolfMachine machine)
{
	RemoveParked(machine);
	ShowParked(machine);
}

void URideSubsystem::HandleTierChanged(int32 newTier)
{
	// A new mower: put it in the barn. Taking one fires this too, and then nothing is missing.
	for (int32 i = 0; i <= FMath::Min(newTier, 3); ++i)
	{
		const EGolfMachine machine = static_cast<EGolfMachine>(i);
		const bool isShown = parked.ContainsByPredicate([machine](const TObjectPtr<AParkedMachine>& actor) { return actor && actor->GetMachine() == machine; });
		if (!isShown)
		{
			ShowParked(machine);
		}
	}
}

void URideSubsystem::HandleDayStarted(int32 newDay)
{
	StopUsing(GetDriver());   // the day cycle has already sent everything back to the barn
}

void URideSubsystem::HandleGameLoaded()
{
	StopUsing(GetDriver());   // what was in hand belongs to the game that was just left
	RebuildAll();
}

// ---------------------------------------------------------------- Taking and leaving

void URideSubsystem::SetInUse(EGolfMachine machine, ACharacter* driver)
{
	UCharacterMovementComponent* movement = driver ? driver->GetCharacterMovement() : nullptr;
	if (movement && !isDriving && inUse == EGolfMachine::None)
	{
		walkSpeed = movement->MaxWalkSpeed;
	}
	inUse = machine;
	speed = 0.0f;
	steering = 0.0f;
	UCourseManager* course = GetWorld()->GetGameInstance()->GetSubsystem<UCourseManager>();
	if (course)
	{
		// The mower Blueprint answers this by setting the walking speed.
		course->SetMowerInUse(UMachineSystem::IsMower(machine) ? static_cast<int32>(machine) : UCourseManager::noMower);
	}

	APlayerController* controller = driver ? Cast<APlayerController>(driver->GetController()) : nullptr;
	const bool shouldDrive = UMachineSystem::IsRideOn(machine) && movement && controller;
	if (shouldDrive == isDriving || !movement || !controller)
	{
		return;
	}
	isDriving = shouldDrive;
	controller->SetIgnoreMoveInput(shouldDrive);
	movement->SetJumpAllowed(!shouldDrive);
	if (shouldDrive)
	{
		savedAcceleration = movement->MaxAcceleration;
		savedYawFollow = driver->bUseControllerRotationYaw;
		topSpeed = UMachineSystem::IsCart(machine) ? baseWalkSpeed * GetFeel(machine).speedFactor * (machine == EGolfMachine::GolfCart && GetMachines() && GetMachines()->HasUpgrade(TEXT("CartMotor")) ? 1.35f : 1.0f) : movement->MaxWalkSpeed;
		movement->MaxAcceleration = 6000.0f;
		driver->bUseControllerRotationYaw = false;
	}
	else
	{
		movement->MaxAcceleration = savedAcceleration;
		movement->MaxWalkSpeed = walkSpeed;
		driver->bUseControllerRotationYaw = savedYawFollow;
	}
}

void URideSubsystem::Take(EGolfMachine machine, APawn* pawn)
{
	ACharacter* driver = Cast<ACharacter>(pawn);
	const AParkedMachine* actor = nullptr;
	for (const AParkedMachine* candidate : parked)
	{
		actor = candidate && candidate->GetMachine() == machine ? candidate : actor;
	}
	if (!barn || !driver || !actor || machine == inUse || isKeyHeld)
	{
		return;
	}
	if (IsHolding())
	{
		LetGo();
		isKeyHeld = false;
	}

	const FVector origin = actor->GetActorLocation();
	const FRotator stance = actor->GetActorRotation();
	const float yaw = static_cast<float>(stance.Yaw);
	RemoveParked(machine);

	if (UMachineSystem::IsRideOn(machine))
	{
		// Sit down where the seat is: the model hangs at a fixed offset from the player.
		const UMowerModelComponent* model = FindModel(driver);
		const FVector offset = model ? driver->GetActorTransform().InverseTransformPosition(model->GetOwner()->GetActorLocation()) : FVector(110.0, 0.0, 0.0);
		const FRotator facing(0.0f, yaw, 0.0f);
		FVector seat = origin - facing.RotateVector(FVector(offset.X, offset.Y, 0.0));
		seat.Z = origin.Z + driver->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 12.0;
		driver->SetActorLocationAndRotation(seat, facing, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* controller = driver->GetController())
		{
			controller->SetControlRotation(FRotator(-8.0f, yaw, 0.0f));
		}
		heading = yaw;
		groundPitch = static_cast<float>(stance.Pitch);
		groundRoll = static_cast<float>(stance.Roll);
	}
	SetInUse(machine, driver);
	sinceTaken = 0.0f;
	isKeyHeld = true;
	UGolfAudioSubsystem::Play(this, IsRiding() ? TEXT("seat_on") : TEXT("machine_grab"), 0.7f, 0.04f);
}

void URideSubsystem::StopUsing(ACharacter* driver)
{
	if (IsHolding())
	{
		const EGolfMachine left = inUse;
		SetInUse(EGolfMachine::None, driver);
		RemoveParked(left);
		ShowParked(left);
	}
}

bool URideSubsystem::LetGo()
{
	ACharacter* driver = GetDriver();
	UMachineSystem* machines = GetMachines();
	if (!IsHolding() || !driver || !machines || isKeyHeld)
	{
		return false;
	}
	const EGolfMachine left = inUse;
	const bool wasRiding = IsRiding();
	const UMowerModelComponent* model = FindModel(driver);
	const float yaw = static_cast<float>(driver->GetActorRotation().Yaw);
	const FVector origin = model ? model->GetStandingLocation() : driver->GetActorLocation() + driver->GetActorForwardVector() * 110.0;

	StopUsing(driver);
	isKeyHeld = true;
	machines->ParkAt(left, FVector(origin.X, origin.Y, driver->GetActorLocation().Z - driver->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), yaw);
	if (wasRiding)
	{
		StepAside(driver, left, origin, yaw);
	}
	UGolfAudioSubsystem::Play(this, wasRiding ? TEXT("seat_off") : TEXT("machine_letgo"), 0.7f, 0.04f);
	return true;
}

// Puts the player beside the machine they climbed off, on whichever side has room.
void URideSubsystem::StepAside(ACharacter* driver, EGolfMachine machine, const FVector& origin, float yaw)
{
	FVector center;
	FVector extent;
	MachineModel::GetBounds(machine, center, extent);
	const FRotator facing(0.0f, yaw, 0.0f);
	const double gap = driver->GetCapsuleComponent()->GetScaledCapsuleRadius() + 12.0;
	const FVector2D spots[] =
	{
		FVector2D(-100.0, center.Y - extent.Y - gap),
		FVector2D(-100.0, center.Y + extent.Y + gap),
		FVector2D(center.X - extent.X - gap, center.Y),
		FVector2D(center.X + extent.X + gap, center.Y),
	};
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfStepAside), false, driver);
	const FCollisionShape shape = driver->GetCapsuleComponent()->GetCollisionShape(-2.0f);
	for (const FVector2D& spot : spots)
	{
		FVector where = origin + facing.RotateVector(FVector(spot.X, spot.Y, 0.0));
		where.Z = driver->GetActorLocation().Z;
		FHitResult ground;
		if (GetWorld()->LineTraceSingleByChannel(ground, where + FVector(0.0, 0.0, 60.0), where - FVector(0.0, 0.0, 350.0), ECC_WorldStatic, params))
		{
			where.Z = ground.ImpactPoint.Z + driver->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 6.0;
		}
		if (!GetWorld()->OverlapBlockingTestByChannel(where, FQuat::Identity, ECC_Pawn, shape, params))
		{
			driver->SetActorLocation(where, false, nullptr, ETeleportType::TeleportPhysics);
			return;
		}
	}
	// Boxed in on every side: stand on top rather than inside.
	driver->AddActorWorldOffset(FVector(0.0, 0.0, extent.Z * 2.0), false, nullptr, ETeleportType::TeleportPhysics);
}

// ---------------------------------------------------------------- Every frame

void URideSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	ACharacter* driver = barn && world ? GetDriver() : nullptr;
	APlayerController* controller = driver ? Cast<APlayerController>(driver->GetController()) : nullptr;
	if (!controller || world->IsPaused() || deltaTime <= 0.0f)
	{
		return;
	}
	sinceTaken += deltaTime;
	isKeyHeld = isKeyHeld && controller->IsInputKeyDown(EKeys::E);
	TickTool(deltaTime, driver);
	if (!IsHolding())
	{
		// On foot: better boots walk faster.
		UCharacterMovementComponent* movement = driver->GetCharacterMovement();
		const UMachineSystem* gear = GetMachines();
		if (baseWalkSpeed <= 0.0f)
		{
			baseWalkSpeed = movement->MaxWalkSpeed;
		}
		movement->MaxWalkSpeed = baseWalkSpeed * (gear ? gear->GetWalkFactor() : 1.0f);
	}

	const bool isIndoors = UGolfAudioSubsystem::IsIndoors(driver->GetActorLocation());
	if (!isIndoors && controller->WasInputKeyJustPressed(EKeys::M))
	{
		if (UGolfUIManager* ui = world->GetGameInstance()->GetSubsystem<UGolfUIManager>())
		{
			ui->ShowPanel(UCourseMapPanel::StaticClass(), nullptr);
		}
		return;
	}
	const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const UCourseDecorSubsystem* garden = world->GetSubsystem<UCourseDecorSubsystem>();
	if (!isIndoors && controller->WasInputKeyJustPressed(EKeys::R) && !(decor && decor->IsBusy()) && !(garden && garden->IsPlacing()))
	{
		// The walkie-talkie: the staff board, from anywhere on the course.
		if (UGolfUIManager* ui = world->GetGameInstance()->GetSubsystem<UGolfUIManager>())
		{
			ui->ShowPanel(UStaffBoardPanel::StaticClass(), nullptr);
		}
		return;
	}
	customerTimer -= deltaTime;
	if (customerTimer <= 0.0f)
	{
		customerTimer = 0.25f;
		customers = FindCustomers().Num();
	}
	if (customers > 0 && controller->WasInputKeyJustPressed(EKeys::F))
	{
		ServeCustomers();
	}
	if (!IsHolding())
	{
		return;
	}

	if (isIndoors)
	{
		// Walked through the clubhouse door with it: it waits outside, a step back from the door.
		const EGolfMachine left = inUse;
		StopUsing(driver);
		if (UMachineSystem* machines = GetMachines())
		{
			machines->ParkAt(left, lastOutside - FRotator(0.0f, lastOutsideYaw, 0.0f).Vector() * 60.0, lastOutsideYaw + 180.0f);
		}
		return;
	}
	lastOutside = driver->GetActorLocation() - FVector(0.0, 0.0, driver->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	lastOutsideYaw = static_cast<float>(driver->GetActorRotation().Yaw);

	if (IsRiding())
	{
		Drive(deltaTime, *driver, *controller);
	}
	else
	{
		speed = static_cast<float>(FVector::DotProduct(driver->GetVelocity(), driver->GetActorForwardVector()));
	}

	if (const UMowerModelComponent* model = FindModel(driver))
	{
		float pitch = 0.0f;
		float roll = 0.0f;
		TArray<const AActor*> ignored;
		ignored.Add(driver);
		ignored.Add(model->GetOwner());
		const FVector origin = model->GetOwner()->GetActorLocation();
		const FVector feet(origin.X, origin.Y, lastOutside.Z);
		const float height = MachineModel::StandOnGround(*world, inUse, feet, lastOutsideYaw, ignored, pitch, roll);
		groundPitch = FMath::FInterpTo(groundPitch, pitch, deltaTime, 9.0f);
		groundRoll = FMath::FInterpTo(groundRoll, roll, deltaTime, 9.0f);
		// Kept within a step of the player's own feet, so a cliff edge cannot fling it away.
		const float wanted = FMath::Clamp(static_cast<float>(height - feet.Z), -60.0f, 60.0f) + static_cast<float>(feet.Z - origin.Z);
		groundHeight = sinceTaken < 0.1f ? wanted : FMath::FInterpTo(groundHeight, wanted, deltaTime, 14.0f);
	}
}

bool URideSubsystem::IsBlocked(const ACharacter& driver, float distance) const
{
	FVector center;
	FVector extent;
	MachineModel::GetBounds(inUse, center, extent);
	const FRotator facing(groundPitch, heading, 0.0f);
	const UMowerModelComponent* model = FindModel(&driver);
	const FVector origin = model ? model->GetStandingLocation() : driver.GetActorLocation();
	// Bumper height only: kerbs and slopes pass under it, posts and walls do not.
	const FVector start = FVector(origin.X, origin.Y, lastOutside.Z + 75.0) + facing.RotateVector(FVector(center.X, center.Y, 0.0));
	const FCollisionShape shape = FCollisionShape::MakeBox(FVector(extent.X - 14.0, extent.Y - 14.0, 22.0));
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfBumper), false, &driver);
	if (model)
	{
		params.AddIgnoredActor(model->GetOwner());
	}
	TArray<FHitResult> hits;
	GetWorld()->SweepMultiByChannel(hits, start, start + facing.Vector() * distance, facing.Quaternion(), ECC_Pawn, shape, params);
	for (const FHitResult& hit : hits)
	{
		const AActor* actor = hit.GetActor();
		const bool isGround = actor && (actor->GetClass()->GetName().Contains(TEXT("Landscape")) || actor->ActorHasTag(TEXT("GolferGround")));
		// Something it already touches does not hold it, otherwise it could never back out.
		if (hit.bBlockingHit && !isGround && !hit.bStartPenetrating)
		{
			return true;
		}
	}
	return false;
}

void URideSubsystem::Drive(float deltaTime, ACharacter& driver, APlayerController& controller)
{
	UCharacterMovementComponent* movement = driver.GetCharacterMovement();
	const FDriveFeel feel = GetFeel(inUse);
	const float gas = Axis(controller, EKeys::W, EKeys::Up, EKeys::S, EKeys::Down, EKeys::Gamepad_LeftY);
	const float wheel = Axis(controller, EKeys::D, EKeys::Right, EKeys::A, EKeys::Left, EKeys::Gamepad_LeftX);

	// Whatever the player was stopped by last frame stops the machine too.
	const float actual = static_cast<float>(FVector::DotProduct(driver.GetVelocity(), driver.GetActorForwardVector()));
	if (FMath::Abs(speed) > 120.0f && FMath::Abs(actual) < FMath::Abs(speed) * 0.5f)
	{
		speed = actual;
	}

	UMachineSystem* machines = GetMachines();
	if (machines && FMath::Abs(speed) > 20.0f)
	{
		machines->UseFuel(inUse, deltaTime);
	}
	const float power = machines && machines->GetFuel(inUse) <= 0.0f ? topSpeed * 0.3f : topSpeed;   // an empty tank only crawls
	const float wanted = gas > 0.0f ? gas * power : gas * power * 0.45f;
	const bool isBraking = FMath::Abs(wanted) < FMath::Abs(speed) || wanted * speed < 0.0f;
	const float rate = isBraking ? (FMath::IsNearlyZero(gas) ? feel.acceleration * 0.9f : feel.acceleration * 2.2f) : feel.acceleration;
	speed = FMath::FInterpConstantTo(speed, wanted, deltaTime, rate);
	if (FMath::Abs(speed) > 5.0f && IsBlocked(driver, FMath::Sign(speed) * FMath::Max(24.0f, FMath::Abs(speed) * deltaTime * 2.0f)))
	{
		speed = 0.0f;
	}

	steering = FMath::FInterpTo(steering, wheel, deltaTime, 7.0f);
	const float rolling = FMath::Clamp(FMath::Abs(speed) / 220.0f, FMath::Abs(gas) > 0.0f || FMath::Abs(wheel) > 0.0f ? feel.pivot : 0.0f, 1.0f);
	const float calm = FMath::GetMappedRangeValueClamped(FVector2D(600.0, 1600.0), FVector2D(1.0, 0.72), FMath::Abs(speed));   // steadier when fast
	const float turn = steering * feel.turnRate * rolling * calm * (speed < -5.0f ? -1.0f : 1.0f) * deltaTime;
	heading = FRotator::NormalizeAxis(heading + turn);
	driver.SetActorRotation(FRotator(0.0f, heading, 0.0f));
	FRotator view = controller.GetControlRotation();
	view.Yaw += turn;   // the driver turns with it and can still look around
	controller.SetControlRotation(view);

	const FVector forward = FRotator(0.0f, heading, 0.0f).Vector();
	movement->MaxWalkSpeed = FMath::Max(FMath::Abs(speed), 1.0f);
	movement->Velocity = FVector(forward.X * speed, forward.Y * speed, movement->Velocity.Z);
	if (FMath::Abs(speed) > 5.0f)
	{
		driver.AddMovementInput(forward, FMath::Sign(speed), true);   // forced, because walking input is ignored now
	}
}

// ---------------------------------------------------------------- Hands doing a job

void URideSubsystem::ShowTool(const UObject* worldContext, const TCHAR* tool)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	URideSubsystem* ride = world ? world->GetSubsystem<URideSubsystem>() : nullptr;
	if (UPlayerBodySubsystem* body = UPlayerBodySubsystem::Get(worldContext); body && body->DoJob(FName(tool)))
	{
		return;   // their own character does it
	}
	ACharacter* driver = ride ? ride->GetDriver() : nullptr;
	UCameraComponent* camera = driver ? driver->FindComponentByClass<UCameraComponent>() : nullptr;
	const FString meshName = FString::Printf(TEXT("SM_Tool_%s"), tool);
	UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Mower/%s.%s"), *meshName, *meshName), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!camera || !mesh)
	{
		return;
	}
	if (!ride->toolMesh || ride->toolMesh->GetAttachParent() != camera)
	{
		ride->toolMesh = NewObject<UStaticMeshComponent>(driver);
		ride->toolMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ride->toolMesh->SetCastShadow(true);   // the shadow is what puts the rake on the sand
		ride->toolMesh->SetupAttachment(camera);
		ride->toolMesh->RegisterComponent();
	}
	ride->toolMesh->EmptyOverrideMaterials();
	ride->toolMesh->SetStaticMesh(mesh);
	UPeopleSystem::PaintSleeves(ride->toolMesh);
	ride->toolMesh->SetVisibility(true);
	ride->toolName = FName(tool);
	ride->toolTime = 0.0f;
	ride->TickTool(0.0f, driver);
}

void URideSubsystem::TickTool(float deltaTime, const ACharacter* driver)
{
	if (toolTime < 0.0f || !toolMesh)
	{
		return;
	}
	toolTime += deltaTime;
	const bool isGrab = toolName == TEXT("Grab");
	const float length = isGrab ? 0.62f : 2.5f;
	const float t = toolTime / length;
	if (t >= 1.0f)
	{
		toolTime = -1.0f;
		toolMesh->SetVisibility(false);
		return;
	}
	// Comes up from below, works, and drops away again.
	const float raise = FMath::SmoothStep(0.0f, 0.22f, t) * (1.0f - FMath::SmoothStep(0.80f, 1.0f, t));
	if (isGrab)
	{
		const float reach = FMath::Sin(PI * t);
		toolMesh->SetRelativeLocationAndRotation(FVector(34.0 + 26.0 * reach, 16.0, -58.0 + 24.0 * raise), FRotator(-24.0f - 14.0f * reach, -6.0f, 0.0f));
	}
	else
	{
		const float pull = FMath::Cos(t * PI * 6.0f);   // three strokes
		const bool isNet = toolName == TEXT("Net");
		const FTransform eye = toolMesh->GetAttachParent()->GetComponentTransform();
		const FTransform held = FTransform(FRotator((isNet ? -15.0f : -13.0f) - 3.0f * pull, isNet ? -6.0f + 11.0f * pull : -6.0f + 2.0f * pull, 0.0f),
			isNet ? FVector(54.0 + 14.0 * pull, 21.0, -104.0 + 60.0 * raise) : FVector(60.0 + 11.0 * pull, 21.0, -104.0 + 65.0 * raise)) * eye;
		// Looking down, it reaches the ground in front of the player instead of hanging at the edge of the view.
		const FTransform onGround = FTransform(FRotator(isNet ? -42.0f : -37.0f - 3.0f * pull, isNet ? -9.0f + 14.0f * pull : -7.0f + 2.0f * pull, 0.0f),
			FVector((isNet ? 48.0 : 62.0) + (isNet ? 14.0 : 11.0) * pull, 20.0, -132.0 + (isNet ? 62.0 : 67.0) * raise)) * FTransform(FRotator(0.0f, static_cast<float>(eye.Rotator().Yaw), 0.0f), eye.GetLocation());
		const float down = FMath::SmoothStep(5.0f, 28.0f, static_cast<float>(-FRotator::NormalizeAxis(eye.Rotator().Pitch)));
		toolMesh->SetWorldLocationAndRotation(FMath::Lerp(held.GetLocation(), onGround.GetLocation(), down), FQuat::Slerp(held.GetRotation(), onGround.GetRotation(), down));
	}
}

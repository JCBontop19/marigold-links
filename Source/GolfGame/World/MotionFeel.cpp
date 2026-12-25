// MotionFeel.cpp

#include "World/MotionFeel.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "UI/GolfPrefs.h"
#include "Systems/HoleCoverageZone.h"
#include "World/MachineModel.h"
#include "World/MowerModelComponent.h"
#include "World/RideSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInterface.h"

namespace MotionTuning
{
	// Camera, in cm and degrees.
	constexpr float footRise = 1.7f;
	constexpr float footSway = 0.9f;
	constexpr float footRoll = 0.22f;
	constexpr float stepCatchUp = 11.0f;     // how fast the eyes follow a step up or down
	constexpr float fastView = 7.0f;         // wider view at full speed on a cart
	constexpr float turnLean = 1.7f;
	constexpr float brakeNod = 1.1f;
	constexpr float groundShare = 0.35f;     // how much of the machine's tilt the driver feels

	// Getting going and stopping: acceleration, braking, and how much friction helps to stop.
	struct FWeight { float acceleration; float braking; float grip; };
	constexpr FWeight onFoot = { 1900.0f, 1500.0f, 0.55f };
	constexpr FWeight pushMower = { 900.0f, 850.0f, 0.35f };
	constexpr FWeight walkBehind = { 700.0f, 700.0f, 0.25f };

	// Clippings.
	constexpr int32 bladeCount = 240;
	constexpr float freshPerSecond = 130.0f;
	constexpr float shortPerSecond = 9.0f;   // on grass that was cut today
	constexpr float gravity = 620.0f;
	constexpr float cellSize = 50.0f;
}

// ---------------------------------------------------------------- Camera

bool UMotionCamera::ModifyCamera(float deltaTime, FMinimalViewInfo& view)
{
	const APlayerController* controller = CameraOwner ? CameraOwner->PCOwner.Get() : nullptr;
	const ACharacter* player = controller ? Cast<ACharacter>(controller->GetPawn()) : nullptr;
	const UCharacterMovementComponent* movement = player ? player->GetCharacterMovement() : nullptr;
	if (!movement || GetViewTarget() != player || deltaTime <= 0.0f)
	{
		return false;   // photo mode and the menu have their own cameras
	}
	const UWorld* world = player->GetWorld();
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const UGolfAudioSubsystem* audio = world->GetSubsystem<UGolfAudioSubsystem>();
	const bool isRiding = ride && ride->IsRiding();
	const bool isWanted = FGolfPrefs::Get().cameraMotion;
	const float height = static_cast<float>(player->GetActorLocation().Z);
	const float pace = static_cast<float>(player->GetVelocity().Size2D());
	const bool isOnGround = movement->IsMovingOnGround();

	// Curbs, stairs and bumps move the body at once. The eyes glide after it. A slope is no step.
	const float change = height - lastHeight;
	const float slope = pace * deltaTime * 0.45f + 0.15f;
	lastHeight = height;
	if (FMath::Abs(change) > 70.0f)
	{
		stepOffset = 0.0f;   // put somewhere else
	}
	else if (isOnGround && !wasFalling && FMath::Abs(change) > slope)
	{
		stepOffset = FMath::Clamp(stepOffset - (change - FMath::Sign(change) * slope), -45.0f, 45.0f);
	}
	stepOffset = FMath::FInterpTo(stepOffset, 0.0f, deltaTime, MotionTuning::stepCatchUp);

	// Knees bend after a jump.
	if (!isOnGround)
	{
		fallSpeed = static_cast<float>(-player->GetVelocity().Z);
	}
	else if (wasFalling)
	{
		dip = FMath::Clamp(fallSpeed * 0.014f, 0.0f, 9.0f);
	}
	wasFalling = !isOnGround;
	dip = FMath::FInterpTo(dip, 0.0f, deltaTime, 7.0f);

	// Footsteps: lowest as a foot lands, exactly when its sound plays.
	const bool isWalking = isOnGround && !isRiding;
	walk = FMath::FInterpTo(walk, isWalking ? FMath::Clamp(pace / 780.0f, 0.0f, 1.15f) : 0.0f, deltaTime, 7.0f);
	const float phase = audio ? audio->GetStepPhase() : 0.0f;
	if (phase < lastPhase - 0.3f)
	{
		side = -side;
	}
	lastPhase = phase;
	const float arc = FMath::Sin(PI * FMath::Clamp(phase, 0.0f, 1.0f));
	const float hold = ride && ride->IsHolding() ? 0.6f : 1.0f;   // both hands on a handle keep the body steady
	rise = FMath::FInterpTo(rise, (arc - 0.6f) * MotionTuning::footRise * walk * hold, deltaTime, 22.0f);
	sway = FMath::FInterpTo(sway, arc * side * walk * hold, deltaTime, 16.0f);

	// Driving: the view widens with speed, leans into turns, nods when braking and tips with the ground.
	const float speed = isRiding ? ride->GetSpeed() : 0.0f;
	const float fast = FMath::Clamp(FMath::Abs(speed) / 1500.0f, 0.0f, 1.0f);
	const float push = FMath::Clamp((FMath::Abs(speed) - FMath::Abs(lastSpeed)) / deltaTime / 1200.0f, -1.0f, 1.0f);
	lastSpeed = speed;
	wide = FMath::FInterpTo(wide, fast * fast * MotionTuning::fastView, deltaTime, 3.0f);
	lean = FMath::FInterpTo(lean, isRiding ? ride->GetSteering() * FMath::Min(1.0f, FMath::Abs(speed) / 500.0f) * MotionTuning::turnLean : 0.0f, deltaTime, 5.0f);
	nod = FMath::FInterpTo(nod, isRiding ? push * MotionTuning::brakeNod : 0.0f, deltaTime, 6.0f);
	const FRotator tilt = isRiding ? ride->GetGroundTilt() : FRotator::ZeroRotator;
	const float ahead = isRiding ? FMath::Cos(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(static_cast<float>(player->GetActorRotation().Yaw), static_cast<float>(view.Rotation.Yaw)))) : 1.0f;
	tiltPitch = FMath::FInterpTo(tiltPitch, static_cast<float>(tilt.Pitch) * MotionTuning::groundShare * ahead, deltaTime, 6.0f);
	tiltRoll = FMath::FInterpTo(tiltRoll, static_cast<float>(tilt.Roll) * MotionTuning::groundShare * ahead, deltaTime, 6.0f);

	view.Location.Z += stepOffset;
	if (isWanted)
	{
		const FVector right = FRotationMatrix(FRotator(0.0, view.Rotation.Yaw, 0.0)).GetScaledAxis(EAxis::Y);
		view.Location += right * (sway * MotionTuning::footSway) + FVector(0.0, 0.0, rise - dip);
		view.Rotation.Pitch += nod + tiltPitch - dip * 0.12f;
		view.Rotation.Roll += lean + tiltRoll + sway * MotionTuning::footRoll;
		view.FOV += wide;
	}
	return false;
}

// ---------------------------------------------------------------- Walking and mowing

bool UMotionFeelSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UMotionFeelSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	ACharacter* player = controller ? Cast<ACharacter>(controller->GetPawn()) : nullptr;
	if (!player || !controller->PlayerCameraManager || !world->GetName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	if (!controller->PlayerCameraManager->FindCameraModifierByClass(UMotionCamera::StaticClass()))
	{
		controller->PlayerCameraManager->AddNewCameraModifier(UMotionCamera::StaticClass());
	}
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	TuneWalking(*player, ride);
	TickMowing(deltaTime, *player, ride);
	MoveClippings(deltaTime);
}

void UMotionFeelSubsystem::TuneWalking(ACharacter& player, const URideSubsystem* ride) const
{
	if (ride && ride->IsRiding())
	{
		return;   // URideSubsystem drives
	}
	const EGolfMachine machine = ride ? ride->GetMachineInUse() : EGolfMachine::None;
	const MotionTuning::FWeight& weight = machine == EGolfMachine::PushMower ? MotionTuning::pushMower : machine == EGolfMachine::WalkBehind ? MotionTuning::walkBehind : MotionTuning::onFoot;
	UCharacterMovementComponent* movement = player.GetCharacterMovement();
	movement->MaxAcceleration = weight.acceleration;
	movement->BrakingDecelerationWalking = weight.braking;
	movement->BrakingFrictionFactor = weight.grip;
	movement->GroundFriction = 6.5f;
}

// Fairways and greens. The boxes are the ones the course keeps count with.
bool UMotionFeelSubsystem::IsMowable(const FVector2D& point)
{
	if (shapesAge > 30.0f)
	{
		shapesAge = 0.0f;
		shapes.Reset();
		for (TActorIterator<AHoleCoverageZone> it(GetWorld()); it; ++it)
		{
			if (it->stat != EConditionStat::Rough)
			{
				FMowedShape shape;
				float radius = 0.0f;
				FLinearColor channel;
				it->GetShapeParams(shape.center, shape.half, shape.yaw, radius, channel);
				shapes.Add(shape);
			}
		}
	}
	for (const FMowedShape& shape : shapes)
	{
		const FVector2D local = (point - shape.center).GetRotated(-shape.yaw);
		if (FMath::Abs(local.X) < shape.half.X && FMath::Abs(local.Y) < shape.half.Y)
		{
			return true;
		}
	}
	return false;
}

void UMotionFeelSubsystem::TickMowing(float deltaTime, const ACharacter& player, const URideSubsystem* ride)
{
	const EGolfMachine machine = ride ? ride->GetMachineInUse() : EGolfMachine::None;
	const UGolfAudioSubsystem* audio = GetWorld()->GetSubsystem<UGolfAudioSubsystem>();
	const float pace = static_cast<float>(player.GetVelocity().Size2D());
	const FBoolProperty* button = FindFProperty<FBoolProperty>(player.GetClass(), TEXT("isMowing"));
	const bool isCutting = UMachineSystem::IsMower(machine) && audio && button && button->GetPropertyValue_InContainer(&player) && pace > 5.0f
		&& player.GetCharacterMovement()->IsMovingOnGround();
	shapesAge += deltaTime;
	if (!isCutting)
	{
		hasStrip = false;
		load = FMath::FInterpTo(load, 0.0f, deltaTime, 4.0f);
		return;
	}

	const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
	const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	if (dayCycle && dayCycle->GetCurrentDay() != cutDay)
	{
		cutDay = dayCycle->GetCurrentDay();
		cutAt.Reset();   // it grew overnight
	}

	FVector middle;
	FVector extent;
	MachineModel::GetBounds(machine, middle, extent);
	TArray<AActor*> carried;
	player.GetAttachedActors(carried, true, true);
	const UMowerModelComponent* model = nullptr;
	for (const AActor* actor : carried)
	{
		model = model ? model : actor ? actor->FindComponentByClass<UMowerModelComponent>() : nullptr;
	}
	if (!model)
	{
		return;
	}
	const FVector forward = model->GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	const FVector right(-forward.Y, forward.X, 0.0);
	const FVector deck = model->GetStandingLocation() + forward * middle.X;
	const float halfWidth = FMath::Max(40.0f, static_cast<float>(extent.Y));

	// The strip is as wide as the store says. The mower Blueprint has its own drawing: with no width
	// left it is a hair line under this one.
	float cutRadius = halfWidth;
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	if (const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr)
	{
		for (const UEquipmentData* each : registry->equipment)
		{
			cutRadius = each && each->IsMower() && each->tier == static_cast<int32>(machine) ? each->cutRadiusCm : cutRadius;
		}
	}
	AActor* mower = model->GetOwner();
	if (const FNumericProperty* width = FindFProperty<FNumericProperty>(mower->GetClass(), TEXT("cutRadiusCm")))
	{
		width->SetFloatingPointPropertyValue(width->ContainerPtrToValuePtr<void>(mower), 0.0);
	}
	const FVector front = deck + forward * 50.0;   // just ahead of the blades, so the player sees it change
	DrawStrip(player, front - right * cutRadius, front + right * cutRadius, forward);

	const float now = static_cast<float>(GetWorld()->GetTimeSeconds());

	int32 fresh = 0;
	int32 onGrass = 0;
	constexpr int32 samples = 5;
	for (int32 i = 0; i < samples; ++i)
	{
		const FVector spot = deck + right * halfWidth * (i * 2.0 / (samples - 1) - 1.0);
		const FVector2D flat(spot.X, spot.Y);
		if (!IsMowable(flat))
		{
			continue;
		}
		++onGrass;
		const FIntPoint cell(FMath::FloorToInt32(flat.X / MotionTuning::cellSize), FMath::FloorToInt32(flat.Y / MotionTuning::cellSize));
		const float* cut = cutAt.Find(cell);
		if (!cut || now - *cut < 1.0f)
		{
			++fresh;
			if (!cut)
			{
				cutAt.Add(cell, now);
			}
		}
	}
	const float freshShare = static_cast<float>(fresh) / samples;
	const float grassShare = static_cast<float>(onGrass) / samples;
	load = FMath::FInterpTo(load, freshShare, deltaTime, 5.0f);

	const float pacePart = FMath::Clamp(pace / 500.0f, 0.3f, 1.3f);
	const float widthPart = machine == EGolfMachine::PushMower ? 0.65f : machine == EGolfMachine::WalkBehind ? 0.85f : 1.3f;
	owed += (freshShare * MotionTuning::freshPerSecond + (grassShare - freshShare) * MotionTuning::shortPerSecond) * pacePart * widthPart * deltaTime;
	if (owed < 1.0f)
	{
		return;
	}
	MakeClippings(player);
	if (!blades)
	{
		owed = 0.0f;
		return;
	}
	FHitResult ground;
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfClippings), false, &player);
	params.AddIgnoredActor(model->GetOwner());
	const bool hasGround = GetWorld()->LineTraceSingleByChannel(ground, deck + FVector(0.0, 0.0, 120.0), deck - FVector(0.0, 0.0, 300.0), ECC_WorldStatic, params);
	const float floorHeight = hasGround ? static_cast<float>(ground.ImpactPoint.Z) : static_cast<float>(player.GetActorLocation().Z) - 90.0f;
	for (; owed >= 1.0f; owed -= 1.0f)
	{
		FClipping& piece = clippings[nextClipping];
		nextClipping = (nextClipping + 1) % clippings.Num();
		piece.size = FMath::FRandRange(0.7f, 1.35f);
		piece.ground = floorHeight + 1.0f;
		piece.life = 1.6f;
		piece.turn = FRotator(FMath::FRandRange(0.0, 360.0), FMath::FRandRange(0.0, 360.0), FMath::FRandRange(0.0, 360.0));
		piece.spin = FRotator(FMath::FRandRange(-700.0, 700.0), FMath::FRandRange(-500.0, 500.0), FMath::FRandRange(-700.0, 700.0));
		if (machine == EGolfMachine::PushMower)
		{
			// A reel flicks it up and back over the whole width.
			piece.place = deck + right * halfWidth * FMath::FRandRange(-0.8, 0.8) + forward * 12.0;
			piece.velocity = forward * (pace * 0.55 + FMath::FRandRange(40.0, 220.0)) + right * FMath::FRandRange(-110.0, 110.0) + FVector(0.0, 0.0, FMath::FRandRange(230.0, 470.0));
		}
		else
		{
			// A deck throws it out to the right.
			piece.place = deck + right * halfWidth * 0.95 + forward * FMath::FRandRange(0.0, 45.0);
			piece.velocity = forward * (pace * 0.6 + FMath::FRandRange(-30.0, 60.0)) + right * FMath::FRandRange(150.0, 380.0) + FVector(0.0, 0.0, FMath::FRandRange(160.0, 380.0));
		}
		piece.place.Z = floorHeight + FMath::FRandRange(8.0f, 18.0f);
	}
}

// Red says cut, green and blue say which way, for the stripes.
void UMotionFeelSubsystem::DrawStrip(const ACharacter& player, const FVector& left, const FVector& right, const FVector& forward)
{
	const FObjectProperty* property = FindFProperty<FObjectProperty>(player.GetClass(), TEXT("cutMask"));
	UTextureRenderTarget2D* mask = property ? Cast<UTextureRenderTarget2D>(property->GetObjectPropertyValue_InContainer(&player)) : nullptr;
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const bool isNear = hasStrip && FVector::DistSquared2D(left, stripLeft) < FMath::Square(400.0) && FVector::DistSquared2D(right, stripRight) < FMath::Square(400.0);
	// A little overlap, so no line is left between two frames.
	const FVector back = forward * 20.0;
	const FVector corners[] = { (isNear ? stripLeft : left) - back, (isNear ? stripRight : right) - back, right, left };
	stripLeft = left;
	stripRight = right;
	hasStrip = true;
	if (!mask || !settings || settings->maskSize <= 0.0f)
	{
		return;
	}
	UCanvas* canvas = nullptr;
	FVector2D size;
	FDrawToRenderTargetContext context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, mask, canvas, size, context);
	if (canvas)
	{
		FVector2D points[4];
		for (int32 i = 0; i < 4; ++i)
		{
			points[i] = FVector2D((corners[i].X - settings->maskOrigin.X) / settings->maskSize * size.X, (corners[i].Y - settings->maskOrigin.Y) / settings->maskSize * size.Y);
		}
		const FVector2D way = FVector2D(player.GetVelocity()).GetSafeNormal();
		const FLinearColor color(1.0f, static_cast<float>(way.X) * 0.5f + 0.5f, static_cast<float>(way.Y) * 0.5f + 0.5f, 1.0f);
		// Both windings, because reversing turns the strip over.
		TArray<FCanvasUVTri> pieces;
		for (const FIntVector& corner : { FIntVector(0, 1, 2), FIntVector(0, 2, 3), FIntVector(2, 1, 0), FIntVector(3, 2, 0) })
		{
			FCanvasUVTri& piece = pieces.AddDefaulted_GetRef();
			piece.V0_Pos = points[corner.X];
			piece.V1_Pos = points[corner.Y];
			piece.V2_Pos = points[corner.Z];
			piece.V0_Color = piece.V1_Color = piece.V2_Color = color;
		}
		canvas->K2_DrawTriangle(nullptr, pieces);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, context);
}

void UMotionFeelSubsystem::MakeClippings(const ACharacter& player)
{
	if (blades)
	{
		return;
	}
	UMaterialInterface* material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Mower/M_Clipping.M_Clipping"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	FActorSpawnParameters params;
	params.ObjectFlags |= RF_Transient;
	AActor* holder = material && mesh ? GetWorld()->SpawnActor<AActor>(params) : nullptr;
	if (!holder)
	{
		return;
	}
	blades = NewObject<UInstancedStaticMeshComponent>(holder);
	holder->SetRootComponent(blades);
	blades->SetMobility(EComponentMobility::Movable);
	blades->SetStaticMesh(mesh);
	blades->SetMaterial(0, material);
	blades->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	blades->SetCastShadow(false);
	blades->SetCanEverAffectNavigation(false);
	blades->RegisterComponent();
	clippings.SetNum(MotionTuning::bladeCount);
	TArray<FTransform> start;
	start.Init(FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, -100000.0), FVector(0.01)), clippings.Num());
	blades->AddInstances(start, false, true);
}

void UMotionFeelSubsystem::MoveClippings(float deltaTime)
{
	if (!blades)
	{
		return;
	}
	const bool wasFlying = flying > 0;
	flying = 0;
	TArray<FTransform> now;
	now.Reserve(clippings.Num());
	for (FClipping& piece : clippings)
	{
		if (piece.life <= 0.0f)
		{
			now.Add(FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, -100000.0), FVector(0.01)));
			continue;
		}
		++flying;
		piece.life -= deltaTime;
		if (piece.place.Z > piece.ground || piece.velocity.Z > 0.0)
		{
			piece.velocity.Z -= MotionTuning::gravity * deltaTime;
			piece.velocity *= 1.0 - 1.4 * deltaTime;   // grass is light
			piece.place += piece.velocity * deltaTime;
			piece.turn += piece.spin * deltaTime;
		}
		else
		{
			piece.place.Z = piece.ground;
			piece.life = FMath::Min(piece.life, 0.45f);   // lies there a moment and is gone in the turf
		}
		const float size = piece.size * FMath::Clamp(piece.life / 0.3f, 0.0f, 1.0f);
		now.Add(FTransform(piece.turn, piece.place, FVector(0.054 * size, 0.0095 * size, 1.0)));
	}
	if (flying > 0 || wasFlying)
	{
		blades->BatchUpdateInstancesTransforms(0, now, true, true, true);
	}
}

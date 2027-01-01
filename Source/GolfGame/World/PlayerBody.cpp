// PlayerBody.cpp

#include "World/PlayerBody.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/PeopleSystem.h"
#include "UI/GolfPrefs.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "World/CourseDecor.h"
#include "World/MowerModelComponent.h"
#include "World/PersonAnim.h"
#include "World/RideSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// How fast each movement covers the ground at normal speed, in cm per second.
	constexpr float walkPace = 140.6f;
	constexpr float pushPace = 112.5f;
	constexpr float runPace = 395.0f;
	constexpr float pushRunPace = 341.0f;

	constexpr float rodLowest = -10.0f;      // what the first frame of AN_Fish is, and it goes up a degree a frame
	constexpr float swapDistance = 75.0f;    // closer than this the camera would look at the inside of their head

	// Where the character sits on what they drive, from the middle of its front axle.
	FVector GetSeat(EGolfMachine machine)
	{
		switch (machine)
		{
		case EGolfMachine::RidingMower: return FVector(-122.0, 0.0, -5.0);
		case EGolfMachine::ProMower:    return FVector(-122.0, 0.0, 1.0);
		default:                        return FVector(-118.0, 0.0, 0.0);
		}
	}
}

// ---------------------------------------------------------------- Camera

bool UShoulderCamera::ModifyCamera(float deltaTime, FMinimalViewInfo& view)
{
	const APlayerController* controller = CameraOwner ? CameraOwner->PCOwner.Get() : nullptr;
	const APawn* player = controller ? controller->GetPawn() : nullptr;
	distance = 0.0f;
	if (!player || GetViewTarget() != player || out <= 0.001f)
	{
		return false;
	}
	const float way = FMath::SmoothStep(0.0f, 1.0f, out);
	front = FMath::FInterpConstantTo(front, isFront ? 1.0f : 0.0f, deltaTime, 1.1f);
	const float around = FMath::SmoothStep(0.0f, 1.0f, front) * way;
	const FVector eye = view.Location - FVector(0.0, 0.0, 22.0 * around);
	view.Rotation.Yaw += 148.0f * around;
	view.Rotation.Pitch = FMath::Lerp(static_cast<float>(FRotator::NormalizeAxis(view.Rotation.Pitch)), -7.0f, around);
	const FVector from = FMath::Lerp(offset, FVector(-158.0, 16.0, 6.0), around);
	const FVector wanted = view.Rotation.RotateVector(FVector(from.X, from.Y, 0.0)) + FVector(0.0, 0.0, from.Z);

	// Not through the ground, a wall or a tree trunk.
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfShoulder), false, player);
	TArray<AActor*> carried;
	player->GetAttachedActors(carried, true, true);
	params.AddIgnoredActors(carried);
	FHitResult hit;
	const bool isBlocked = player->GetWorld()->SweepSingleByChannel(hit, eye, eye + wanted, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(16.0f), params);
	const float free = isBlocked && !hit.bStartPenetrating ? FMath::Max(0.05f, hit.Time) : 1.0f;
	room = free < room ? free : FMath::FInterpTo(room, free, deltaTime, 4.0f);   // in at once, out slowly

	view.Location = eye + wanted * (way * room);
	distance = static_cast<float>(wanted.Size()) * way * room;
	return false;
}

// ---------------------------------------------------------------- Getting ready

UPlayerBodySubsystem* UPlayerBodySubsystem::Get(const UObject* worldContext)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	return world ? world->GetSubsystem<UPlayerBodySubsystem>() : nullptr;
}

bool UPlayerBodySubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UPlayerBodySubsystem::Build(ACharacter& player)
{
	// The stock model that came with the first person template. Only other cameras ever saw it.
	TArray<USkeletalMeshComponent*> stock;
	player.GetComponents(stock);
	for (USkeletalMeshComponent* old : stock)
	{
		old->SetVisibility(false);
		old->SetCastShadow(false);
	}
	person = NewObject<USkeletalMeshComponent>(&player);
	UPeopleSystem::SetUpMesh(*person);
	person->SetCanEverAffectNavigation(false);
	person->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;   // the rod and the net hang on it
	person->SetBoundsScale(1.6f);
	person->SetupAttachment(player.GetRootComponent());
	person->RegisterComponent();
	person->SetVisibility(false, true);

	net = NewObject<UStaticMeshComponent>(&player);
	net->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/Mower/SM_Hold_Net.SM_Hold_Net"), nullptr, LOAD_NoWarn | LOAD_Quiet));
	net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	net->SetupAttachment(person);
	net->RegisterComponent();
	net->SetVisibility(false);

	static const TCHAR* names[] = { TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Push"), TEXT("PushRun"), TEXT("Drive"), TEXT("DriveLow"), TEXT("Rake"), TEXT("Net"), TEXT("Pick"), TEXT("Fish"), TEXT("Show") };
	static_assert(UE_ARRAY_COUNT(names) == static_cast<int32>(EMove::Count));
	moves.Reset();
	for (const TCHAR* name : names)
	{
		moves.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Models/People/AN_%s.AN_%s"), name, name), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	bodyYaw = static_cast<float>(player.GetActorRotation().Yaw);
	isDressed = false;
	if (UPeopleSystem* people = GetWorld()->GetGameInstance()->GetSubsystem<UPeopleSystem>())
	{
		people->onManagerChanged.RemoveAll(this);
		people->onManagerChanged.AddWeakLambda(this, [this]() { isDressed = false; });
	}
}

void UPlayerBodySubsystem::Dress(bool isSeated)
{
	if (isDressed && isSeated == wasSeated)
	{
		return;
	}
	const UPeopleSystem* people = GetWorld()->GetGameInstance()->GetSubsystem<UPeopleSystem>();
	FPersonLook look = people ? people->GetManager() : FPersonLook();
	look.hasShorts &= !isSeated || !UPeopleSystem::IsWoman(look);   // no skirt on a mower seat
	UPeopleSystem::Dress(*person, look, false, false);
	person->SetAnimInstanceClass(UPersonAnim::StaticClass());
	isDressed = true;
	wasSeated = isSeated;
}

void UPlayerBodySubsystem::Play(EMove move, float fade)
{
	if (UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance()))
	{
		anim->Play(moves[static_cast<int32>(move)], move != EMove::Pick && move != EMove::Fish, fade);
	}
}

UMowerModelComponent* UPlayerBodySubsystem::FindMachine(const ACharacter& player) const
{
	TArray<AActor*> carried;
	player.GetAttachedActors(carried, true, true);
	for (const AActor* actor : carried)
	{
		if (UMowerModelComponent* model = actor ? actor->FindComponentByClass<UMowerModelComponent>() : nullptr)
		{
			return model;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------- Jobs

bool UPlayerBodySubsystem::DoJob(FName tool)
{
	if (!person || FGolfPrefs::Get().playerView == 2 || UGolfAudioSubsystem::IsIndoors(person->GetOwner()->GetActorLocation()))
	{
		return false;
	}
	job = tool;
	jobTime = tool == TEXT("Grab") ? 1.25f : 2.6f;
	if (UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance()); anim && tool == TEXT("Grab"))
	{
		if (anim->GetPlaying() == moves[static_cast<int32>(EMove::Pick)])
		{
			anim->nowTime = 0.25f;   // the next weed straight after the last one
		}
	}
	return true;
}

void UPlayerBodySubsystem::Fish(float lift, float yaw)
{
	fishing = 0.15f;
	isShowing = false;
	rodLift = lift;
	faceYaw = yaw;
}

void UPlayerBodySubsystem::ShowCatch(float yaw)
{
	fishing = 0.15f;
	isShowing = true;
	faceYaw = yaw;
}

FTransform UPlayerBodySubsystem::GetHeld() const
{
	return person ? FTransform(FRotator(0.0f, -90.0f, 0.0f)) * person->GetSocketTransform(TEXT("club")) : FTransform::Identity;
}

FTransform UPlayerBodySubsystem::GetPalms() const
{
	return person ? FTransform(FVector(41.0, 0.0, 114.0)) * person->GetComponentTransform() : FTransform::Identity;
}

// ---------------------------------------------------------------- Every frame

void UPlayerBodySubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	ACharacter* player = controller ? Cast<ACharacter>(controller->GetPawn()) : nullptr;
	if (!player || !controller->PlayerCameraManager || !world->GetName().Contains(TEXT("Lvl_Course")) || world->IsPaused() || deltaTime <= 0.0f)
	{
		return;
	}
	if (!person || person->GetOwner() != player)
	{
		Build(*player);
	}
	UShoulderCamera* shoulder = Cast<UShoulderCamera>(controller->PlayerCameraManager->FindCameraModifierByClass(UShoulderCamera::StaticClass()));
	if (!shoulder)
	{
		shoulder = Cast<UShoulderCamera>(controller->PlayerCameraManager->AddNewCameraModifier(UShoulderCamera::StaticClass()));
	}
	FGolfPrefs& prefs = FGolfPrefs::Get();
	if (controller->WasInputKeyJustPressed(EKeys::V))
	{
		prefs.playerView = (prefs.playerView + 1) % 3;
		prefs.Changed();
		prefs.Save();
		UGolfAudioSubsystem::Play(this, TEXT("ui_click"), 0.5f);
	}

	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const UCourseDecorSubsystem* garden = world->GetSubsystem<UCourseDecorSubsystem>();
	jobTime = FMath::Max(0.0f, jobTime - deltaTime);
	fishing = FMath::Max(0.0f, fishing - deltaTime);
	const bool isAtWork = jobTime > 0.0f || fishing > 0.0f || (ride && ride->HasBarn() && ride->IsHolding());
	linger = isAtWork ? (job == TEXT("Grab") && jobTime > 0.0f ? 2.2f : 0.7f) : FMath::Max(0.0f, linger - deltaTime);
	// Placing things needs a close look, and there is no room for the camera indoors.
	const bool isBusy = (decor && decor->IsBusy()) || (garden && garden->IsPlacing()) || UGolfAudioSubsystem::IsIndoors(player->GetActorLocation());
	const bool isWanted = !isBusy && prefs.playerView != 2 && (prefs.playerView == 1 || isAtWork || linger > 0.0f);

	if (shoulder)
	{
		shoulder->out = isBusy ? 0.0f : FMath::FInterpConstantTo(shoulder->out, isWanted ? 1.0f : 0.0f, deltaTime, 2.4f);
		const bool isSeated = ride && ride->IsRiding();
		const FVector offset = isSeated ? FVector(-430.0, 0.0, 95.0) : ride && ride->IsHolding() ? FVector(-330.0, 92.0, 48.0) : fishing > 0.0f ? FVector(-245.0, 84.0, 22.0) : jobTime > 0.0f ? FVector(-300.0, 96.0, 38.0) : FVector(-285.0, 62.0, 24.0);
		shoulder->isFront = fishing > 0.0f && isShowing;
		shoulder->offset = FMath::VInterpTo(shoulder->offset, offset, deltaTime, 5.0f);
	}
	isOut = isWanted || (shoulder && shoulder->out > 0.05f);
	const bool isSeen = isOut && (!shoulder || controller->GetViewTarget() != player || shoulder->distance > swapDistance);
	if (person->IsVisible() != isSeen)
	{
		person->SetVisibility(isSeen);
	}
	net->SetVisibility(isSeen && job == TEXT("Net") && jobTime > 0.0f);
	if (isOut)
	{
		Place(*player, ride, deltaTime);
	}
	else
	{
		bodyYaw = static_cast<float>(player->GetActorRotation().Yaw);
	}
}

void UPlayerBodySubsystem::Place(ACharacter& player, const URideSubsystem* ride, float deltaTime)
{
	const bool isSeated = ride && ride->IsRiding();
	const bool isPushing = ride && ride->IsHolding() && !isSeated;
	Dress(isSeated);

	// On a seat they go where the machine goes, tipping with it.
	UMowerModelComponent* machine = isSeated ? FindMachine(player) : nullptr;
	USceneComponent* parent = machine ? static_cast<USceneComponent*>(machine) : player.GetRootComponent();
	if (person->GetAttachParent() != parent)
	{
		person->AttachToComponent(parent, FAttachmentTransformRules::KeepRelativeTransform);
	}

	const float actorYaw = static_cast<float>(player.GetActorRotation().Yaw);
	const FVector velocity = player.GetVelocity();
	const float pace = static_cast<float>(velocity.Size2D());
	UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance());
	float rate = 1.0f;
	float wantedYaw = actorYaw;
	const bool isStill = pace < 25.0f;

	if (isSeated)
	{
		const EGolfMachine driven = ride->GetMachineInUse();
		Play(UMachineSystem::IsMower(driven) ? EMove::DriveLow : EMove::Drive);
		person->SetRelativeLocationAndRotation(GetSeat(driven), FRotator::ZeroRotator);
		bodyYaw = actorYaw;
	}
	else if (fishing > 0.0f)
	{
		wantedYaw = faceYaw;
		Play(isShowing ? EMove::Show : EMove::Fish, isShowing ? 0.4f : 0.3f);
		if (anim && !isShowing)
		{
			anim->nowTime = (rodLift - rodLowest) / 30.0f;   // the rod is where the fishing says it is
			rate = 0.0f;
		}
	}
	else if (isPushing)
	{
		const float ahead = static_cast<float>(FVector::DotProduct(velocity, player.GetActorForwardVector()));
		const float moving = FMath::Abs(ahead) > 20.0f ? ahead : pace;   // sideways steps count too
		const bool isJog = pace > 290.0f;
		Play(isJog ? EMove::PushRun : EMove::Push);
		rate = FMath::Clamp(moving / (isJog ? pushRunPace : pushPace), -1.8f, 1.8f);
	}
	else if (jobTime > 0.0f && (isStill || job == TEXT("Grab")))
	{
		Play(job == TEXT("Rake") ? EMove::Rake : job == TEXT("Net") ? EMove::Net : EMove::Pick);
	}
	else
	{
		jobTime = isStill ? jobTime : 0.0f;
		if (isStill)
		{
			Play(EMove::Idle, 0.3f);
			wantedYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(bodyYaw, actorYaw)) > 55.0f ? actorYaw : bodyYaw;   // the head may look around, the feet follow later
		}
		else
		{
			const bool isJog = pace > 250.0f;
			Play(isJog ? EMove::Run : EMove::Walk);
			rate = FMath::Min(1.9f, pace / (isJog ? runPace : walkPace));
			wantedYaw = static_cast<float>(velocity.Rotation().Yaw);
		}
	}

	if (!isSeated)
	{
		const float turn = FMath::FindDeltaAngleDegrees(bodyYaw, wantedYaw);
		bodyYaw = isPushing ? actorYaw : FRotator::NormalizeAxis(bodyYaw + turn * FMath::Min(1.0f, deltaTime * 11.0f));
		const float feet = -player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.5f;
		person->SetRelativeLocationAndRotation(FVector(isPushing ? 10.0 : 0.0, 0.0, feet), FRotator(0.0f, bodyYaw - actorYaw, 0.0f));
	}
	UPeopleSystem::ShowPart(*person, TEXT("Rake"), job == TEXT("Rake") && jobTime > 0.0f && !isSeated && !isPushing);
	if (anim)
	{
		anim->Advance(deltaTime, rate);
	}
	if (net->IsVisible())
	{
		net->SetWorldTransform(GetHeld());
	}
}

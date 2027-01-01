// Leisure.cpp

#include "World/Leisure.h"
#include "Systems/PeopleSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/HazardSystem.h"
#include "UI/GolfUIManager.h"
#include "UI/LetterPanel.h"
#include "World/PlayerBody.h"
#include "World/RideSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	constexpr float reelSeconds = 1.6f;    // from the pull to the fish hanging at the tip of the rod
	constexpr float landSeconds = 0.55f;   // from there into the hands

	UStaticMesh* LoadLeisureProp(const TCHAR* name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Models/Props/%s.%s"), name, name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UExtrasSystem* GetLeisure(const AActor* actor)
	{
		return actor->GetGameInstance() ? actor->GetGameInstance()->GetSubsystem<UExtrasSystem>() : nullptr;
	}
}

// ---------------------------------------------------------------- Mailbox

AMailbox::AMailbox()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;
	box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	SetRootComponent(box);
	box->SetMobility(EComponentMobility::Movable);
	box->SetCollisionProfileName(TEXT("BlockAll"));
	flag = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flag"));
	flag->SetupAttachment(box);
	flag->SetRelativeLocation(FVector(8.0, 11.5, 118.0));
	flag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AMailbox::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	const UExtrasSystem* extras = GetLeisure(this);
	const bool isHere = extras && extras->HasMailbox();
	if (IsHidden() == isHere)
	{
		SetActorHiddenInGame(!isHere);
		SetActorEnableCollision(isHere);
	}
	flagUp = FMath::FInterpTo(flagUp, extras && extras->HasLetter() ? 1.0f : 0.0f, deltaTime, 5.0f);
	flag->SetRelativeRotation(FRotator(-90.0f * (1.0f - flagUp), 0.0f, 0.0f));
}

bool AMailbox::CanInteract_Implementation(APawn* interactor) const
{
	const UExtrasSystem* extras = GetLeisure(this);
	return extras && extras->HasLetter();
}

FText AMailbox::GetInteractPrompt_Implementation(APawn* interactor) const
{
	return CanInteract_Implementation(interactor) ? NSLOCTEXT("Leisure", "Mail", "Press E to read the mail") : NSLOCTEXT("Leisure", "NoMail", "Nothing in the mailbox today");
}

void AMailbox::Interact_Implementation(APawn* interactor)
{
	UGolfUIManager* ui = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGolfUIManager>() : nullptr;
	if (ui && CanInteract_Implementation(interactor))
	{
		UGolfAudioSubsystem::Play(this, TEXT("paper"), 0.8f);
		ui->ShowPanel(ULetterPanel::StaticClass(), nullptr);
	}
}

// ---------------------------------------------------------------- Fishing

AFishingDock::AFishingDock()
{
	PrimaryActorTick.bCanEverTick = true;
	dock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dock"));
	SetRootComponent(dock);
	dock->SetMobility(EComponentMobility::Movable);
	dock->SetCollisionProfileName(TEXT("BlockAll"));

	// Nobody falls in: two sides and the far end, for people only.
	const auto addRail = [this](const TCHAR* name, const FVector& middle, const FVector& extent)
	{
		UBoxComponent* rail = CreateDefaultSubobject<UBoxComponent>(name);
		rail->SetupAttachment(dock);
		rail->SetRelativeLocation(middle);
		rail->SetBoxExtent(extent);
		rail->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		rail->SetCollisionResponseToAllChannels(ECR_Ignore);
		rail->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	};
	addRail(TEXT("RailLeft"), FVector(212.0, -96.0, 120.0), FVector(342.0, 6.0, 200.0));
	addRail(TEXT("RailRight"), FVector(212.0, 96.0, 120.0), FVector(342.0, 6.0, 200.0));
	addRail(TEXT("RailEnd"), FVector(556.0, 0.0, 120.0), FVector(6.0, 100.0, 200.0));
}

// Hazard boxes and an invisible shore wall keep the player out of the ponds. The ones over the dock are
// off for as long as the player is on it.
void AFishingDock::OpenPond(const APawn* player)
{
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	const bool isWalking = player && GetActorEnableCollision() && !(ride && ride->IsRiding());
	const FVector spot = player ? GetActorTransform().InverseTransformPosition(player->GetActorLocation()) : FVector::ZeroVector;
	if (!isOnDock)
	{
		if (!isWalking || spot.X < -260.0 || spot.X > 560.0 || FMath::Abs(spot.Y) > 90.0)
		{
			return;
		}
		TArray<FOverlapResult> found;
		FCollisionQueryParams query;
		query.AddIgnoredActor(this);
		query.AddIgnoredActor(player);
		GetWorld()->OverlapMultiByChannel(found, GetActorLocation() + GetActorForwardVector() * 230.0, GetActorQuat(), ECC_Pawn, FCollisionShape::MakeBox(FVector(330.0, 88.0, 120.0)), query);
		for (const FOverlapResult& other : found)
		{
			// The hazard box, and the invisible wall along the shore.
			UPrimitiveComponent* box = other.GetComponent();
			if (box && box->GetOwner() && !box->GetOwner()->IsA<APawn>() && (box->IsA<UBoxComponent>() || box->GetCollisionProfileName() == TEXT("InvisibleWall")))
			{
				openedPond.Emplace(box, box->GetCollisionEnabled());
				box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		isOnDock = true;
		return;
	}
	if (isWalking && spot.X > -300.0 && spot.X < 600.0 && FMath::Abs(spot.Y) < 100.0)
	{
		return;
	}
	for (const auto& opened : openedPond)
	{
		if (opened.Key.IsValid())
		{
			opened.Key->SetCollisionEnabled(opened.Value);
		}
	}
	openedPond.Reset();
	isOnDock = false;
}

bool AFishingDock::CanInteract_Implementation(APawn* interactor) const
{
	const UExtrasSystem* extras = GetLeisure(this);
	const UHazardSystem* hazards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHazardSystem>() : nullptr;
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	return step == EStep::Idle && extras && hazards && extras->CanFishToday() && hazards->GetWaterCondition(holeNumber) >= UHazardSystem::waterAttentionThreshold && !(ride && ride->IsHolding());
}

FText AFishingDock::GetInteractPrompt_Implementation(APawn* interactor) const
{
	if (step != EStep::Idle)
	{
		return FText::GetEmpty();   // the fishing prompt takes over
	}
	if (CanInteract_Implementation(interactor))
	{
		return NSLOCTEXT("Leisure", "Cast", "Press E to cast a line");
	}
	const UExtrasSystem* extras = GetLeisure(this);
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	return extras && !extras->CanFishToday() ? NSLOCTEXT("Leisure", "Done", "The fish have had enough for today")
		: ride && ride->IsHolding() ? NSLOCTEXT("Leisure", "Hands", "You need both hands free to fish")
		: NSLOCTEXT("Leisure", "Dirty", "Nothing bites in water this dirty. Clean the pond first");
}

void AFishingDock::Interact_Implementation(APawn* interactor)
{
	UCameraComponent* camera = interactor ? interactor->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!camera || !CanInteract_Implementation(interactor))
	{
		return;
	}
	if (!rod || rod->GetAttachParent() != camera)
	{
		const auto add = [this](USceneComponent* parent, const TCHAR* mesh)
		{
			UStaticMeshComponent* part = NewObject<UStaticMeshComponent>(this);
			part->SetStaticMesh(LoadLeisureProp(mesh));
			part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			part->SetCastShadow(false);
			part->SetupAttachment(parent);
			part->RegisterComponent();
			return part;
		};
		rod = add(camera, TEXT("SM_FishRod"));
		prize = add(camera, TEXT("SM_Fish_0"));
		hands = add(camera, TEXT("SM_Fish_0"));
		hands->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/Mower/SM_Hands_Fish.SM_Hands_Fish"), nullptr, LOAD_NoWarn | LOAD_Quiet));
		UPeopleSystem::PaintSleeves(hands);
		hands->SetVisibility(false);
		prize->SetVisibility(false);
		bobber = add(dock, TEXT("SM_Bobber"));
		bobber->SetAbsolute(true, true, true);
		bobber->SetWorldScale3D(FVector(1.7));
		line = add(dock, TEXT("SM_Bobber"));
		line->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		line->SetAbsolute(true, true, true);
	}
	castFrom = camera->GetComponentLocation() + camera->GetForwardVector() * 120.0;
	// Out over the pond, in the direction they look but always off the end of the dock.
	FVector ahead = camera->GetForwardVector().GetSafeNormal2D();
	const FVector out = GetActorForwardVector().GetSafeNormal2D();
	ahead = FVector::DotProduct(ahead, out) > 0.45 ? ahead : out;
	castTo = GetActorLocation() + out * 560.0 + ahead * FMath::FRandRange(380.0, 620.0);
	castTo.Z = waterZ;
	isKeyHeld = true;
	ShowParts(true);
	SetStep(EStep::Cast);
	UGolfAudioSubsystem::Play(this, TEXT("golf_putt"), 0.35f, 0.05f);
}

void AFishingDock::SetStep(EStep next)
{
	step = next;
	stepTime = 0.0f;
	hasNibbled = false;
	if (next == EStep::Wait)
	{
		biteAfter = FMath::FRandRange(3.0f, 9.0f);
	}
}

void AFishingDock::ShowParts(bool isShown)
{
	for (UStaticMeshComponent* part : { rod.Get(), bobber.Get(), line.Get() })
	{
		if (part)
		{
			part->SetVisibility(isShown);
		}
	}
	for (UStaticMeshComponent* part : { prize.Get(), hands.Get() })
	{
		if (part)
		{
			part->SetVisibility(false);
		}
	}
}

void AFishingDock::HangFish(const FVector& under, float clock)
{
	// Nose up, turning a little on the line.
	const FRotator hang(90.0f, 0.0f, 0.0f);
	const FQuat swing = FQuat(FVector::UpVector, FMath::DegreesToRadians(rod->GetComponentRotation().Yaw + 90.0f + 38.0f * FMath::Sin(clock * 3.1f))) * FQuat(FVector::ForwardVector, FMath::Sin(clock * 15.0f) * 0.13f);
	prize->SetWorldLocationAndRotation(under - swing.RotateVector(FVector(0.0, 0.0, fishHalf + 6.0)), swing * hang.Quaternion());
}

void AFishingDock::Finish()
{
	ShowParts(false);
	words.Reset();
	SetStep(EStep::Idle);
}

// On the dock with the water in front of them, and nothing else going on.
bool AFishingDock::IsLookingOut() const
{
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const UGolfUIManager* ui = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGolfUIManager>() : nullptr;
	if (!isOnDock || !controller || !controller->GetPawn() || (ui && ui->IsPanelOpen()))
	{
		return false;
	}
	const FVector spot = GetActorTransform().InverseTransformPosition(controller->GetPawn()->GetActorLocation());
	const FVector gaze = controller->GetControlRotation().Vector();
	return spot.X > 60.0 && FVector::DotProduct(gaze.GetSafeNormal2D(), GetActorForwardVector()) > 0.35;
}

FText AFishingDock::GetHudPrompt(const UWorld* world)
{
	for (TActorIterator<AFishingDock> it(world); it; ++it)
	{
		switch (it->step)
		{
		case EStep::Idle:
			if (it->IsLookingOut())
			{
				return it->GetInteractPrompt_Implementation(nullptr);
			}
			break;
		case EStep::Wait: return NSLOCTEXT("Leisure", "Waiting", "Wait until the bobber goes under");
		case EStep::Bite: return NSLOCTEXT("Leisure", "Pull", "Press E to pull!");
		case EStep::Show: return FText::FromString(it->words);
		default: break;
		}
	}
	return FText::GetEmpty();
}

void AFishingDock::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* player = controller ? controller->GetPawn() : nullptr;
	OpenPond(player);
	if (step == EStep::Idle)
	{
		// E works while looking out over the water too, not only at the boards.
		if (IsLookingOut() && controller->WasInputKeyJustPressed(EKeys::E) && CanInteract_Implementation(controller->GetPawn()))
		{
			Interact_Implementation(controller->GetPawn());
		}
		return;
	}
	UExtrasSystem* extras = GetLeisure(this);
	if (!player || !extras || !rod || FVector::DistSquared2D(player->GetActorLocation(), GetActorLocation() + GetActorForwardVector() * 300.0) > FMath::Square(620.0))
	{
		Finish();   // walked off with the line in the water
		return;
	}
	stepTime += deltaTime;
	isKeyHeld = isKeyHeld && controller->IsInputKeyDown(EKeys::E);
	const bool isPulled = !isKeyHeld && controller->WasInputKeyJustPressed(EKeys::E);
	const float clock = GetWorld()->GetTimeSeconds();
	// Their own character holds the rod, unless they play through their own eyes.
	UPlayerBodySubsystem* body = UPlayerBodySubsystem::Get(this);
	const float faceYaw = static_cast<float>((castTo - player->GetActorLocation()).Rotation().Yaw);
	if (body)
	{
		step == EStep::Show && prize->IsVisible() ? body->ShowCatch(faceYaw) : body->Fish(rodLift, faceYaw);
	}
	const bool isInBody = body && body->IsOut();
	FVector floatAt = castTo + FVector(0.0, 0.0, FMath::Sin(clock * 1.9f) * 1.4f);
	float lift = 0.0f;   // of the rod, in degrees

	switch (step)
	{
	case EStep::Cast:
	{
		const float t = FMath::Min(1.0f, stepTime / 0.8f);
		floatAt = FMath::Lerp(castFrom, castTo, t) + FVector(0.0, 0.0, 190.0 * 4.0 * t * (1.0 - t));
		lift = 34.0f * FMath::Sin(PI * FMath::Min(1.0f, stepTime / 0.45f)) - 8.0f * t;
		if (t >= 1.0f)
		{
			UGolfAudioSubsystem::PlayAt(this, TEXT("splash"), castTo, 0.5f);
			SetStep(EStep::Wait);
		}
		break;
	}
	case EStep::Wait:
		// One or two small dips first.
		if (stepTime > biteAfter - 1.3f && !hasNibbled)
		{
			hasNibbled = true;
		}
		floatAt.Z -= hasNibbled ? FMath::Max(0.0f, FMath::Sin((stepTime - biteAfter + 1.3f) * 7.0f)) * 4.0f : 0.0f;
		if (stepTime >= biteAfter)
		{
			UGolfAudioSubsystem::PlayAt(this, TEXT("splash"), castTo, 0.8f);
			SetStep(EStep::Bite);
		}
		else if (isPulled)
		{
			words = TEXT("Too soon. Wait until it goes right under");
			UGolfAudioSubsystem::Play(this, TEXT("reel"), 0.6f);
			ShowParts(false);
			SetStep(EStep::Show);
		}
		break;
	case EStep::Bite:
		floatAt.Z -= 11.0 + 3.0 * FMath::Sin(clock * 23.0f);
		lift = -9.0f + 2.0f * FMath::Sin(clock * 31.0f);
		if (isPulled)
		{
			UGolfAudioSubsystem::Play(this, TEXT("reel"), 0.8f);
			const UExtrasSystem::FCatch result = extras->Catch();
			const FString name = UExtrasSystem::fish[result.kind].name;
			words = result.kind == UExtrasSystem::goldenKoi
				? FString::Printf(TEXT("The golden koi, %.1f inches! You let it go. Everybody will hear about this"), result.inches)
				: FString::Printf(TEXT("%s, %.1f inches.  Sold for $%d%s"), *(name.Left(1).ToUpper() + name.Mid(1)), result.inches, result.cash, result.isRecord ? TEXT(".  Your biggest yet!") : TEXT(""));
			isCheering = result.kind == UExtrasSystem::goldenKoi || result.isRecord;
			if (UStaticMesh* mesh = LoadLeisureProp(*FString::Printf(TEXT("SM_Fish_%d"), result.kind)))
			{
				prize->SetStaticMesh(mesh);
				const float half = FMath::Max(5.0f, static_cast<float>(mesh->GetBounds().BoxExtent.X));
				const float scale = FMath::Clamp(result.inches * 2.54f / (half * 2.0f), 0.5f, 1.4f);
				prize->SetRelativeScale3D(FVector(scale));
				fishHalf = half * scale;
			}
			SetStep(EStep::Reel);
		}
		else if (stepTime > 1.5f)
		{
			extras->LoseFish();
			words = TEXT("It got away");
			ShowParts(false);
			SetStep(EStep::Show);
		}
		break;
	case EStep::Reel:
		// The rod bends back and the line comes up out of the water with the fish on it.
		lift = 15.0f * FMath::SmoothStep(0.0f, 1.0f, stepTime / 1.3f) + 2.0f * FMath::Sin(clock * 27.0f) * (1.0f - FMath::Min(1.0f, stepTime / 1.3f));
		if (stepTime >= reelSeconds)
		{
			hungAt = isInBody ? prize->GetComponentTransform() : prize->GetComponentTransform().GetRelativeTransform(rod->GetAttachParent()->GetComponentTransform());
			UGolfAudioSubsystem::Play(this, TEXT("splash"), 0.4f);
			UGolfAudioSubsystem::Play(this, isCheering ? TEXT("goal_done") : TEXT("cash_gain"), 0.7f);
			SetStep(EStep::Show);
		}
		break;
	case EStep::Show:
	{
		if (stepTime > landSeconds + 3.0f || (stepTime > landSeconds + 0.4f && isPulled) || (!prize->IsVisible() && stepTime > 3.4f))
		{
			Finish();
			return;
		}
		if (!prize->IsVisible())
		{
			return;   // it got away
		}
		// Off the line and into both hands.
		const float t = FMath::SmoothStep(0.0f, 1.0f, stepTime / landSeconds);
		const FVector held(74.0, 2.0, -25.0 + 1.2 * FMath::Sin(clock * 2.1f));
		const FQuat across = FRotator(FMath::Sin(clock * 8.0f) * 2.5f, 90.0f + FMath::Sin(clock * 1.4f) * 7.0f, -14.0f).Quaternion();
		if (isInBody)
		{
			// Down off the line, into their two open hands.
			const FTransform palms = body->GetPalms();
			const FQuat flat = palms.GetRotation() * FRotator(FMath::Sin(clock * 8.0f) * 2.5f, 90.0f, 0.0f).Quaternion();
			prize->SetWorldLocationAndRotation(FMath::Lerp(hungAt.GetLocation(), palms.GetLocation(), t), FQuat::Slerp(hungAt.GetRotation(), flat, t));
			lift = 15.0f * (1.0f - t);
			if (t >= 0.5f && rod->IsVisible())
			{
				rod->SetVisibility(false);
				bobber->SetVisibility(false);
				line->SetVisibility(false);
			}
			break;
		}
		prize->SetRelativeLocationAndRotation(FMath::Lerp(hungAt.GetLocation(), held, t) + FVector(0.0, 0.0, 9.0 * FMath::Sin(PI * t)), FQuat::Slerp(hungAt.GetRotation(), across, t));
		const float ready = FMath::SmoothStep(0.25f, 1.0f, stepTime / landSeconds);
		hands->SetVisibility(hands->GetStaticMesh() != nullptr);
		hands->SetRelativeLocationAndRotation(held + FVector(0.0, 0.0, -38.0 * (1.0 - ready)), FRotator::ZeroRotator);
		lift = 15.0f * (1.0f - t);
		if (t >= 1.0f && rod->IsVisible())
		{
			rod->SetVisibility(false);
			bobber->SetVisibility(false);
			line->SetVisibility(false);
		}
		break;
	}
	default:
		return;
	}

	rodLift = lift;
	if (isInBody)
	{
		rod->SetWorldTransform(body->GetHeld());
	}
	else
	{
		rod->SetRelativeLocationAndRotation(FVector(44.0, 21.0, -27.0), FRotator(17.0f + lift, -7.0f, 0.0f));
	}
	if (step == EStep::Reel || (step == EStep::Show && prize->IsVisible()))
	{
		// Up to just below the tip of the rod, never at the player.
		const FVector tipNow = rod->GetComponentTransform().TransformPosition(FVector(210.0, 0.0, 10.0));
		const float t = step == EStep::Show ? 1.0f : FMath::SmoothStep(0.0f, 1.0f, stepTime / (reelSeconds - 0.25f));
		const FVector top = tipNow - FVector(0.0, 0.0, 34.0);
		floatAt = FMath::Lerp(castTo, top, t);
		floatAt.Z = FMath::Lerp(castTo.Z, top.Z, FMath::Pow(t, 1.25f));
		if (step == EStep::Reel)
		{
			prize->SetVisibility(true);
			HangFish(floatAt, clock);
		}
	}
	bobber->SetWorldLocation(floatAt);
	bobber->SetWorldRotation(FRotator(FMath::Sin(clock * 1.3f) * 7.0f, 0.0f, FMath::Sin(clock * 1.7f) * 7.0f));
	// A thin line from the tip of the rod to the bobber.
	const FVector tip = rod->GetComponentTransform().TransformPosition(FVector(210.0, 0.0, 10.0));
	const FVector end = floatAt + FVector(0.0, 0.0, 18.0);
	line->SetWorldLocationAndRotation((tip + end) * 0.5, FRotationMatrix::MakeFromZ(end - tip).Rotator());
	line->SetWorldScale3D(FVector(0.004, 0.004, FVector::Dist(tip, end) / 100.0));
}

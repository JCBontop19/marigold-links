// GuestGolfer.cpp

#include "World/GuestGolfer.h"
#include "World/GolferPath.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GuestSystem.h"
#include "UI/ThoughtBubble.h"
#include "UI/GolfPrefs.h"
#include "GameFramework/PlayerController.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Data/GolfData.h"
#include "Engine/GameInstance.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float swingSeconds = 1.6f;
	constexpr float strideCm = 45.0f;
}

AGuestGolfer::AGuestGolfer()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(root);

	// Pivots: legs at the hip, arms and club at the shoulders. The Blueprint can move them.
	auto makePart = [this, root](const TCHAR* name, const FVector& location)
	{
		UStaticMeshComponent* part = CreateDefaultSubobject<UStaticMeshComponent>(name);
		part->SetupAttachment(root);
		part->SetRelativeLocation(location);
		part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		part->SetCanEverAffectNavigation(false);
		return part;
	};
	body = makePart(TEXT("Body"), FVector(0.0f, 0.0f, 80.0f));
	head = makePart(TEXT("Head"), FVector(0.0f, 0.0f, 142.0f));
	hat = makePart(TEXT("Hat"), FVector(0.0f, 0.0f, 142.0f));
	legLeft = makePart(TEXT("LegLeft"), FVector(0.0f, -11.0f, 82.0f));
	legRight = makePart(TEXT("LegRight"), FVector(0.0f, 11.0f, 82.0f));
	arms = makePart(TEXT("Arms"), FVector(0.0f, 0.0f, 128.0f));
	club = makePart(TEXT("Club"), FVector(0.0f, 0.0f, 128.0f));

	shirtColors = { FLinearColor(0.80f, 0.25f, 0.20f), FLinearColor(0.15f, 0.35f, 0.65f), FLinearColor(0.90f, 0.55f, 0.10f),
		FLinearColor(0.85f, 0.80f, 0.70f), FLinearColor(0.45f, 0.20f, 0.50f), FLinearColor(0.10f, 0.45f, 0.45f) };
	trouserColors = { FLinearColor(0.55f, 0.42f, 0.27f), FLinearColor(0.08f, 0.10f, 0.18f), FLinearColor(0.70f, 0.68f, 0.62f) };
	skinColors = { FLinearColor(0.75f, 0.48f, 0.33f), FLinearColor(0.45f, 0.24f, 0.13f), FLinearColor(0.85f, 0.62f, 0.48f), FLinearColor(0.22f, 0.11f, 0.06f) };
}

void AGuestGolfer::Tint(UStaticMeshComponent* part, const FLinearColor& color, int32 slot)
{
	if (part && part->GetStaticMesh() && slot < part->GetNumMaterials())
	{
		if (UMaterialInstanceDynamic* material = part->CreateDynamicMaterialInstance(slot))
		{
			material->SetVectorParameterValue(TEXT("Color"), color);
		}
	}
}

void AGuestGolfer::StartRound(AGolferPath* inPath, float sideOffsetCm, float startDelay)
{
	if (!inPath || !inPath->GetSpline())
	{
		Destroy();
		return;
	}
	path = inPath;
	sideOffset = sideOffsetCm;
	waitTime = startDelay;
	pathLength = inPath->GetSpline()->GetSplineLength();

	// Tee shot, one or two on the way, then the putt.
	stops.Add(0.0f);
	stops.Add(pathLength * FMath::FRandRange(0.42f, 0.55f));
	if (pathLength > 8000.0f)
	{
		stops.Add(pathLength * FMath::FRandRange(0.72f, 0.82f));
	}
	stops.Add(pathLength * 0.985f);

	static const TCHAR* regulars[] = { TEXT("Walter"), TEXT("June"), TEXT("Agnes"), TEXT("Desmond"), TEXT("Rosa"), TEXT("Clyde"), TEXT("Hattie"), TEXT("Omar") };
	const int32 regular = FMath::RandHelper(4 * UE_ARRAY_COUNT(regulars));
	const bool isRegular = regular < UE_ARRAY_COUNT(regulars);
	const FRandomStream look(isRegular ? GetTypeHash(FString(regulars[regular])) : FMath::Rand());
	auto pick = [&look](const TArray<FLinearColor>& colors)
	{
		return colors.Num() > 0 ? colors[look.RandHelper(colors.Num())] : FLinearColor::White;
	};
	regularName = isRegular ? FString(regulars[regular]) : FString();
	const FLinearColor shirt = pick(shirtColors);
	const FLinearColor trousers = pick(trouserColors);
	Tint(body, shirt);
	Tint(arms, shirt);
	Tint(hat, pick(shirtColors));
	Tint(legLeft, trousers);
	Tint(legRight, trousers);

	// Slot 1 on the body and arms is skin (neck and hands).
	const FLinearColor skin = pick(skinColors);
	Tint(head, skin);
	Tint(body, skin, 1);
	Tint(arms, skin, 1);

	SetActorScale3D(FVector(FMath::FRandRange(0.94f, 1.06f)));
	PlaceOnPath(0.0f);
}

bool AGuestGolfer::FindGround(const UWorld* world, const FVector& location, float& outZ)
{
	if (!world)
	{
		return false;
	}
	// Every hit, not just the first: tree canopies are above the ground.
	// Bridges carry the GolferGround actor tag, so golfers walk on them.
	TArray<FHitResult> hits;
	const FVector start(location.X, location.Y, location.Z + 3000.0f);
	const FVector end(location.X, location.Y, location.Z - 3000.0f);
	world->LineTraceMultiByObjectType(hits, start, end, FCollisionObjectQueryParams(ECC_WorldStatic));
	for (const FHitResult& hit : hits)
	{
		const AActor* actor = hit.GetActor();
		if (actor && (actor->ActorHasTag(TEXT("GolferGround")) || actor->GetClass()->GetName().Contains(TEXT("Landscape"))))
		{
			outZ = hit.ImpactPoint.Z;
			return true;
		}
	}
	return false;
}

void AGuestGolfer::PlaceOnPath(float deltaTime)
{
	const AGolferPath* route = path.Get();
	const USplineComponent* spline = route ? route->GetSpline() : nullptr;
	if (!spline)
	{
		return;
	}

	const FVector direction = spline->GetDirectionAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World).GetSafeNormal2D();
	const FVector side(-direction.Y, direction.X, 0.0f);
	FVector location = spline->GetLocationAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World) + side * sideOffset;

	groundTimer -= deltaTime;
	if (groundTimer <= 0.0f)
	{
		groundTimer = 0.15f;
		float z = 0.0f;
		if (FindGround(GetWorld(), location, z))
		{
			groundZ = z;
			if (!hasGround)
			{
				smoothZ = z;
				hasGround = true;
			}
		}
	}
	smoothZ = FMath::FInterpTo(smoothZ, groundZ, deltaTime, 10.0f);
	location.Z = hasGround ? smoothZ : location.Z;

	// Side-on to the target while playing a shot, like a real stance.
	const float targetYaw = direction.Rotation().Yaw + (walkDirection < 0.0f ? 180.0f : 0.0f) + (swingTime >= 0.0f ? 90.0f : 0.0f);
	const FRotator target(0.0f, targetYaw, 0.0f);
	const FRotator rotation = deltaTime > 0.0f ? FMath::RInterpTo(GetActorRotation(), target, deltaTime, 6.0f) : target;
	SetActorLocationAndRotation(location, rotation);
}

// The same person always looks the same.
void AGuestGolfer::Dress(int32 seed)
{
	const FRandomStream random(seed);
	const FLinearColor shirt(0.13f, 0.30f, 0.12f);   // everybody who works here wears green
	const FLinearColor trousers(0.42f, 0.30f, 0.17f);
	const FLinearColor skin = skinColors.Num() > 0 ? skinColors[random.RandHelper(skinColors.Num())] : FLinearColor::White;
	Tint(body, shirt);
	Tint(arms, shirt);
	Tint(hat, FLinearColor(0.80f, 0.55f, 0.20f));
	Tint(legLeft, trousers);
	Tint(legRight, trousers);
	Tint(head, skin);
	Tint(body, skin, 1);
	Tint(arms, skin, 1);
	SetActorScale3D(FVector(random.FRandRange(0.95f, 1.06f)));
}

void AGuestGolfer::StartWork(AGolferPath* inPath, const FString& staffName, bool hasMower)
{
	if (!inPath || !inPath->GetSpline())
	{
		Destroy();
		return;
	}
	isWorker = true;
	path = inPath;
	pathLength = inPath->GetSpline()->GetSplineLength();
	const int32 seed = GetTypeHash(staffName);
	distance = pathLength * FMath::Frac(FMath::Abs(static_cast<float>(seed % 1000)) * 0.00137f + 0.2f);
	sideOffset = (seed % 2 ? 1.0f : -1.0f) * 420.0f;   // out of the way of the golfers
	Dress(seed);
	if (UStaticMesh* rake = LoadObject<UStaticMesh>(nullptr, hasMower ? TEXT("/Game/Models/Jobs/SM_StaffMower.SM_StaffMower") : TEXT("/Game/Models/Jobs/SM_StaffRake.SM_StaffRake"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		club->SetStaticMesh(rake);
		isPushing = hasMower;
	}
	PlaceOnPath(0.0f);
}

void AGuestGolfer::StartPost(const FString& staffName)
{
	isWorker = true;
	Dress(GetTypeHash(staffName));
	club->SetVisibility(false);
}

void AGuestGolfer::TickWork(float deltaTime)
{
	age += deltaTime;
	if (!path.IsValid())
	{
		// Behind a counter: a little breathing and a look around.
		head->SetRelativeRotation(FRotator(0.0f, FMath::Sin(age * 0.5f) * 22.0f, 0.0f));
		hat->SetRelativeRotation(head->GetRelativeRotation());
		arms->SetRelativeRotation(FRotator(FMath::Sin(age * 1.3f) * 4.0f, 0.0f, 0.0f));
		return;
	}
	const bool isWorking = workTime > 0.0f;
	if (isWorking)
	{
		workTime -= isPushing ? deltaTime * 4.0f : deltaTime;   // hardly stands still with a mower
	}
	else
	{
		const float before = distance;
		distance += walkSpeedCm * 0.8f * walkDirection * deltaTime;
		if (distance <= pathLength * 0.06f || distance >= pathLength * 0.94f)
		{
			distance = FMath::Clamp(distance, pathLength * 0.06f, pathLength * 0.94f);
			walkDirection = -walkDirection;
			workTime = 4.0f;
		}
		else if (FMath::FloorToInt(before / 900.0f) != FMath::FloorToInt(distance / 900.0f))
		{
			workTime = FMath::FRandRange(3.0f, 7.0f);
		}
	}
	PlaceOnPath(deltaTime);

	const float legAngle = isWorking ? 0.0f : FMath::Sin(distance / strideCm * PI) * 28.0f;
	legLeft->SetRelativeRotation(FRotator(legAngle, 0.0f, 0.0f));
	legRight->SetRelativeRotation(FRotator(-legAngle, 0.0f, 0.0f));
	if (isPushing)
	{
		arms->SetRelativeRotation(FRotator(10.0f, 0.0f, 0.0f));   // hands on the bar
		club->SetRelativeRotation(FRotator::ZeroRotator);
		return;
	}
	const FRotator raking(isWorking ? -8.0f + FMath::Sin(age * 3.4f) * 13.0f : 14.0f, 0.0f, 0.0f);
	arms->SetRelativeRotation(raking);
	club->SetRelativeRotation(raking);
}

void AGuestGolfer::HitBall(bool isPutt)
{
	const AGolferPath* route = path.Get();
	const APawn* player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!FGolfPrefs::Get().showBallFlight || !route || !player || FVector::DistSquared(player->GetActorLocation(), GetActorLocation()) > FMath::Square(15000.0))
	{
		return;
	}
	if (!ball)
	{
		ball = NewObject<UStaticMeshComponent>(this);
		ball->SetupAttachment(GetRootComponent());
		ball->SetAbsolute(true, true, true);
		ball->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/Jobs/SM_GolfBall.SM_GolfBall"), nullptr, LOAD_NoWarn | LOAD_Quiet));
		if (UMaterialInterface* white = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/Jobs/M_BallWhite.M_BallWhite"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			ball->SetMaterial(0, white);   // glows a little, so it reads against the sky
		}
		ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ball->SetCastShadow(false);
		ball->RegisterComponent();
	}
	const float target = stops.IsValidIndex(nextStop + 1) ? stops[nextStop + 1] : pathLength;
	ballFrom = GetActorLocation() + GetActorForwardVector() * 55.0;
	ballTo = route->GetSpline()->GetLocationAtDistanceAlongSpline(target, ESplineCoordinateSpace::World);
	float z = 0.0f;
	if (FindGround(GetWorld(), ballTo, z))
	{
		ballTo.Z = z + 4.0;
	}
	const float length = static_cast<float>(FVector::Dist2D(ballFrom, ballTo));
	ballHeight = isPutt ? 0.0f : FMath::Clamp(length * 0.2f, 150.0f, 2600.0f);
	ballSeconds = isPutt ? 1.4f : FMath::Clamp(length / 4500.0f, 1.3f, 4.5f);
	ballTime = 0.0f;
	ball->SetVisibility(true);
}

void AGuestGolfer::TickBall(float deltaTime)
{
	if (ballTime < 0.0f || !ball)
	{
		return;
	}
	ballTime += deltaTime;
	const float t = FMath::Min(1.0f, ballTime / ballSeconds);
	FVector place = FMath::Lerp(ballFrom, ballTo, t);
	place.Z += ballHeight * 4.0f * t * (1.0f - t);
	ball->SetWorldLocation(place);
	// Bigger far away, or nobody could follow it.
	const APlayerController* controller = UGameplayStatics::GetPlayerController(this, 0);
	FVector eye = place;
	FRotator look;
	if (controller)
	{
		controller->GetPlayerViewPoint(eye, look);
	}
	ball->SetWorldScale3D(FVector(FMath::Clamp(FVector::Dist(eye, place) / 1500.0, 1.0, 6.0)));
	if (ballTime > ballSeconds + 2.5f)
	{
		ball->SetVisibility(false);
		ballTime = -1.0f;
	}
}

void AGuestGolfer::SayThought()
{
	constexpr float readableCm = 2600.0f;
	constexpr float chance = 0.5f;
	const APawn* player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr;
	const AGolferPath* route = path.Get();
	if (bubble || !player || !guests || !route || FMath::FRand() > chance
		|| FVector::DistSquared(player->GetActorLocation(), GetActorLocation()) > FMath::Square(readableCm))
	{
		return;
	}
	UThoughtBubble* words = CreateWidget<UThoughtBubble>(GetGameInstance(), UThoughtBubble::StaticClass());
	if (!words)
	{
		return;
	}
	words->thought = (regularName.IsEmpty() ? FString() : regularName + TEXT(": ")) + guests->GetThought(route->holeNumber);
	bubble = NewObject<UWidgetComponent>(this);
	bubble->SetupAttachment(GetRootComponent());
	bubble->SetRelativeLocation(FVector(0.0, 0.0, 190.0));
	bubble->SetWidgetSpace(EWidgetSpace::Screen);
	bubble->SetDrawAtDesiredSize(true);
	bubble->SetPivot(FVector2D(0.5, 1.0));
	bubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	bubble->SetWidget(words);
	bubble->RegisterComponent();
	bubbleTime = 4.5f;
}

void AGuestGolfer::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (isWorker)
	{
		TickWork(deltaTime);
		return;
	}
	if (!path.IsValid())
	{
		Destroy();
		return;
	}

	if (bubble)
	{
		bubbleTime -= deltaTime;
		if (bubbleTime <= 0.0f)
		{
			bubble->DestroyComponent();
			bubble = nullptr;
		}
	}

	TickBall(deltaTime);
	bool isWalking = false;
	if (isHurrying)
	{
		swingTime = -1.0f;
		waitTime = 0.0f;
		nextStop = stops.Num();
	}

	if (swingTime >= 0.0f)
	{
		// The swing sound starts with the club coming down, 0.25 s before it meets the ball.
		const bool isPutt = nextStop == stops.Num() - 1;
		const float soundTime = isPutt ? 0.92f : 0.68f;
		if (swingTime < soundTime && swingTime + deltaTime >= soundTime)
		{
			// Driver off the tee on a par 4 or 5. Irons from the fairway and on par 3s.
			const UGameInstance* gameInstance = GetGameInstance();
			const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
			const UHoleData* hole = course ? course->GetHoleData(path->holeNumber) : nullptr;
			const bool isDrive = nextStop == 0 && hole && hole->par >= 4;
			UGolfAudioSubsystem::PlayAt(this, isPutt ? TEXT("golf_putt") : isDrive ? TEXT("golf_drive") : TEXT("golf_swing"),
				GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), isPutt ? 0.6f : 1.0f);
		}
		const float hitTime = isPutt ? 0.95f : 0.93f;
		if (swingTime < hitTime && swingTime + deltaTime >= hitTime)
		{
			HitBall(isPutt);
		}
		swingTime += deltaTime;
		if (swingTime >= swingSeconds)
		{
			swingTime = -1.0f;
			waitTime = FMath::FRandRange(1.0f, 2.5f);   // watch it land
			SayThought();
			++nextStop;
		}
	}
	else if (waitTime > 0.0f)
	{
		waitTime -= deltaTime;
	}
	else if (stops.IsValidIndex(nextStop) && distance >= stops[nextStop])
	{
		swingTime = 0.0f;
	}
	else
	{
		isWalking = true;
		distance += walkSpeedCm * (isHurrying ? 2.0f : 1.0f) * deltaTime;
		if (distance >= pathLength)
		{
			Destroy();
			return;
		}
	}

	PlaceOnPath(deltaTime);

	// Legs
	const float legAngle = isWalking ? FMath::Sin(distance / strideCm * PI) * 28.0f : 0.0f;
	legLeft->SetRelativeRotation(FRotator(legAngle, 0.0f, 0.0f));
	legRight->SetRelativeRotation(FRotator(-legAngle, 0.0f, 0.0f));

	// Arms and club roll across the body: back, through, and hold the finish.
	float swingAngle = 0.0f;
	if (swingTime >= 0.0f)
	{
		const float t = swingTime / swingSeconds;
		const float reach = (nextStop == stops.Num() - 1) ? 0.2f : 1.0f;   // the last one is a putt
		if (t < 0.45f)
		{
			swingAngle = -110.0f * reach * FMath::InterpEaseInOut(0.0f, 1.0f, t / 0.45f, 2.0f);
		}
		else if (t < 0.65f)
		{
			swingAngle = FMath::Lerp(-110.0f, 120.0f, FMath::InterpEaseIn(0.0f, 1.0f, (t - 0.45f) / 0.2f, 2.0f)) * reach;
		}
		else
		{
			swingAngle = 120.0f * reach;
		}
	}
	const FRotator armRotation(isWalking ? legAngle * 0.35f : 0.0f, 0.0f, swingAngle);
	arms->SetRelativeRotation(armRotation);
	club->SetRelativeRotation(armRotation);
}

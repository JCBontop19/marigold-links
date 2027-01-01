// GuestGolfer.cpp

#include "World/GuestGolfer.h"
#include "World/GolferPath.h"
#include "World/HazardLook.h"
#include "Systems/HoleCoverageZone.h"
#include "World/PersonAnim.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/PeopleSystem.h"
#include "UI/ThoughtBubble.h"
#include "UI/GolfPrefs.h"
#include "GameFramework/PlayerController.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Engine/GameInstance.h"
#include "Components/SplineComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// When the club meets the ball, in seconds into each movement, and how far out the ball lies.
	constexpr float swingHitTime = 1.55f;
	constexpr float puttHitTime = 1.66f;
	constexpr float swingBallCm = 95.0f;
	constexpr float puttBallCm = 52.0f;

	// How fast the walking movements cover the ground at normal speed.
	constexpr float walkCmPerSecond = 140.6f;
	constexpr float pushCmPerSecond = 112.5f;

	// Two of the colors in M_Person, for the bag.
	namespace Part { enum { Skin, Shirt, Stripe, Pants, Cap, Hair, Shoes, Glove }; }

	constexpr double mowerHandsCm = 50.0;   // how far in front of them the Push animation holds the handle
}

AGuestGolfer::AGuestGolfer()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(root);

	person = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Person"));
	person->SetupAttachment(root);
	UPeopleSystem::SetUpMesh(*person);
	person->SetCanEverAffectNavigation(false);
	person->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	person->bEnableUpdateRateOptimizations = true;   // far away people move in fewer steps
	person->SetBoundsScale(1.6f);

	gear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gear"));
	gear->SetupAttachment(root);
	gear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	gear->SetCanEverAffectNavigation(false);
	gear->SetVisibility(false);
}

void AGuestGolfer::BeginPlay()
{
	Super::BeginPlay();
	static const TCHAR* names[] = { TEXT("Swing"), TEXT("Putt"), TEXT("Walk"), TEXT("Idle"), TEXT("Hips"), TEXT("Cheer"), TEXT("Sad"), TEXT("Rake"), TEXT("Carry"), TEXT("Push"), TEXT("Sit"), TEXT("Drive"), TEXT("Ready") };
	static_assert(UE_ARRAY_COUNT(names) == static_cast<int32>(EMove::Count));
	for (const TCHAR* name : names)
	{
		moves.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Models/People/AN_%s.AN_%s"), name, name), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
}

UPersonAnim* AGuestGolfer::GetAnim() const
{
	return Cast<UPersonAnim>(person->GetAnimInstance());
}

void AGuestGolfer::Play(EMove move, float fadeSeconds)
{
	UPersonAnim* anim = GetAnim();
	const int32 index = static_cast<int32>(move);
	if (!anim || !moves.IsValidIndex(index))
	{
		return;
	}
	const bool isOnce = move == EMove::Swing || move == EMove::Putt || move == EMove::Cheer || move == EMove::Sad;
	const bool isAnywhere = move == EMove::Idle || move == EMove::Hips || move == EMove::Rake || move == EMove::Ready;   // a group does not breathe in step
	const UAnimSequence* sequence = moves[index];
	anim->Play(moves[index], !isOnce, fadeSeconds, isAnywhere && sequence ? FMath::FRand() * sequence->GetPlayLength() : 0.0f);
}

void AGuestGolfer::Stand()
{
	const UPersonAnim* anim = GetAnim();
	const UAnimSequence* playing = anim ? anim->GetPlaying() : nullptr;
	if (heldItem == TEXT("Iron") || heldItem == TEXT("Putter"))
	{
		Play(EMove::Ready, 0.5f);   // the club stands on the ground beside them
	}
	else if (moves.Num() > 0 && playing != moves[static_cast<int32>(EMove::Idle)] && playing != moves[static_cast<int32>(EMove::Hips)])
	{
		Play(FMath::FRand() < 0.65f ? EMove::Idle : EMove::Hips, 0.45f);
	}
}

void AGuestGolfer::ShowPart(FName slot, bool isShown)
{
	UPeopleSystem::ShowPart(*person, slot, isShown);
}

void AGuestGolfer::Hold(FName item, bool hasBagOnBack)
{
	if (isDressed && item == heldItem && hasBagOnBack == hasBag)
	{
		return;
	}
	isDressed = true;
	heldItem = item;
	hasBag = hasBagOnBack;
	for (const FName slot : { FName(TEXT("Iron")), FName(TEXT("Putter")), FName(TEXT("Rake")) })
	{
		ShowPart(slot, slot == item);
	}
	ShowPart(TEXT("Bag"), hasBagOnBack);
	if (hasBagOnBack && !isWorker)
	{
		gear->SetVisibility(false);
	}
}

UPeopleSystem* AGuestGolfer::GetPeople() const
{
	const UGameInstance* gameInstance = GetGameInstance();
	return gameInstance ? gameInstance->GetSubsystem<UPeopleSystem>() : nullptr;
}

void AGuestGolfer::DressGuest()
{
	if (UPeopleSystem* people = GetPeople())
	{
		FPersonLook look = people->Arrive(guestNumber, regularName);
		look.hasShorts &= cartActor.IsExplicitlyNull() || !UPeopleSystem::IsWoman(look);   // no skirts on a cart seat
		Dress(look, false);
	}
}

void AGuestGolfer::DressStaff(const FString& staffName)
{
	UPeopleSystem* people = GetPeople();
	if (!people)
	{
		return;
	}
	if (uniformName.IsEmpty())
	{
		people->onCrewChanged.AddWeakLambda(this, [this]() { DressStaff(uniformName); });
	}
	uniformName = staffName;
	const FName item = heldItem;
	const bool wasDressed = isDressed;
	Dress(people->MakeStaff(staffName), true);
	if (wasDressed)
	{
		Hold(item, hasBag);
	}
}

void AGuestGolfer::Dress(const FPersonLook& look, bool isStaff)
{
	UPeopleSystem::Dress(*person, look, false, !isStaff);
	if (!GetAnim())
	{
		person->SetAnimInstanceClass(UPersonAnim::StaticClass());
	}
	isDressed = false;   // their hands are empty now
	const FRandomStream size(isStaff ? GetTypeHash(uniformName) : guestNumber);
	SetActorScale3D(isPushing ? FVector::OneVector : FVector(UPeopleSystem::IsWoman(look) ? size.FRandRange(0.92f, 0.98f) : size.FRandRange(0.97f, 1.04f)));
}

void AGuestGolfer::EndPlay(const EEndPlayReason::Type reason)
{
	UPeopleSystem* people = GetPeople();
	if (people && guestNumber != 0)
	{
		people->Leave(guestNumber);
	}
	Super::EndPlay(reason);
}

void AGuestGolfer::SetDownBag()
{
	UStaticMesh* bag = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/People/SM_GolfBag.SM_GolfBag"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const FVector ahead = path.IsValid() ? path->GetSpline()->GetDirectionAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World).GetSafeNormal2D() : -GetActorRightVector();
	const FVector facing(-ahead.Y, ahead.X, 0.0);   // where they look once they stand over the ball
	FVector place = GetActorLocation() - facing * 115.0 - ahead * 45.0;
	float z = 0.0f;
	if (FindGround(GetWorld(), place, z))
	{
		place.Z = FMath::Max(static_cast<double>(z), floorZ);
	}
	gear->SetStaticMesh(bag);
	gear->SetAbsolute(true, true, true);
	gear->SetWorldLocationAndRotation(place, FRotator(0.0, facing.Rotation().Yaw + 60.0, 0.0));
	gear->SetWorldScale3D(FVector::OneVector);
	for (const int32 part : { static_cast<int32>(Part::Shirt), static_cast<int32>(Part::Stripe) })
	{
		const TArray<float>& data = person->GetCustomPrimitiveData().Data;
		if (data.IsValidIndex(part * 4 + 3))
		{
			gear->SetCustomPrimitiveDataVector4(part * 4, FVector4(data[part * 4], data[part * 4 + 1], data[part * 4 + 2], 1.0f));
		}
	}
	gear->SetVisibility(true);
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

	DressGuest();
	Hold(NAME_None, true);
	Stand();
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

void AGuestGolfer::StepAroundSand(float deltaTime)
{
	const USplineComponent* spline = path.IsValid() ? path->GetSpline() : nullptr;
	const UHazardLookSubsystem* hazards = GetWorld()->GetSubsystem<UHazardLookSubsystem>();
	if (!spline || !hazards || isPushing)
	{
		return;   // a mower already has a lane without sand
	}
	detourTimer -= deltaTime;
	if (detourTimer <= 0.0f)
	{
		detourTimer = 0.4f;
		// The smallest step aside that keeps the next ten metres on the grass.
		for (const float aside : { 0.0f, 150.0f, 300.0f, 450.0f, 600.0f, 800.0f, 1000.0f, 1200.0f })
		{
			bool isFound = false;
			for (const float sign : { detour < 0.0f ? -1.0f : 1.0f, detour < 0.0f ? 1.0f : -1.0f })
			{
				bool isClear = true;
				for (float ahead = -100.0f; ahead <= 1000.0f && isClear; ahead += 100.0f)
				{
					const float at = FMath::Clamp(distance + ahead * walkDirection, 0.0f, pathLength);
					const FVector direction = spline->GetDirectionAtDistanceAlongSpline(at, ESplineCoordinateSpace::World).GetSafeNormal2D();
					const FVector spot = spline->GetLocationAtDistanceAlongSpline(at, ESplineCoordinateSpace::World) + FVector(-direction.Y, direction.X, 0.0) * (sideOffset + aside * sign);
					isClear = !hazards->IsSand(FVector2D(spot), 60.0f);
				}
				if (isClear)
				{
					detourWanted = aside * sign;
					isFound = true;
					break;
				}
			}
			if (isFound)
			{
				break;
			}
		}
	}
	detour = FMath::FInterpConstantTo(detour, detourWanted, deltaTime, 95.0f);
}

void AGuestGolfer::FindMowingLane()
{
	workFrom = pathLength * 0.06f;
	workTo = pathLength * 0.94f;
	const USplineComponent* spline = path.IsValid() ? path->GetSpline() : nullptr;
	const UHazardLookSubsystem* hazards = GetWorld()->GetSubsystem<UHazardLookSubsystem>();
	if (!spline)
	{
		return;
	}
	TArray<const AHoleCoverageZone*> fairways;
	for (TActorIterator<AHoleCoverageZone> it(GetWorld()); it; ++it)
	{
		if (it->holeNumber == path->holeNumber && it->stat == EConditionStat::Fairway)
		{
			fairways.Add(*it);
		}
	}
	constexpr float stepCm = 150.0f;
	const float first = sideOffset;
	float longest = 1500.0f;
	for (const float share : { 1.0f, -1.0f, 0.5f, -0.5f, 1.45f, -1.45f, 0.0f, 2.1f, -2.1f })
	{
		float from = -1.0f;
		for (float at = 0.0f; at <= pathLength + stepCm; at += stepCm)
		{
			bool isShort = false;
			if (at <= pathLength)
			{
				const FVector direction = spline->GetDirectionAtDistanceAlongSpline(at, ESplineCoordinateSpace::World).GetSafeNormal2D();
				const FVector2D spot(spline->GetLocationAtDistanceAlongSpline(at, ESplineCoordinateSpace::World) + FVector(-direction.Y, direction.X, 0.0) * first * share);
				isShort = fairways.ContainsByPredicate([&spot](const AHoleCoverageZone* zone) { return zone->Covers(spot, 60.0f); })
					&& !(hazards && hazards->IsSand(spot, 120.0f));
			}
			if (isShort)
			{
				from = from < 0.0f ? at : from;
			}
			else if (from >= 0.0f)
			{
				const float length = at - stepCm - from;
				if (length > longest * 1.05f)
				{
					longest = length;
					sideOffset = first * share;
					workFrom = from + 150.0f;   // the mower is out in front, so stop a little early
					workTo = at - stepCm - 150.0f;
				}
				from = -1.0f;
			}
		}
	}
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
	FVector location = spline->GetLocationAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World) + side * (sideOffset + detour);

	// In view the feet have to stay on the grass, up hill and down, so the ground is checked every frame.
	const bool isInView = IsNearPlayer(6000.0f) || (person && person->WasRecentlyRendered(0.2f));
	groundTimer -= deltaTime;
	if (groundTimer <= 0.0f || isInView)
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
	smoothZ = FMath::FInterpTo(smoothZ, groundZ, deltaTime, isInView ? 45.0f : 10.0f);
	location.Z = hasGround ? smoothZ : location.Z;

	// Side-on to the target while playing a shot, like a real stance.
	const float targetYaw = direction.Rotation().Yaw + (walkDirection < 0.0f ? 180.0f : 0.0f) + (swingTime >= 0.0f ? 90.0f : 0.0f);
	const FRotator target(0.0f, targetYaw, 0.0f);
	const FRotator rotation = deltaTime > 0.0f ? FMath::RInterpTo(GetActorRotation(), target, deltaTime, 6.0f) : target;
	SetActorLocationAndRotation(location, rotation);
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
	isPushing = hasMower;
	workFrom = pathLength * 0.06f;
	workTo = pathLength * 0.94f;
	if (isPushing)
	{
		FindMowingLane();   // only the fairway is mowed
		distance = FMath::Lerp(workFrom, workTo, distance / pathLength);
	}
	DressStaff(staffName);
	Hold(hasMower ? NAME_None : FName(TEXT("Rake")), false);
	if (isPushing)
	{
		// The same walk-behind the player can buy, standing on its own wheels.
		SetActorScale3D(FVector::OneVector);   // everybody has to reach the handle
		mowerRoot = NewObject<USceneComponent>(this);
		mowerRoot->SetMobility(EComponentMobility::Movable);
		mowerRoot->SetupAttachment(GetRootComponent());
		mowerRoot->SetUsingAbsoluteLocation(true);
		mowerRoot->SetUsingAbsoluteRotation(true);
		mowerRoot->RegisterComponent();
		MachineModel::Build(*this, *mowerRoot, EGolfMachine::WalkBehind, false, mowerParts);
	}
	PlaceOnPath(0.0f);
	PlaceMower(0.0f);
}

void AGuestGolfer::PlaceMower(float deltaTime)
{
	if (!mowerRoot)
	{
		return;
	}
	const float yaw = static_cast<float>(GetActorRotation().Yaw);
	const FVector ahead = FRotator(0.0f, yaw, 0.0f).Vector();
	const FVector handle(-86.0, 0.0, 97.0);   // on the mower
	const FVector hands = GetActorLocation() + ahead * mowerHandsCm;
	const auto spotAhead = [&](double reach) { return hands + ahead * reach; };

	// Only as far as the player can see it does every frame matter.
	const FVector before = mowerRoot->GetComponentLocation();
	if (deltaTime <= 0.0f || IsNearPlayer(6000.0f) || !hasGround || person->WasRecentlyRendered(0.2f))
	{
		TArray<const AActor*> ignored;
		ignored.Add(this);
		float pitch = 0.0f;
		float roll = 0.0f;
		FVector place = spotAhead(-handle.X);
		place.Z = MachineModel::StandOnGround(*GetWorld(), EGolfMachine::WalkBehind, FVector(place.X, place.Y, GetActorLocation().Z), yaw, ignored, pitch, roll);
		mowerPitch = deltaTime > 0.0f ? FMath::FInterpTo(mowerPitch, pitch, deltaTime, 35.0f) : pitch;
		mowerRoll = deltaTime > 0.0f ? FMath::FInterpTo(mowerRoll, roll, deltaTime, 35.0f) : roll;
		// Tipping the mower moves the handle: slide it along so the grip stays in their hands.
		const FRotator tip(mowerPitch, yaw, mowerRoll);
		const FVector grip = tip.RotateVector(handle);
		const double slip = FVector::DotProduct(FVector(hands.X, hands.Y, 0.0) - FVector(place.X + grip.X, place.Y + grip.Y, 0.0), ahead);
		place += ahead * slip;
		place.Z = MachineModel::StandOnGround(*GetWorld(), EGolfMachine::WalkBehind, FVector(place.X, place.Y, place.Z), yaw, ignored, pitch, roll);
		mowerRoot->SetWorldLocationAndRotation(place, tip);
	}
	else
	{
		mowerRoot->SetWorldLocation(spotAhead(-handle.X));
	}

	const float rolled = deltaTime > 0.0f ? static_cast<float>(FVector::DotProduct(mowerRoot->GetComponentLocation() - before, ahead)) : 0.0f;
	for (FMachinePart& part : mowerParts)
	{
		UStaticMeshComponent* mesh = part.mesh.Get();
		if (mesh && part.kind == EMachinePart::Wheel && part.radius > 0.0f && FMath::Abs(rolled) < 100.0f)
		{
			part.angle = FMath::Fmod(part.angle + FMath::RadiansToDegrees(rolled / part.radius), 360.0f);
			mesh->SetRelativeRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(part.angle)));
		}
	}
}

void AGuestGolfer::StartPost(const FString& staffName)
{
	isWorker = true;
	DressStaff(staffName);
	Hold(NAME_None, false);
	Stand();
}

void AGuestGolfer::StartPosing(const FPersonLook& look, int32 move)
{
	isPosing = true;
	Dress(look, false);
	const EMove wanted = static_cast<EMove>(FMath::Clamp(move, 0, static_cast<int32>(EMove::Count) - 1));
	Hold(wanted == EMove::Swing ? FName(TEXT("Iron")) : wanted == EMove::Putt ? FName(TEXT("Putter")) : wanted == EMove::Rake || wanted == EMove::Carry ? FName(TEXT("Rake")) : FName(), wanted == EMove::Walk);
	Play(wanted, 0.0f);
	if (UPersonAnim* anim = GetAnim())
	{
		anim->isLoopingNow = true;
	}
}

// golf.People <first> <count> <movement>: strangers in a row in front of the player.
// With first below 0 it is every face in turn, in a polo, then in a quarter-zip.
static FAutoConsoleCommandWithWorldAndArgs GolfPeopleCmd(
	TEXT("golf.People"),
	TEXT("golf.People <first> <count> <movement>: line up people to look at."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		const APlayerController* controller = world ? world->GetFirstPlayerController() : nullptr;
		const APawn* player = controller ? controller->GetPawn() : nullptr;
		UClass* personClass = GetDefault<UGolfSettings>()->golferClass.LoadSynchronous();
		if (!player || !personClass || args.Num() < 2)
		{
			return;
		}
		const int32 first = FCString::Atoi(*args[0]);
		const int32 count = FMath::Clamp(FCString::Atoi(*args[1]), 1, 40);
		const int32 move = args.Num() > 2 ? FCString::Atoi(*args[2]) : 3;
		const FRotator facing(0.0f, player->GetActorRotation().Yaw, 0.0f);
		FActorSpawnParameters params;
		params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < count; ++i)
		{
			FVector place = player->GetActorLocation() + facing.RotateVector(FVector(400.0, (i - (count - 1) * 0.5) * 95.0, 0.0));
			float z = 0.0f;
			place.Z = AGuestGolfer::FindGround(world, place, z) ? z : place.Z;
			FPersonLook look = UPeopleSystem::MakeGolfer(first + i);
			if (first < 0)
			{
				const bool hasZip = i >= UPeopleSystem::faceCount;
				look = UPeopleSystem::MakeGolfer(i + 1);
				look.face = i % UPeopleSystem::faceCount;
				look.hasZip = hasZip;
				look.hasShorts = i % 2 == 1;
				look.hasCap = hasZip;
				look.hair = i % UPeopleSystem::hairCount;
			}
			if (AGuestGolfer* person = world->SpawnActor<AGuestGolfer>(personClass, FTransform(facing + FRotator(0.0f, 180.0f, 0.0f), place), params))
			{
				person->StartPosing(look, move);
			}
		}
	}));

void AGuestGolfer::StartPractice(const FVector& ballSpot, const FVector& target, bool isPutting, float seconds)
{
	isPracticing = true;
	isPuttPractice = isPutting;
	practiceLeft = seconds;
	aim = target;
	DressGuest();
	Hold(isPutting ? TEXT("Putter") : TEXT("Iron"), false);

	// Stand side-on, with the target to the left.
	const FVector ahead = (target - ballSpot).GetSafeNormal2D();
	const FVector facing(-ahead.Y, ahead.X, 0.0);
	FVector place = ballSpot - facing * (isPutting ? puttBallCm : swingBallCm) * GetActorScale3D().X;
	float z = 0.0f;
	place.Z = FindGround(GetWorld(), place, z) ? z : place.Z;
	if (ballSpot.Z > place.Z + 5.0)
	{
		floorZ = place.Z = ballSpot.Z;
	}
	SetActorLocationAndRotation(place, facing.Rotation());
	waitTime = FMath::FRandRange(0.5f, 4.0f);
	SetDownBag();
	Stand();
}

// ---------------------------------------------------------------- Riding

void AGuestGolfer::StartRide(AActor* cart, const FVector& inSeat, bool isDriver, AGolferPath* inPath, const TArray<float>& shots, float sideOffsetCm)
{
	cartActor = cart;
	seat = inSeat;
	isDriving = isDriver;
	path = inPath;
	pathLength = inPath && inPath->GetSpline() ? inPath->GetSpline()->GetSplineLength() : 0.0f;
	stops = shots;
	sideOffset = sideOffsetCm;
	DressGuest();
	TakeSeat();
}

void AGuestGolfer::StartDriving(AActor* cart, const FVector& inSeat, const FString& staffName)
{
	isWorker = true;
	cartActor = cart;
	seat = inSeat;
	isDriving = true;
	DressStaff(staffName);
	TakeSeat();
}

void AGuestGolfer::TakeSeat()
{
	ride = ERide::Seated;
	Hold(NAME_None, false);
	Play(isDriving ? EMove::Drive : EMove::Sit, 0.35f);
	if (AActor* cart = cartActor.Get())
	{
		AttachToActor(cart, FAttachmentTransformRules(EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false));
		SetActorRelativeLocation(seat);
		SetActorRelativeRotation(FRotator::ZeroRotator);
	}
}

void AGuestGolfer::HopOut(int32 shot)
{
	if (ride != ERide::Seated || !stops.IsValidIndex(shot) || !path.IsValid() || isHurrying)
	{
		return;
	}
	nextStop = shot;
	distance = stops[shot];
	ride = ERide::ToBall;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorRotation(FRotator(0.0, GetActorRotation().Yaw, 0.0));
	AddActorWorldOffset(GetActorRightVector() * (isDriving ? -85.0 : 85.0));
	smoothZ = groundZ = static_cast<float>(GetActorLocation().Z);
	hasGround = true;
	groundTimer = 0.0f;
	waitTime = isDriving ? 0.0f : 4.2f;   // the driver plays first
	Hold(nextStop == stops.Num() - 1 ? TEXT("Putter") : TEXT("Iron"), false);
}

bool AGuestGolfer::WalkTo(const FVector& target, float deltaTime)
{
	FVector here = GetActorLocation();
	const FVector offset = (target - here) * FVector(1.0, 1.0, 0.0);
	const double left = offset.Size();
	const float speed = walkSpeedCm * (isHurrying ? 1.6f : 1.1f);
	const double step = FMath::Min(left, static_cast<double>(speed * deltaTime));
	here += offset.GetSafeNormal() * step;
	groundTimer -= deltaTime;
	if (groundTimer <= 0.0f)
	{
		groundTimer = 0.12f;
		FindGround(GetWorld(), here, groundZ);
	}
	smoothZ = FMath::FInterpTo(smoothZ, groundZ, deltaTime, 10.0f);
	here.Z = smoothZ;
	SetActorLocation(here);
	if (left > 25.0)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0, offset.Rotation().Yaw, 0.0), deltaTime, 7.0f));
	}
	Play(EMove::Walk, 0.3f);
	walkRate = speed / walkCmPerSecond;
	return left - step < 6.0;
}

void AGuestGolfer::TickRide(float deltaTime)
{
	const AActor* cart = cartActor.Get();
	if (!cart)
	{
		Destroy();
		return;
	}
	if (ride == ERide::Seated)
	{
		return;
	}
	if (isHurrying && ride != ERide::ToCart)
	{
		swingTime = -1.0f;
		ride = ERide::ToCart;
	}
	const USplineComponent* spline = path.IsValid() ? path->GetSpline() : nullptr;
	const bool isPutt = nextStop == stops.Num() - 1;
	if (ride == ERide::ToBall && spline)
	{
		const FVector direction = spline->GetDirectionAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World).GetSafeNormal2D();
		const FVector spot = spline->GetLocationAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World) + FVector(-direction.Y, direction.X, 0.0) * sideOffset;
		if (WalkTo(spot, deltaTime))
		{
			ride = ERide::Playing;
		}
	}
	else if (ride == ERide::Playing && swingTime >= 0.0f)
	{
		const UCourseManager* course = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCourseManager>() : nullptr;
		const UHoleData* hole = course && path.IsValid() ? course->GetHoleData(path->holeNumber) : nullptr;
		if (TickSwing(deltaTime, isPutt, nextStop == 0 && hole && hole->par >= 4))
		{
			waitTime = FMath::FRandRange(0.8f, 1.6f);
			standTime = 0.0f;
			React();
			SayThought();
			ride = ERide::ToCart;
		}
		PlaceOnPath(deltaTime);
	}
	else if (ride == ERide::Playing)
	{
		waitTime -= deltaTime;
		Stand();
		PlaceOnPath(deltaTime);
		if (waitTime <= 0.0f)
		{
			BeginSwing(isPutt);
		}
	}
	else if (waitTime > 0.0f && !isHurrying)
	{
		waitTime -= deltaTime;   // watch it land first
		standTime -= deltaTime;
		if (standTime <= 0.0f)
		{
			Stand();
		}
	}
	else
	{
		const FVector door = cart->GetActorTransform().TransformPosition(seat + FVector(0.0, isDriving ? -85.0 : 85.0, 0.0));
		if (WalkTo(door, deltaTime))
		{
			TakeSeat();
		}
	}
}

int32 AGuestGolfer::BuySnack()
{
	if (!WantsSnack())
	{
		return 0;
	}
	hasSnack = true;
	static const TCHAR* thanks[] = { TEXT("Oh, a lemonade! Perfect"), TEXT("One pink cone, please"), TEXT("You read my mind"), TEXT("Cookies! Best hole so far"), TEXT("I was hoping you would come by"), TEXT("Keep the change") };
	Say((regularName.IsEmpty() ? FString() : regularName + TEXT(": ")) + thanks[FMath::RandHelper(UE_ARRAY_COUNT(thanks))]);
	return FMath::RandRange(5, 9);
}

void AGuestGolfer::TickPractice(float deltaTime)
{
	practiceLeft -= deltaTime;
	if (swingTime >= 0.0f)
	{
		if (TickSwing(deltaTime, isPuttPractice, false))
		{
			waitTime = FMath::FRandRange(2.5f, 6.0f);
			standTime = 0.0f;
			if (isPuttPractice || FMath::FRand() < 0.3f)
			{
				React();
			}
		}
		return;
	}
	waitTime -= deltaTime;
	standTime -= deltaTime;
	if (standTime <= 0.0f)
	{
		Stand();
	}
	if (isHurrying || (practiceLeft <= 0.0f && !IsNearPlayer(1500.0f)))
	{
		Destroy();   // on their way home, never right in front of the player
	}
	else if (waitTime <= 0.0f)
	{
		BeginSwing(isPuttPractice);
	}
}

void AGuestGolfer::TickWork(float deltaTime)
{
	if (!path.IsValid())
	{
		return;   // behind a counter
	}
	const bool isWorking = workTime > 0.0f;
	if (isWorking)
	{
		workTime -= deltaTime;
	}
	else
	{
		const float before = distance;
		distance += walkSpeedCm * 0.8f * walkDirection * deltaTime;
		if (distance <= workFrom || distance >= workTo)
		{
			walkDirection = distance <= workFrom ? 1.0f : -1.0f;
			distance = FMath::Clamp(distance, workFrom, workTo);
			workTime = isPushing ? 0.0f : 4.0f;
		}
		else if (!isPushing && FMath::FloorToInt(before / 900.0f) != FMath::FloorToInt(distance / 900.0f))
		{
			workTime = FMath::FRandRange(3.0f, 7.0f);
		}
		StepAroundSand(deltaTime);
	}
	PlaceOnPath(deltaTime);
	PlaceMower(deltaTime);

	Play(isPushing ? EMove::Push : isWorking ? EMove::Rake : EMove::Carry, 0.4f);
	walkRate = isPushing ? (isWorking ? 0.0f : walkSpeedCm * 0.8f / pushCmPerSecond) : isWorking ? 1.0f : walkSpeedCm * 0.8f / walkCmPerSecond;
}

bool AGuestGolfer::IsNearPlayer(float distanceCm) const
{
	const APawn* player = UGameplayStatics::GetPlayerPawn(this, 0);
	return player && FVector::DistSquared(player->GetActorLocation(), GetActorLocation()) < FMath::Square(static_cast<double>(distanceCm));
}

void AGuestGolfer::BeginSwing(bool isPutt)
{
	swingTime = 0.0f;
	Hold(isPutt ? TEXT("Putter") : TEXT("Iron"), false);
	Play(isPutt ? EMove::Putt : EMove::Swing, 0.4f);
}

bool AGuestGolfer::TickSwing(float deltaTime, bool isPutt, bool isDrive)
{
	const float hitTime = isPutt ? puttHitTime : swingHitTime;
	auto passes = [this, deltaTime](float time) { return swingTime < time && swingTime + deltaTime >= time; };
	if (passes(0.45f))
	{
		ShowBall(isPutt);   // they have turned to the ball by now
	}
	// The swing sound starts with the club coming down, 0.25 s before it meets the ball.
	if (passes(hitTime - (isPutt ? 0.03f : 0.25f)))
	{
		UGolfAudioSubsystem::PlayAt(this, isPutt ? TEXT("golf_putt") : isDrive ? TEXT("golf_drive") : TEXT("golf_swing"),
			GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), isPutt ? 0.6f : 1.0f);
	}
	if (passes(hitTime))
	{
		HitBall(isPutt);
	}
	swingTime += deltaTime;
	const UAnimSequence* sequence = moves.Num() > 0 ? moves[static_cast<int32>(isPutt ? EMove::Putt : EMove::Swing)] : nullptr;
	if (swingTime < (sequence ? sequence->GetPlayLength() : hitTime + 1.0f))
	{
		return false;
	}
	swingTime = -1.0f;
	return true;
}

// Now and then a shot is worth a fist in the air, or a hanging head.
void AGuestGolfer::React()
{
	const UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr;
	const float happy = guests ? FMath::GetMappedRangeValueClamped(FVector2f(0.0f, 1.0f), FVector2f(0.10f, 0.45f), guests->GetReputation()) : 0.25f;
	const float roll = FMath::FRand();
	if (roll > happy + 0.2f)
	{
		return;
	}
	Play(roll < happy ? EMove::Cheer : EMove::Sad, 0.35f);
	standTime = roll < happy ? 1.9f : 2.5f;
	waitTime = FMath::Max(waitTime, standTime + 0.4f);
}

void AGuestGolfer::ShowBall(bool isPutt)
{
	if (!IsNearPlayer(15000.0f))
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
	ballTime = -1.0f;
	FVector facing = GetActorForwardVector();
	if (path.IsValid())
	{
		const FVector ahead = path->GetSpline()->GetDirectionAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World).GetSafeNormal2D();
		facing = FVector(-ahead.Y, ahead.X, 0.0);
	}
	ballFrom = GetActorLocation() + facing * (isPutt ? puttBallCm : swingBallCm) * GetActorScale3D().X;
	float z = 0.0f;
	ballFrom.Z = FMath::Max(FindGround(GetWorld(), ballFrom, z) ? static_cast<double>(z) : ballFrom.Z, floorZ) + 2.2;
	ball->SetWorldLocation(ballFrom);
	ball->SetWorldScale3D(FVector::OneVector);
	ball->SetVisibility(true);
}

void AGuestGolfer::HitBall(bool isPutt)
{
	const AGolferPath* route = path.Get();
	if (!ball || !ball->IsVisible())
	{
		return;
	}
	if (!FGolfPrefs::Get().showBallFlight || (!route && !isPracticing))
	{
		ball->SetVisibility(false);
		return;
	}
	if (isPracticing)
	{
		const FVector toTarget = aim - ballFrom;
		ballTo = isPutt ? aim + FVector(FMath::FRandRange(-14.0, 14.0), FMath::FRandRange(-14.0, 14.0), 0.0)
			: ballFrom + toTarget.RotateAngleAxis(FMath::FRandRange(-7.0, 7.0), FVector::UpVector) * FMath::FRandRange(0.55, 1.0);
	}
	else
	{
		const float target = stops.IsValidIndex(nextStop + 1) ? stops[nextStop + 1] : pathLength;
		ballTo = route->GetSpline()->GetLocationAtDistanceAlongSpline(target, ESplineCoordinateSpace::World);
	}
	float z = 0.0f;
	if (FindGround(GetWorld(), ballTo, z))
	{
		ballTo.Z = z + 2.2;
	}
	const float length = static_cast<float>(FVector::Dist2D(ballFrom, ballTo));
	ballHeight = isPutt ? 0.0f : FMath::Clamp(length * 0.2f, 150.0f, 2600.0f);
	ballSeconds = isPutt ? 1.4f : FMath::Clamp(length / 4500.0f, 1.3f, 4.5f);
	ballTime = 0.0f;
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
	Say((regularName.IsEmpty() ? FString() : regularName + TEXT(": ")) + guests->GetThought(route->holeNumber));
}

void AGuestGolfer::Say(const FString& line)
{
	if (bubble)
	{
		bubble->DestroyComponent();
		bubble = nullptr;
	}
	UThoughtBubble* words = CreateWidget<UThoughtBubble>(GetGameInstance(), UThoughtBubble::StaticClass());
	if (!words)
	{
		return;
	}
	words->thought = line;
	bubble = NewObject<UWidgetComponent>(this);
	bubble->SetupAttachment(GetRootComponent());
	bubble->SetRelativeLocation(FVector(0.0, 0.0, 205.0));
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
	if (isPosing)
	{
		if (UPersonAnim* anim = GetAnim())
		{
			anim->Advance(deltaTime);
		}
		return;
	}
	walkRate = 1.0f;
	if (bubble)
	{
		bubbleTime -= deltaTime;
		if (bubbleTime <= 0.0f)
		{
			bubble->DestroyComponent();
			bubble = nullptr;
		}
	}
	if (ride != ERide::None)
	{
		TickBall(deltaTime);
		TickRide(deltaTime);
	}
	else if (isWorker)
	{
		TickWork(deltaTime);
	}
	else if (isPracticing)
	{
		TickBall(deltaTime);
		TickPractice(deltaTime);
	}
	else if (path.IsValid())
	{
		TickBall(deltaTime);
		TickRound(deltaTime);
	}
	else
	{
		Destroy();
		return;
	}
	if (UPersonAnim* anim = GetAnim())
	{
		anim->Advance(deltaTime, walkRate);
	}
}

void AGuestGolfer::TickRound(float deltaTime)
{
	if (isHurrying)
	{
		swingTime = -1.0f;
		waitTime = 0.0f;
		nextStop = stops.Num();
	}

	const bool isPutt = nextStop == stops.Num() - 1;
	if (swingTime >= 0.0f)
	{
		// Driver off the tee on a par 4 or 5. Irons from the fairway and on par 3s.
		const UGameInstance* gameInstance = GetGameInstance();
		const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
		const UHoleData* hole = course ? course->GetHoleData(path->holeNumber) : nullptr;
		if (TickSwing(deltaTime, isPutt, nextStop == 0 && hole && hole->par >= 4))
		{
			waitTime = FMath::FRandRange(1.0f, 2.5f);   // watch it land
			standTime = 0.0f;
			React();
			SayThought();
			++nextStop;
		}
	}
	else if (waitTime > 0.0f)
	{
		waitTime -= deltaTime;
		standTime -= deltaTime;
		if (standTime <= 0.0f)
		{
			Stand();
		}
	}
	else if (stops.IsValidIndex(nextStop) && distance >= stops[nextStop])
	{
		SetDownBag();
		BeginSwing(isPutt);
	}
	else
	{
		const float speed = walkSpeedCm * (isHurrying ? 1.6f : 1.0f);
		Hold(NAME_None, true);
		Play(EMove::Walk, 0.35f);
		walkRate = speed / walkCmPerSecond;
		distance += speed * deltaTime;
		StepAroundSand(deltaTime);
		if (distance >= pathLength)
		{
			Destroy();
			return;
		}
	}
	PlaceOnPath(deltaTime);
}

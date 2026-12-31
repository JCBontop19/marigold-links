// GuestCrowdSubsystem.cpp

#include "World/GuestCrowdSubsystem.h"
#include "World/GolferPath.h"
#include "World/GuestGolfer.h"
#include "World/ClubCart.h"
#include "World/RideSubsystem.h"
#include "World/HoleBlooms.h"
#include "World/RangeSubsystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/MachineSystem.h"
#include "Data/GolfSettings.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/StaffSystem.h"
#include "Data/GolfData.h"
#include "Algo/Reverse.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	int32 GetCartPaint(int32 cart)
	{
		static const int32 cartPaints[] = { 0, 7, 4, 1, 5, 3 };   // every club cart its own color
		return cartPaints[FMath::Max(0, cart) % UE_ARRAY_COUNT(cartPaints)];
	}
}

bool UGuestCrowdSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UGuestCrowdSubsystem::RegisterPath(AGolferPath* path)
{
	FRoute route;
	route.path = path;
	routes.Add(route);
}

void UGuestCrowdSubsystem::UnregisterPath(AGolferPath* path)
{
	routes.RemoveAll([path](const FRoute& route) { return route.path == path; });
}

int32 UGuestCrowdSubsystem::GetGolferCount() const
{
	int32 count = 0;
	for (const TWeakObjectPtr<AGuestGolfer>& golfer : golfers)
	{
		count += golfer.IsValid() ? 1 : 0;
	}
	return count;
}

void UGuestCrowdSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	const UGameInstance* gameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
	if (!dayCycle || !course || !guests || routes.Num() == 0)
	{
		return;
	}

	golfers.RemoveAll([](const TWeakObjectPtr<AGuestGolfer>& golfer) { return !golfer.IsValid(); });

	// A new day starts with an empty course, also when the evening was skipped.
	if (dayCycle->GetCurrentDay() != crowdDay)
	{
		crowdDay = dayCycle->GetCurrentDay();
		for (const TWeakObjectPtr<AClubCart>& cart : carts)
		{
			if (cart.IsValid())
			{
				cart->Destroy();
			}
		}
		for (const TWeakObjectPtr<AGuestGolfer>& golfer : golfers)
		{
			if (golfer.IsValid())
			{
				golfer->Destroy();
			}
		}
		carts.Reset();
		golfers.Reset();
	}

	staffTimer -= deltaTime;
	if (staffTimer <= 0.0f)
	{
		staffTimer = 1.5f;
		RefreshStaff(dayCycle->GetCurrentPhase() != EDayPhase::Close);
		RefreshSnackCart(dayCycle->GetCurrentPhase() == EDayPhase::OpenHours);
		RefreshRangeCart(dayCycle->GetCurrentPhase() == EDayPhase::OpenHours);
		RefreshBays();
	}

	const bool isOpen = dayCycle->GetCurrentPhase() == EDayPhase::OpenHours;
	if (isOpen != wasOpen)
	{
		wasOpen = isOpen;
		if (isOpen)
		{
			for (FRoute& route : routes)
			{
				route.timer = FMath::FRandRange(0.0f, 12.0f);   // the first groups are waiting at the gate
			}
		}
		else
		{
			for (const TWeakObjectPtr<AGuestGolfer>& golfer : golfers)
			{
				golfer->HurryUp();
			}
			for (const TWeakObjectPtr<AClubCart>& cart : carts)
			{
				if (cart.IsValid())
				{
					cart->HurryUp();
				}
			}
			for (const FPracticeSpot& spot : practiceSpots)
			{
				if (AGuestGolfer* golfer = spot.golfer.Get())
				{
					golfer->HurryUp();
				}
			}
		}
	}
	if (!isOpen)
	{
		return;
	}

	TickPractice(deltaTime, guests->GetReputation());

	const float openTicks = (UDayCycleSubsystem::closeStartMinutes - UDayCycleSubsystem::openStartMinutes) / UDayCycleSubsystem::minutesPerTick;
	const float openSeconds = openTicks * dayCycle->tickIntervalSeconds;
	for (FRoute& route : routes)
	{
		const AGolferPath* path = route.path.Get();
		if (!path || !course->IsHoleUnlocked(path->holeNumber))
		{
			continue;
		}
		route.timer -= deltaTime;
		if (route.timer <= 0.0f)
		{
			SpawnGroup(route, openSeconds / FMath::Max(1, guests->GetExpectedGuests(path->holeNumber)));
		}
	}
}

void UGuestCrowdSubsystem::TickPractice(float deltaTime, float reputation)
{
	UWorld* world = GetWorld();
	if (!hasFoundSpots)
	{
		hasFoundSpots = true;
		for (TActorIterator<AStaticMeshActor> it(world); it; ++it)
		{
			const UStaticMesh* mesh = it->GetStaticMeshComponent()->GetStaticMesh();
			const FString name = mesh ? mesh->GetName() : FString();
			if (name == TEXT("SM_RangeStall") || name == TEXT("SM_PuttPin"))
			{
				FPracticeSpot& spot = practiceSpots.AddDefaulted_GetRef();
				spot.place = *it;
				spot.isPutting = name == TEXT("SM_PuttPin");
				spot.timer = FMath::FRandRange(0.0f, 20.0f);
			}
		}
		// The mats in the range bays.
		for (TActorIterator<ATargetPoint> it(world); it; ++it)
		{
			if (it->ActorHasTag(TEXT("RangeSpot")))
			{
				FPracticeSpot& spot = practiceSpots.AddDefaulted_GetRef();
				spot.place = *it;
				spot.timer = FMath::FRandRange(0.0f, 20.0f);
			}
		}
	}
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UClass* golferClass = settings ? settings->golferClass.LoadSynchronous() : nullptr;
	for (FPracticeSpot& spot : practiceSpots)
	{
		const AActor* place = spot.place.Get();
		if (!golferClass || !place || !UUpgradePartsSubsystem::IsPartShown(*place) || spot.golfer.IsValid())
		{
			continue;
		}
		spot.timer -= deltaTime;
		if (spot.timer > 0.0f)
		{
			continue;
		}
		// Empty for a while between golfers. Shorter when the course is well liked.
		spot.timer = FMath::FRandRange(10.0f, 45.0f) * (1.6f - reputation);
		FVector ball = place->GetActorLocation();
		FVector target = ball;
		if (spot.isPutting)
		{
			ball += FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(180.0, 380.0);
		}
		else
		{
			// The divider is behind them, so the target is to the left of where the stall points.
			const FVector facing = place->GetActorForwardVector();
			ball += facing * 30.0;
			target = ball - place->GetActorRightVector() * FMath::FRandRange(11000.0, 20500.0);
		}
		// Not out of thin air while the player is looking at the spot from close by.
		const APawn* player = world->GetFirstPlayerController() ? world->GetFirstPlayerController()->GetPawn() : nullptr;
		if (player && FVector::DistSquared(player->GetActorLocation(), ball) < FMath::Square(1200.0))
		{
			continue;
		}
		FActorSpawnParameters params;
		params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AGuestGolfer* golfer = world->SpawnActor<AGuestGolfer>(golferClass, FTransform(ball), params))
		{
			golfer->StartPractice(ball, target, spot.isPutting, FMath::FRandRange(70.0f, 180.0f));
			spot.golfer = golfer;
		}
	}
}

void UGuestCrowdSubsystem::RefreshStaff(bool isWorkday)
{
	UWorld* world = GetWorld();
	const UStaffSystem* staff = world->GetGameInstance()->GetSubsystem<UStaffSystem>();
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UClass* personClass = settings ? settings->golferClass.LoadSynchronous() : nullptr;
	if (!staff || !personClass)
	{
		return;
	}

	// Send home whoever left, moved to another hole or has the day off.
	for (int32 i = workers.Num() - 1; i >= 0; --i)
	{
		const FStaffState* state = staff->FindStaffState(workers[i].staff.Get());
		if (!isWorkday || !state || state->isOffToday || state->assignedHoleNumber != workers[i].holeNumber || state->hasGear != workers[i].hasGear || !workers[i].person.IsValid())
		{
			if (AGuestGolfer* person = workers[i].person.Get())
			{
				person->Destroy();
			}
			workers.RemoveAt(i);
		}
	}
	if (!isWorkday)
	{
		return;
	}

	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FStaffState& state : staff->roster)
	{
		const UStaffData* data = state.staffData;
		if (!data || state.isOffToday || workers.ContainsByPredicate([data](const FWorker& worker) { return worker.staff.Get() == data; }))
		{
			continue;
		}
		AGuestGolfer* person = nullptr;
		if (data->role == EStaffRole::SnackCart || data->role == EStaffRole::RangePicker)
		{
			continue;   // see RefreshSnackCart and RefreshRangeCart
		}
		if (data->role == EStaffRole::Groundskeeper)
		{
			const FRoute* route = routes.FindByPredicate([&state](const FRoute& other) { return other.path.IsValid() && other.path->holeNumber == state.assignedHoleNumber; });
			if (!route)
			{
				continue;
			}
			person = world->SpawnActor<AGuestGolfer>(personClass, route->path->GetActorTransform(), params);
			if (person)
			{
				person->StartWork(route->path.Get(), data->staffName.ToString(), state.hasGear);
			}
		}
		else
		{
			// Target points in the clubhouse carry these tags.
			static const TMap<EStaffRole, FName> posts = { { EStaffRole::ProShop, TEXT("Staff.Clerk") }, { EStaffRole::Instructor, TEXT("Staff.Pro") },
				{ EStaffRole::Cook, TEXT("Staff.Cook") }, { EStaffRole::Bartender, TEXT("Staff.Bartender") } };
			for (TActorIterator<AActor> it(world); it && !person; ++it)
			{
				if (it->ActorHasTag(posts.FindRef(data->role)))
				{
					// A second clerk stands next to the first, not inside them.
					FTransform place = it->GetActorTransform();
					const FVector beside = place.GetUnitAxis(EAxis::Y) * 105.0;
					for (const double step : { 0.0, 1.0, -1.0, 2.0, -2.0 })
					{
						const FVector spot = it->GetActorLocation() + beside * step;
						if (!workers.ContainsByPredicate([&spot](const FWorker& worker) { return worker.person.IsValid() && FVector::DistSquared(worker.person->GetActorLocation(), spot) < FMath::Square(60.0); }))
						{
							place.SetLocation(spot);
							break;
						}
					}
					person = world->SpawnActor<AGuestGolfer>(personClass, place, params);
				}
			}
			if (person)
			{
				person->StartPost(data->staffName.ToString());
			}
		}
		if (person)
		{
			workers.Add({ data, state.assignedHoleNumber, state.hasGear, person });
		}
	}
}

bool UGuestCrowdSubsystem::SpawnRiders(AGolferPath* path, UClass* golferClass)
{
	carts.RemoveAll([](const TWeakObjectPtr<AClubCart>& cart) { return !cart.IsValid(); });
	const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
	const UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>();
	const UHoleData* hole = gameInstance->GetSubsystem<UCourseManager>()->GetHoleData(path->holeNumber);
	const int32 holeNumber = path->holeNumber;
	if (!extras || !hole || carts.Num() >= extras->GetClubCarts() || hole->cartRoute.Num() < 3
		|| carts.ContainsByPredicate([holeNumber](const TWeakObjectPtr<AClubCart>& cart) { return cart->GetHole() == holeNumber; }))
	{
		return false;
	}
	const APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* player = controller ? controller->GetPawn() : nullptr;
	// From its bay if there is one, otherwise from round the corner.
	int32 bay = -1;
	if (FindCartReturn())
	{
		for (int32 i = 0; i < UExtrasSystem::maxClubCarts && bay < 0; ++i)
		{
			bay = carts.ContainsByPredicate([i](const TWeakObjectPtr<AClubCart>& cart) { return cart->GetBay() == i; }) ? -1 : i;
		}
	}
	const FVector2D from = bay >= 0 ? GetBayPlace(bay) : hole->cartRoute[0];
	const FVector start(from.X, from.Y, 0.0);
	if (player && FVector::DistSquared2D(player->GetActorLocation(), start) < FMath::Square(1800.0))
	{
		return false;   // not out of thin air in front of the player
	}
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AClubCart* cart = GetWorld()->SpawnActor<AClubCart>(AClubCart::StaticClass(), FTransform(start), params);
	const TArray<FVector2D> out = bay >= 0 ? GetWayOut(bay, hole->cartRoute[0]) : TArray<FVector2D>();
	const TArray<FVector2D> home = bay >= 0 ? GetWayHome(bay, hole->cartRoute.Last()) : TArray<FVector2D>();
	if (!cart || !cart->StartRentals(*hole, path, golferClass, GetCartPaint(bay >= 0 ? bay : carts.Num()), out, home))
	{
		if (cart)
		{
			cart->Destroy();
		}
		return false;
	}
	cart->SetBay(bay);
	carts.Add(cart);
	RefreshBays();
	golfers.Append(cart->GetRiders());
	return true;
}

void UGuestCrowdSubsystem::RefreshSnackCart(bool isOpen)
{
	UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world->GetGameInstance();
	const UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	const UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>();
	URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	UClass* personClass = settings ? settings->golferClass.LoadSynchronous() : nullptr;
	if (!staff || !machines || !ride || !registry || !personClass || !ride->HasBarn())
	{
		return;
	}
	const FStaffState* seller = staff->roster.FindByPredicate([](const FStaffState& state) { return state.staffData && !state.isOffToday && state.staffData->role == EStaffRole::SnackCart; });
	const bool isWanted = isOpen && seller && machines->IsOwned(EGolfMachine::SnackCart);
	if (snackCart.IsValid())
	{
		if (!isWanted)
		{
			snackCart->Destroy();
			ride->SetLent(EGolfMachine::SnackCart, false);
		}
		return;
	}
	// The player keeps it for as long as they have it out.
	if (!isWanted || ride->GetMachineInUse() == EGolfMachine::SnackCart || machines->GetState(EGolfMachine::SnackCart).isParkedOut || registry->cartPath.Num() < 3)
	{
		return;
	}
	TArray<FVector2D> tees;
	for (const UHoleData* hole : registry->holes)
	{
		if (hole && hole->countsForRevenue && hole->cartRoute.IsValidIndex(hole->cartStops.Num() > 0 ? hole->cartStops[0] : -1))
		{
			tees.Add(hole->cartRoute[hole->cartStops[0]]);
		}
	}
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector start(registry->cartPath[0].X, registry->cartPath[0].Y, 0.0);
	if (AClubCart* cart = world->SpawnActor<AClubCart>(AClubCart::StaticClass(), FTransform(start), params))
	{
		if (cart->StartSnackRound(registry->cartPath, tees, personClass, seller->staffData->staffName.ToString()))
		{
			snackCart = cart;
			ride->SetLent(EGolfMachine::SnackCart, true);
		}
		else
		{
			cart->Destroy();
		}
	}
}

void UGuestCrowdSubsystem::RefreshRangeCart(bool isOpen)
{
	UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world->GetGameInstance();
	const UStaffSystem* staff = gameInstance->GetSubsystem<UStaffSystem>();
	const UMachineSystem* machines = gameInstance->GetSubsystem<UMachineSystem>();
	URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	URangeSubsystem* range = world->GetSubsystem<URangeSubsystem>();
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UClass* personClass = settings ? settings->golferClass.LoadSynchronous() : nullptr;
	if (!staff || !machines || !ride || !range || !personClass || !ride->HasBarn())
	{
		return;
	}
	const FStaffState* picker = staff->roster.FindByPredicate([](const FStaffState& state) { return state.staffData && !state.isOffToday && state.staffData->role == EStaffRole::RangePicker; });
	const bool isWanted = isOpen && picker && machines->IsOwned(EGolfMachine::RangeCart);
	if (rangeCart.IsValid())
	{
		if (!isWanted)
		{
			rangeCart->Destroy();
			ride->SetLent(EGolfMachine::RangeCart, false);
		}
		return;
	}
	if (!isWanted || ride->GetMachineInUse() == EGolfMachine::RangeCart || machines->GetState(EGolfMachine::RangeCart).isParkedOut || range->GetRoute().Num() < 3)
	{
		return;
	}
	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector2D from = range->GetRoute()[0];
	if (AClubCart* cart = world->SpawnActor<AClubCart>(AClubCart::StaticClass(), FTransform(FVector(from, 0.0)), params))
	{
		cart->StartRangeRound(range->GetRoute(), personClass, picker->staffData->staffName.ToString());
		rangeCart = cart;
		ride->SetLent(EGolfMachine::RangeCart, true);
	}
}

// ---------------------------------------------------------------- Cart return

bool UGuestCrowdSubsystem::FindCartReturn()
{
	if (!hasLookedForReturn)
	{
		hasLookedForReturn = true;
		for (TActorIterator<AStaticMeshActor> it(GetWorld()); it; ++it)
		{
			const UStaticMesh* mesh = it->GetStaticMeshComponent()->GetStaticMesh();
			if (mesh && mesh->GetName() == TEXT("SM_Cs_CartReturn"))
			{
				cartReturn = *it;
			}
		}
	}
	return cartReturn.IsValid() && UUpgradePartsSubsystem::IsPartShown(*cartReturn);
}

FVector2D UGuestCrowdSubsystem::GetBayPlace(int32 bay) const
{
	return FVector2D(cartReturn->GetActorTransform().TransformPosition(FVector(-450.0 + 180.0 * bay, 0.0, 0.0)));
}

TArray<FVector2D> UGuestCrowdSubsystem::GetWayOut(int32 bay, const FVector2D& to) const
{
	// Out of the front, along the lane, then whichever way round the cart path is shorter.
	const auto place = [this](double x, double y) { return FVector2D(cartReturn->GetActorTransform().TransformPosition(FVector(x, y, 0.0))); };
	const double x = -450.0 + 180.0 * bay;
	TArray<FVector2D> way = { place(x, 0.0), place(x, -260.0), place(x - 40.0, -420.0), place(x - 160.0, -540.0), place(x - 330.0, -580.0) };
	if (x - 330.0 > -700.0)
	{
		way.Add(place(-800.0, -580.0));
	}
	way.Append({ place(-1200.0, -590.0), place(-1600.0, -600.0), place(-1950.0, -800.0), place(-2200.0, -1150.0), place(-2380.0, -1500.0) });
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	if (registry && registry->cartPath.Num() > 2)
	{
		const TArray<FVector2D>& path = registry->cartPath;
		int32 best = 0;
		for (int32 i = 1; i < path.Num(); ++i)
		{
			best = FVector2D::DistSquared(path[i], to) < FVector2D::DistSquared(path[best], to) ? i : best;
		}
		if (best <= path.Num() / 2)
		{
			for (int32 i = 1; i < best; ++i)
			{
				way.Add(path[i]);
			}
		}
		else
		{
			for (int32 i = path.Num() - 1; i > best; --i)
			{
				way.Add(path[i]);
			}
		}
	}
	return way;
}

TArray<FVector2D> UGuestCrowdSubsystem::GetWayHome(int32 bay, const FVector2D& from) const
{
	// The same way back, but round the end of the building and in from behind.
	TArray<FVector2D> way = GetWayOut(bay, from);
	Algo::Reverse(way);
	while (way.Num() > 0 && cartReturn->GetActorTransform().InverseTransformPosition(FVector(way.Last(), 0.0)).X > -1300.0)
	{
		way.Pop();
	}
	const auto place = [this](double x, double y) { return FVector2D(cartReturn->GetActorTransform().TransformPosition(FVector(x, y, 0.0))); };
	const double x = -450.0 + 180.0 * bay;
	way.Append({ place(-1050.0, -540.0), place(-900.0, -420.0), place(-860.0, -230.0), place(-860.0, 60.0), place(-860.0, 330.0), place(-780.0, 500.0), place(-600.0, 590.0) });
	if (x - 170.0 > -500.0)
	{
		way.Add(place(x - 170.0, 590.0));
	}
	way.Append({ place(x - 50.0, 500.0), place(x, 360.0), place(x, 180.0), place(x, 0.0) });
	return way;
}

void UGuestCrowdSubsystem::RefreshBays()
{
	carts.RemoveAll([](const TWeakObjectPtr<AClubCart>& cart) { return !cart.IsValid(); });
	const UExtrasSystem* extras = GetWorld()->GetGameInstance()->GetSubsystem<UExtrasSystem>();
	const int32 owned = extras && FindCartReturn() ? extras->GetClubCarts() : 0;
	waitingCarts.SetNum(UExtrasSystem::maxClubCarts);
	for (int32 bay = 0; bay < waitingCarts.Num(); ++bay)
	{
		const bool isOut = carts.ContainsByPredicate([bay](const TWeakObjectPtr<AClubCart>& cart) { return cart->GetBay() == bay; });
		const bool isWanted = bay < owned && !isOut;
		if (isWanted == waitingCarts[bay].IsValid())
		{
			continue;
		}
		if (!isWanted)
		{
			waitingCarts[bay]->Destroy();
			waitingCarts[bay].Reset();
			continue;
		}
		FActorSpawnParameters params;
		params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector2D place = GetBayPlace(bay);
		if (AClubCart* cart = GetWorld()->SpawnActor<AClubCart>(AClubCart::StaticClass(), FTransform(FVector(place, 0.0)), params))
		{
			cart->StartWaiting(place, FVector2D(-cartReturn->GetActorRightVector()), GetCartPaint(bay));
			waitingCarts[bay] = cart;
		}
	}
}

void UGuestCrowdSubsystem::SpawnGroup(FRoute& route, float secondsPerGuest)
{
	int32 groupSize = FMath::RandRange(1, 3);
	route.timer = FMath::Max(8.0f, secondsPerGuest * groupSize);

	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	UClass* golferClass = settings ? settings->golferClass.LoadSynchronous() : nullptr;
	AGolferPath* path = route.path.Get();
	if (!golferClass || !path)
	{
		return;
	}

	if (golfers.Num() + 2 <= maxGolfers && FMath::FRand() < UExtrasSystem::rideShare && SpawnRiders(path, golferClass))
	{
		route.timer = FMath::Max(20.0f, secondsPerGuest * 2.0f);
		return;
	}

	FActorSpawnParameters params;
	params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < groupSize && golfers.Num() < maxGolfers; ++i)
	{
		AGuestGolfer* golfer = GetWorld()->SpawnActor<AGuestGolfer>(golferClass, path->GetActorTransform(), params);
		if (golfer)
		{
			// Side by side, and one at a time on the tee.
			golfer->StartRound(path, (i - (groupSize - 1) * 0.5f) * 130.0f, i * 4.0f);
			golfers.Add(golfer);
		}
	}
}

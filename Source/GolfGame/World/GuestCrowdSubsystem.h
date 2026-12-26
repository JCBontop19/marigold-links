// GuestCrowdSubsystem.h
// Puts the day's guests on the course during open hours. Each golfer stands for one guest the
// hole is expected to draw, so a better course and reputation really do look busier.
// Visual only: money and satisfaction still come from UGuestSystem.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GuestCrowdSubsystem.generated.h"

class AGolferPath;
class AGuestGolfer;

UCLASS()
class GOLFGAME_API UGuestCrowdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UGuestCrowdSubsystem, STATGROUP_Tickables); }

	static constexpr int32 maxGolfers = 40;

	void RegisterPath(AGolferPath* path);
	void UnregisterPath(AGolferPath* path);

	UFUNCTION(BlueprintPure, Category = "Guests")
	int32 GetGolferCount() const;

private:
	struct FRoute
	{
		TWeakObjectPtr<AGolferPath> path;
		float timer = 0.0f;
	};

	void SpawnGroup(FRoute& route, float secondsPerGuest);

	// A pair in a rented cart, if one is free. False if they have to walk.
	bool SpawnRiders(AGolferPath* path, UClass* golferClass);
	TArray<TWeakObjectPtr<class AClubCart>> carts;

	// Whoever was hired for the snack cart drives it while the course is open.
	void RefreshSnackCart(bool isOpen);
	TWeakObjectPtr<class AClubCart> snackCart;

	// The same for the range cart.
	void RefreshRangeCart(bool isOpen);
	TWeakObjectPtr<class AClubCart> rangeCart;

	// Carts that are not out stand in the bays of the cart return, once it is built.
	void RefreshBays();
	bool FindCartReturn();
	FVector2D GetBayPlace(int32 bay) const;
	TArray<FVector2D> GetWayOut(int32 bay, const FVector2D& to) const;
	TArray<FVector2D> GetWayHome(int32 bay, const FVector2D& from) const;
	TWeakObjectPtr<AActor> cartReturn;
	bool hasLookedForReturn = false;
	TArray<TWeakObjectPtr<class AClubCart>> waitingCarts;

	// Everybody on the payroll who is working today is somewhere to be seen.
	void RefreshStaff(bool isWorkday);

	// Somebody at the range stalls and on the putting green, once those are bought.
	void TickPractice(float deltaTime, float reputation);

	struct FPracticeSpot
	{
		TWeakObjectPtr<AActor> place;    // the stall, or the pin
		TWeakObjectPtr<AGuestGolfer> golfer;
		bool isPutting = false;
		float timer = 0.0f;
	};
	TArray<FPracticeSpot> practiceSpots;
	bool hasFoundSpots = false;

	struct FWorker
	{
		TWeakObjectPtr<const class UStaffData> staff;
		int32 holeNumber = -1;
		bool hasGear = false;
		TWeakObjectPtr<AGuestGolfer> person;
	};
	TArray<FWorker> workers;
	int32 crowdDay = -1;
	float staffTimer = 0.0f;

	TArray<FRoute> routes;
	TArray<TWeakObjectPtr<AGuestGolfer>> golfers;
	bool wasOpen = false;
};

// ClubCart.h
// A cart somebody else drives. A rented one takes two golfers round a hole: along the cart path, off
// it to park beside every shot, and back. The snack cart goes round the whole path and stops at tees.
// The routes were worked out from the course layout and are in the hole data (cartRoute).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/MachineModel.h"
#include "ClubCart.generated.h"

class AGolferPath;
class AGuestGolfer;
class UHoleData;

UCLASS(NotPlaceable)
class GOLFGAME_API AClubCart : public AActor
{
	GENERATED_BODY()

public:
	AClubCart();

	virtual void Tick(float deltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

	// Seats two golfers (spawned here) and sets off. False if the hole has no route.
	bool StartRentals(const UHoleData& hole, AGolferPath* golferPath, UClass* golferClass, int32 paint);

	// Drives round and round until SendHome.
	bool StartSnackRound(const TArray<FVector2D>& loop, const TArray<FVector2D>& stopsNear, UClass* personClass, const FString& staffName);

	void HurryUp();

	const TArray<TWeakObjectPtr<AGuestGolfer>>& GetRiders() const { return riders; }
	int32 GetHole() const { return holeNumber; }

private:
	void SetRoute(const TArray<FVector2D>& points);
	FVector2D PointAt(float along) const;
	bool IsBlocked() const;
	void Build(EGolfMachine inMachine, int32 paint);
	void Settle(float deltaTime);
	AGuestGolfer* AddRider(UClass* personClass, bool isDriver);

	UPROPERTY(VisibleAnywhere, Category = "Cart")
	TObjectPtr<USceneComponent> model;

	UPROPERTY(VisibleAnywhere, Category = "Cart")
	TObjectPtr<class UBoxComponent> box;

	EGolfMachine machine = EGolfMachine::GolfCart;
	TArray<FMachinePart> parts;
	TArray<TWeakObjectPtr<AGuestGolfer>> riders;

	TArray<FVector2D> route;
	TArray<float> lengths;      // from the start, for every point
	TArray<float> stopAt;       // cm along the route
	int32 nextStop = 0;
	float along = 0.0f;
	float speed = 0.0f;
	float steering = 0.0f;
	float waiting = 0.0f;
	bool isOut = false;         // riders are playing
	bool isLoop = false;
	bool isHurrying = false;
	int32 holeNumber = 0;

	float height = 0.0f;
	float pitch = 0.0f;
	float roll = 0.0f;
	float wantedHeight = 0.0f;
	float wantedPitch = 0.0f;
	float wantedRoll = 0.0f;
	float groundTimer = 0.0f;
	bool hasSettled = false;
};

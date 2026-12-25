// RideSubsystem.h
// The barn in play: shows every machine the player owns, lets them take one, drives the ones with a
// seat, and parks them again. Press E at a machine to take it, and E again (at nothing) to leave it.
// Whatever is left on the course is back in the barn the next morning.
//
// Driving: W and S are the pedals, A and D steer, and the mouse only looks around. The player pawn is
// still the one that moves, so doors, hazards and walls work as they do on foot.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/GolfTypes.h"
#include "RideSubsystem.generated.h"

class ACharacter;
class AEquipmentBarn;
class AParkedMachine;
class APawn;
class APlayerController;
class UMachineSystem;
class UMowerModelComponent;
class UStaticMeshComponent;

UCLASS()
class GOLFGAME_API URideSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(URideSubsystem, STATGROUP_Tickables); }

	// False in levels without a barn, where the mower is always in hand.
	bool HasBarn() const { return barn != nullptr; }

	// What the player has right now. Without a barn that is the best mower.
	EGolfMachine GetMachineInUse() const;

	bool IsHolding() const { return inUse != EGolfMachine::None; }
	bool IsRiding() const;

	// True when a mower is in use, so holding the mow button may cut. UInteractionComponent checks this.
	UFUNCTION(BlueprintPure, Category = "Golf|Machines", meta = (WorldContext = "worldContext"))
	static bool CanMow(const UObject* worldContext);

	void Take(EGolfMachine machine, APawn* pawn);

	// Parks what the player has. Does nothing with empty hands, or on the same press that took it.
	bool LetGo();

	// For the model and the sounds: -1 (hard left) to 1, cm per second, and how the ground tips it.
	float GetSteering() const { return steering; }
	float GetSpeed() const { return speed; }
	float GetGroundHeight() const { return groundHeight; }
	FRotator GetGroundTilt() const { return FRotator(groundPitch, 0.0f, groundRoll); }

	// "Press E to climb off", for a few seconds after getting on.
	FText GetHudPrompt() const;

	// Somebody hired drives this one today, so it is not in its spot.
	void SetLent(EGolfMachine machine);
	bool IsLent(EGolfMachine machine) const { return machine != EGolfMachine::None && lent == machine; }

	// Weeds pulled beside the work cart give twice the compost.
	bool IsWorkCartNear(const FVector& location) const;

	// Where the player and the machines are, for the map.
	AEquipmentBarn* GetBarn() const { return barn; }
	const TArray<TObjectPtr<AParkedMachine>>& GetParked() const { return parked; }

	// A quick look at the player's hands doing a job: Rake, Net or Grab.
	static void ShowTool(const UObject* worldContext, const TCHAR* tool);

private:
	UFUNCTION()
	void HandleDayStarted(int32 newDay);

	UFUNCTION()
	void HandleGameLoaded();

	UFUNCTION()
	void HandleMachineChanged(EGolfMachine machine);

	UFUNCTION()
	void HandleTierChanged(int32 newTier);

	// Colors the barn boards, and the walls of whatever is tagged Paint.Clubhouse.
	UFUNCTION()
	void HandleBuildingPainted(EGolfBuilding building);

	UFUNCTION()
	void HandleBarnGrown(int32 level);

	UMachineSystem* GetMachines() const;
	ACharacter* GetDriver() const;
	UMowerModelComponent* FindModel(const APawn* pawn) const;

	void RebuildAll();
	void ShowParked(EGolfMachine machine);
	void RemoveParked(EGolfMachine machine);
	void SetInUse(EGolfMachine machine, ACharacter* driver);
	void StopUsing(ACharacter* driver);
	void StepAside(ACharacter* driver, EGolfMachine machine, const FVector& origin, float yaw);
	void Drive(float deltaTime, ACharacter& driver, APlayerController& controller);
	bool IsBlocked(const ACharacter& driver, float distance) const;
	void TickTool(float deltaTime, const ACharacter* driver);

	// Golfers close enough to the snack cart to buy something, whether it is parked or driven.
	TArray<class AGuestGolfer*> FindCustomers() const;
	void ServeCustomers();
	int32 customers = 0;          // for the prompt, counted a few times a second
	float customerTimer = 0.0f;
	EGolfMachine lent = EGolfMachine::None;

	UPROPERTY()
	TObjectPtr<AEquipmentBarn> barn;

	UPROPERTY()
	TArray<TObjectPtr<AParkedMachine>> parked;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> toolMesh;

	EGolfMachine inUse = EGolfMachine::None;
	bool isDriving = false;
	float topSpeed = 0.0f;
	float walkSpeed = 600.0f;
	float baseWalkSpeed = 0.0f;   // on foot, without better boots
	float speed = 0.0f;
	float steering = 0.0f;
	float heading = 0.0f;
	float groundHeight = 0.0f;
	float groundPitch = 0.0f;
	float groundRoll = 0.0f;
	float sinceTaken = 100.0f;
	bool isKeyHeld = false;       // one press of E does one thing, however long it is held
	float savedAcceleration = 0.0f;
	bool savedYawFollow = true;
	FVector lastOutside = FVector::ZeroVector;
	float lastOutsideYaw = 0.0f;

	FName toolName;
	float toolTime = -1.0f;
};

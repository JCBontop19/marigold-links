// MachineSystem.h
// The mowers and carts the player owns: which ones, where they were left, and what color they are. It
// also remembers the color of the buildings, because the same paint bench does those.
// URideSubsystem shows them in the level and handles taking, driving, and parking them.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "MachineSystem.generated.h"

class UGolfSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMachineChanged, EGolfMachine, machine);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBarnGrown, int32, level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildingPainted, EGolfBuilding, building);

UCLASS()
class GOLFGAME_API UMachineSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static constexpr int32 machineCount = 8;

	// Bought, painted, moved or put away.
	UPROPERTY(BlueprintAssignable, Category = "Machines")
	FOnMachineChanged onMachineChanged;

	UPROPERTY(BlueprintAssignable, Category = "Machines")
	FOnBuildingPainted onBuildingPainted;

	// Mowers are owned up to the current tier. Carts are bought one by one.
	UFUNCTION(BlueprintPure, Category = "Machines")
	bool IsOwned(EGolfMachine machine) const;

	// False if it is not a cart, or already owned. Nothing is paid here.
	bool AddCart(EGolfMachine cart);

	UFUNCTION(BlueprintPure, Category = "Machines")
	FMachineState GetState(EGolfMachine machine) const;

	void ParkAt(EGolfMachine machine, const FVector& location, float yaw);
	void PutInBarn(EGolfMachine machine);
	void PutAllInBarn();

	// Things you walk behind have a handle, the rest have a seat.
	static bool IsRideOn(EGolfMachine machine) { return machine >= EGolfMachine::RidingMower && machine < EGolfMachine::None; }
	static bool IsMower(EGolfMachine machine) { return machine <= EGolfMachine::ProMower; }
	static bool IsCart(EGolfMachine machine) { return machine >= EGolfMachine::GolfCart && machine < EGolfMachine::None; }

	// "riding mower", for the middle of a sentence.
	static FText GetName(EGolfMachine machine);

	// --- Paint ---
	static constexpr int32 paintCount = 9;   // 0 is the original color
	static FText GetPaintName(int32 paint);
	static FLinearColor GetPaintColor(EGolfMachine machine, int32 paint);

	// The material (MI_<name>) each machine's body is made of. That is the part paint changes.
	static const TCHAR* GetBodyMaterial(EGolfMachine machine);

	UFUNCTION(BlueprintCallable, Category = "Machines")
	void SetPaint(EGolfMachine machine, int32 paint);

	static constexpr int32 patternCount = 4;
	static FText GetPatternName(int32 pattern);
	void SetPattern(EGolfMachine machine, int32 pattern);

	static constexpr int32 buildingCount = 2;
	static FText GetBuildingName(EGolfBuilding building);
	static FLinearColor GetBuildingColor(EGolfBuilding building, int32 paint);

	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetBuildingPaint(EGolfBuilding building) const;

	UFUNCTION(BlueprintCallable, Category = "Machines")
	void SetBuildingPaint(EGolfBuilding building, int32 paint);

	// --- Boots ---
	// 0 to 2 pairs bought. Each makes the player walk faster.
	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetBootsLevel() const { return bootsLevel; }
	float GetWalkFactor() const { return bootsLevel >= 2 ? 1.35f : bootsLevel == 1 ? 1.18f : 1.0f; }
	bool SetBootsLevel(int32 level) { bootsLevel = FMath::Clamp(level, 0, 2); return true; }

	// --- The barn ---
	// Level 1 holds the two mowers you push. Level 2 adds a bay for the riding mower and the carts,
	// level 3 one for the pro mower. More compost bins come with it.
	UPROPERTY(BlueprintAssignable, Category = "Machines")
	FOnBarnGrown onBarnGrown;

	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetBarnLevel() const { return HasUpgrade(TEXT("Barn3")) ? 3 : HasUpgrade(TEXT("Barn2")) ? 2 : 1; }

	static constexpr int32 compostPerBin = 20;

	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetCompostRoom() const { return compostPerBin * GetBarnLevel(); }

	// How fast blades go blunt, times normal.
	float GetBladeWear() const { return (HasUpgrade(TEXT("HardSteel")) ? 0.5f : 1.0f) * (GetBarnLevel() >= 2 ? 0.7f : 1.0f); }

	// Pieces of litter that fit before a bin is needed.
	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetLitterRoom() const { return HasUpgrade(TEXT("CartTrailer")) ? 20 : 8; }

	// --- Upgrades and fuel ---
	UFUNCTION(BlueprintPure, Category = "Machines")
	bool HasUpgrade(FName upgrade) const { return upgrades.Contains(upgrade); }
	bool AddUpgrade(FName upgrade);
	int32 GetUpgradeCount() const { return upgrades.Num(); }

	static bool NeedsFuel(EGolfMachine machine) { return machine != EGolfMachine::PushMower && machine < EGolfMachine::None; }

	// 0 to 1. Running out never strands anyone: the machine only slows to a crawl.
	UFUNCTION(BlueprintPure, Category = "Machines")
	float GetFuel(EGolfMachine machine) const;
	void UseFuel(EGolfMachine machine, float seconds);

	// What filling every tank costs now, and paying for it.
	UFUNCTION(BlueprintPure, Category = "Machines")
	int32 GetFuelCost() const;

	UFUNCTION(BlueprintCallable, Category = "Machines")
	bool FillTanks();

	static constexpr float tankSeconds = 1100.0f;   // of driving, more than a whole day
	static constexpr float tankPrice = 12.0f;

	// Save and load (called by UGolfSaveSubsystem).
	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	FMachineState* Find(EGolfMachine machine);

	UPROPERTY()
	TArray<FMachineState> states;

	UPROPERTY()
	TArray<int32> buildingPaint;

	int32 bootsLevel = 0;
	TArray<float> fuelUsed;   // by machine, 0 = full
	TArray<FName> upgrades;
	bool ownsGolfCart = false;
	bool ownsWorkCart = false;
	bool ownsSnackCart = false;
	bool ownsRangeCart = false;
};

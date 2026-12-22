// StaffSystem.h
// Port of the StaffSystem autoload. Roster, hiring, assignment, wages, morale.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Data/GolfTypes.h"
#include "StaffSystem.generated.h"

class UGolfSaveGame;

class UStaffData;
class UApplicationPairData;
class UCourseManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRosterChanged);

UCLASS()
class GOLFGAME_API UStaffSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Base restore per assigned groundskeeper: baseRestore * (1 + skillLevel).
	static constexpr float baseRestore = 0.10f;

	// Morale scales the work done: full at morale 1, this fraction at morale 0.
	static constexpr float minMoraleEffect = 0.5f;

	// Morale regained each day the course is closed out with everyone paid.
	static constexpr float moraleRecoveryPerDay = 0.05f;

	// How much of a groundskeeper's work gets done at this morale (minMoraleEffect..1).
	static float GetMoraleEffect(float morale) { return FMath::Lerp(minMoraleEffect, 1.0f, FMath::Clamp(morale, 0.0f, 1.0f)); }

	UPROPERTY(BlueprintAssignable, Category = "Staff")
	FOnRosterChanged onRosterChanged;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	TArray<FStaffState> roster;

	UPROPERTY(BlueprintReadOnly, Category = "Staff")
	TArray<TObjectPtr<UStaffData>> rejectedApplicants;

	// Pays the hire cost. Fails if already hired or the player cannot afford it.
	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool HireStaff(UStaffData* staff);

	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool FireStaff(UStaffData* staff);

	// Pass -1 to unassign. Fails if the staff member is not hired or the hole is locked.
	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool AssignToHole(UStaffData* staff, int32 holeNumber);

	UFUNCTION(BlueprintCallable, Category = "Staff")
	void RejectApplicant(UStaffData* staff);

	// The next pair of applicants nobody has decided on yet, in registry order. Null when all are done.
	UFUNCTION(BlueprintPure, Category = "Staff")
	UApplicationPairData* GetNextApplicationPair() const;

	UFUNCTION(BlueprintPure, Category = "Staff")
	int32 GetTotalWages() const;

	UFUNCTION(BlueprintCallable, Category = "Staff")
	void RecoverMorale(float amount);

	UFUNCTION(BlueprintCallable, Category = "Staff")
	void ApplyMoralePenalty(float amount);

	UFUNCTION(BlueprintPure, Category = "Staff")
	bool IsHired(const UStaffData* staff) const;

	// Restore amount for one hole, summed over assigned groundskeepers.
	UFUNCTION(BlueprintPure, Category = "Staff")
	float GetMaintenanceForHole(int32 holeNumber) const;

	// Hole number -> total restore for every hole that has at least one groundskeeper.
	TMap<int32, float> GetMaintenanceEffects() const;

	// Native lookup (used by tests and other systems).
	FStaffState* FindStaffState(const UStaffData* staff);
	const FStaffState* FindStaffState(const UStaffData* staff) const;

	// Save and load (called by UGolfSaveSubsystem).
	// New Game: put this system back to its starting state (subsystems survive level changes).
	void ResetToNewGame();

	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UCourseManager* GetCourse() const;
};

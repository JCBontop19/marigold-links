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

	// Learning, raises and days off.
	static constexpr float skillPerDay = 0.014f;       // slows down near the top
	static constexpr float skillForRaise = 0.07f;      // gained since the pay was last settled
	static constexpr int32 daysBeforeTired = 5;
	static constexpr float tiredMoralePerDay = 0.07f;
	static constexpr float dayOffMorale = 0.30f;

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

	// A day off is unpaid, nothing gets done, and they come back rested. Can be taken back until close.
	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool SetDayOff(UStaffData* staff, bool isOff);

	// Answers a raise. False when they were not asking. outHasLeft is only ever true after a no.
	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool AnswerRaise(UStaffData* staff, bool isAllowed, bool& outHasLeft);

	// A mower for a groundskeeper. Goes with them if they leave.
	UFUNCTION(BlueprintCallable, Category = "Staff")
	bool BuyGear(UStaffData* staff);
	static constexpr int32 gearPrice = 200;
	static constexpr int32 gearRestored = 3;       // restored holes before it is offered
	static constexpr float gearFactor = 1.4f;

	// Chance that a no makes them leave, 0 to 1.
	static float GetLeaveChance(const FStaffState& state) { return 0.12f + (1.0f - FMath::Clamp(state.morale, 0.0f, 1.0f)) * 0.5f; }

	// Everybody at work in this job today, each counting 0.5 to 1.5 by skill and mood.
	UFUNCTION(BlueprintPure, Category = "Staff")
	float GetRoleStrength(EStaffRole role) const;

	// Lessons, the shop, and the kitchen and bar when somebody works there.
	UFUNCTION(BlueprintPure, Category = "Staff")
	int32 GetServiceIncome(int32 guests) const;

	// After pay: mood, learning, new raise requests. Fills in lines for the report.
	void FinishDay(TArray<FString>& outNews);

	// The club ended the day in debt. A little is forgiven with a warning. Past that, whoever costs the most
	// finds other work, so a bad week can never grow into a hole nobody climbs out of. They can be hired back.
	void LeaveUnpaid(int32 cash, TArray<FString>& outNews);
	static constexpr int32 debtPatience = 250;

	static FText GetRoleName(EStaffRole role);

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
	static void FillFromApplication(FStaffState& state);
};

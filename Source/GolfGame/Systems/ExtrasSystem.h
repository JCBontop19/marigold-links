// ExtrasSystem.h
// The smaller earners and pastimes: club carts golfers rent, the snack cart, letters in the mailbox,
// and fish. Only numbers live here. AClubCart, AMailbox and AFishingDock show them in the level.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ExtrasSystem.generated.h"

class UGolfSaveGame;
struct FDayReport;

UCLASS()
class GOLFGAME_API UExtrasSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// --- Club carts ---
	static constexpr int32 maxClubCarts = 6;
	static constexpr int32 ridesPerCart = 5;      // in a day
	static constexpr int32 rentalPrice = 14;      // for a cart that seats two
	static constexpr float rideShare = 0.5f;      // of the golfers would rather ride

	UFUNCTION(BlueprintPure, Category = "Extras")
	int32 GetClubCarts() const { return clubCarts; }

	UFUNCTION(BlueprintCallable, Category = "Extras")
	bool AddClubCart();

	int32 GetRentalIncome(int32 guests) const;

	// With the cart return they are charged and washed between rounds.
	int32 GetRidesPerCart() const;

	// --- Driving range ---
	// A bucket is only sold if there are balls to put in it. What was hit lies on the grass until the
	// range cart has been round. By hand only a few buckets get picked up overnight.
	static constexpr int32 ballStock = 2000;
	static constexpr int32 ballsPerBucket = 40;
	static constexpr int32 bucketsByHand = 12;
	static constexpr int32 bucketPrice = 8;

	UFUNCTION(BlueprintPure, Category = "Extras")
	int32 GetRangeBalls() const { return rangeBalls; }

	// Picked up by a cart, one at a time.
	void PickRangeBalls(int32 amount) { rangeBalls = FMath::Max(0, rangeBalls - amount); }

	int32 GetBucketsReady() const { return (ballStock - rangeBalls) / ballsPerBucket; }
	int32 SellBuckets(int32 wanted);   // how many there were balls for

	// --- Snack cart ---
	static constexpr float snackPerGuest = 2.0f;

	// What somebody hired for it sells in a day. Nothing without the cart.
	int32 GetSnackIncome(int32 guests) const;

	// Sold by the player, paid straight away.
	void SellSnacks(int32 amount);
	int32 GetSoldToday() const { return soldToday; }

	// --- Letters ---
	static constexpr int32 mailRestored = 2;      // restored holes before the mailbox is put up

	struct FLetter
	{
		FString from;
		FString words;
		int32 cash = 0;
		int32 compost = 0;
		float reputation = 0.0f;
	};

	bool HasMailbox() const;

	UFUNCTION(BlueprintPure, Category = "Extras")
	bool HasLetter() const;

	// Takes today's letter out of the box, with whatever is in the envelope.
	FLetter OpenLetter();

	// --- Fishing ---
	static constexpr int32 fishKinds = 5;
	static constexpr int32 bitesPerDay = 8;

	struct FFish
	{
		const TCHAR* name;
		float smallest;   // inches
		float biggest;
		int32 price;      // at the middle size
		float share;
	};
	static const FFish fish[fishKinds];
	static constexpr int32 goldenKoi = 4;         // always goes back in

	struct FCatch
	{
		int32 kind = 0;
		float inches = 0.0f;
		int32 cash = 0;
		bool isRecord = false;
	};

	bool CanFishToday() const { return bitesToday < bitesPerDay; }
	FCatch Catch();
	void LoseFish() { ++bitesToday; }
	int32 GetCaught(int32 kind) const { return caught.IsValidIndex(kind) ? caught[kind] : 0; }
	float GetBiggest(int32 kind) const { return biggest.IsValidIndex(kind) ? biggest[kind] : 0.0f; }

	// Called by the day cycle.
	void FinishReport(FDayReport& report);
	void StartDay();

	// Save and load (called by UGolfSaveSubsystem).
	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	int32 clubCarts = 0;
	int32 soldToday = 0;
	int32 rangeBalls = 0;
	int32 lettersRead = 0;
	int32 lastLetterDay = 0;
	int32 bitesToday = 0;
	TArray<int32> caught;
	TArray<float> biggest;
};

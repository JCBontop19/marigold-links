// MenuSystem.h
// The kitchen and bar menu. The player types any name and picks one of the drawn icons. Every dish
// brings in a little more, as long as somebody cooks or pours.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MenuSystem.generated.h"

class UGolfSaveGame;

USTRUCT(BlueprintType)
struct GOLFGAME_API FMenuDish
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Menu")
	FString name;

	UPROPERTY(BlueprintReadOnly, Category = "Menu")
	int32 icon = 0;
};

UCLASS()
class GOLFGAME_API UMenuSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 maxDishes = 8;
	static constexpr int32 iconCount = 12;
	static constexpr int32 firstDrink = 8;       // icons from here on are drinks, served at the bar
	static constexpr int32 maxNameLength = 24;
	static constexpr float moneyPerDish = 0.35f; // per guest

	UFUNCTION(BlueprintPure, Category = "Menu")
	TArray<FMenuDish> GetDishes() const { return dishes; }

	// Trims the name. False when it is empty, already on the menu, or the menu is full.
	UFUNCTION(BlueprintCallable, Category = "Menu")
	bool AddDish(const FString& name, int32 icon);

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RemoveDish(int32 index);

	// Empty when nothing is on the menu.
	FString GetRandomDish() const;

	int32 CountDishes(bool isDrink) const;

	void ResetToNewGame();
	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);

private:
	UPROPERTY()
	TArray<FMenuDish> dishes;
};

// GolfControls.h
// Every key and button in one place. The game itself only ever listens to its original keys (E, Q, R,
// left click and so on). What the player really presses, on a controller or on keys they picked
// themselves, is turned into those keys here, before anything else sees it.
//
// While a menu is open the left stick moves the pointer, the D-pad jumps from button to button, A
// presses and B goes back. That works in every menu without changing any of them.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GolfControls.generated.h"

struct FGolfControl
{
	const TCHAR* name;      // on the controls screen, and in the settings file
	FKey game;              // what the game listens to
	FKey pad;               // on a controller. Invalid = only on the keyboard
	bool canChange;         // the player may pick another key
};

class FGolfInputProcessor;
class UUserWidget;

UCLASS()
class GOLFGAME_API UGolfControls : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static const TArray<FGolfControl>& GetAll();

	// The key the player presses for something the game knows as this key.
	FKey GetKey(const FKey& game) const;

	// The other way round. Invalid for a key that has been given away and does nothing now.
	FKey GetGameKey(const FKey& pressed) const;

	// If another control had this key, the two swap.
	void SetKey(int32 control, const FKey& key);
	void ResetKeys();

	bool IsUsingPad() const { return isUsingPad; }
	void SetUsingPad(bool isPad) { isUsingPad = isPad; }

	// The next key pressed goes to this instead of the game. An invalid key means the player gave up.
	void WaitForKey(TFunction<void(const FKey&)> onKey) { waiting = MoveTemp(onKey); }
	bool TakeWaiting(const FKey& key);
	bool IsWaiting() const { return static_cast<bool>(waiting); }

	// "E", "Space" or "RT": what to print on a key cap.
	FString GetKeyName(const FKey& game) const;

	// Swaps the keys named in a sentence for the ones in use: "R to turn" becomes "LB to turn".
	FString Describe(const FString& text) const;

	// The pointer is showing, so buttons belong to a menu.
	bool IsInMenu() const;

	// B, or Escape: closes whatever is on top. False if there was nothing to close.
	bool GoBack();

	static UGolfControls* Get(const UObject* object);

private:
	void Load();
	void Save() const;

	TArray<FKey> keys;                             // one for each control
	TFunction<void(const FKey&)> waiting;
	TSharedPtr<FGolfInputProcessor> processor;
	bool isUsingPad = false;
};

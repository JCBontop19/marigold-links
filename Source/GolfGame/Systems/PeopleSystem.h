// PeopleSystem.h
// How everybody looks: the player's own manager, the color of the crew's uniforms, and the golfers.
// A new golfer gets a face, hair and clothes picked at random. Some of them come back another day,
// and then they look exactly as they did the first time and are known by name.
//
// The models are /Game/Models/People/SK_Man1-6 and SK_Woman1-5. Every one has the same parts, and the
// colors go in as custom primitive data, so everybody shares the same few materials.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PeopleSystem.generated.h"

class UGolfSaveGame;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FStreamableHandle;

// Every number is a place in one of the lists below.
USTRUCT()
struct GOLFGAME_API FPersonLook
{
	GENERATED_BODY()

	UPROPERTY()
	int32 face = 3;

	UPROPERTY()
	int32 tone = 1;

	UPROPERTY()
	bool isOlder = false;

	UPROPERTY()
	int32 hair = 0;

	UPROPERTY()
	int32 hairColor = 1;

	UPROPERTY()
	int32 eyes = 0;

	UPROPERTY()
	bool hasZip = true;      // a quarter-zip instead of a polo

	UPROPERTY()
	bool hasShorts = false;  // or a skirt

	UPROPERTY()
	bool hasCap = false;

	UPROPERTY()
	int32 shirt = 5;

	UPROPERTY()
	int32 trim = 0;

	UPROPERTY()
	int32 pants = 9;

	UPROPERTY()
	int32 cap = 5;

	UPROPERTY()
	int32 shoes = 1;

	bool operator==(const FPersonLook& other) const;
};

// Somebody who has played here before.
USTRUCT()
struct GOLFGAME_API FKnownGuest
{
	GENERATED_BODY()

	UPROPERTY()
	FString name;

	UPROPERTY()
	int32 look = 0;      // MakeGolfer(look) is what they wear

	UPROPERTY()
	int32 visits = 0;
};

DECLARE_MULTICAST_DELEGATE(FOnPeopleChanged);

UCLASS()
class GOLFGAME_API UPeopleSystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& collection) override;

	static constexpr int32 faceCount = 11;
	static constexpr int32 firstWoman = 6;
	static constexpr int32 toneCount = 6;
	static constexpr int32 hairCount = 4;
	static constexpr int32 hairColorCount = 8;
	static constexpr int32 eyeCount = 5;
	static constexpr int32 clothCount = 16;
	static constexpr int32 shoeCount = 4;

	static bool IsWoman(const FPersonLook& look) { return look.face >= firstWoman; }
	static FLinearColor GetToneColor(int32 tone, bool isWoman);   // about how it looks, for the button
	static FLinearColor GetHairColor(int32 color);
	static FLinearColor GetEyeColor(int32 color);
	static FLinearColor GetClothColor(int32 color);
	static FText GetClothName(int32 color);
	static FLinearColor GetShoeColor(int32 color);

	// --- The player ---
	const FPersonLook& GetManager() const { return manager; }
	void SetManager(const FPersonLook& look);

	// The sleeves on the player's own hands. Does nothing to a mesh without sleeves.
	static void PaintSleeves(UStaticMeshComponent* hands);

	// --- The crew ---
	int32 GetCrewColor() const { return crewColor; }
	void SetCrewColor(int32 color);

	// The same name is always the same person.
	FPersonLook MakeStaff(const FString& staffName) const;

	// --- Golfers ---
	// The same number is always the same person.
	static FPersonLook MakeGolfer(int32 number);

	// Somebody arrives: a stranger, or a guest from another day. outName is empty for strangers.
	FPersonLook Arrive(int32& outNumber, FString& outName);
	void Leave(int32 number);
	const TArray<FKnownGuest>& GetKnownGuests() const { return known; }

	// How many golfers may come back another day.
	UFUNCTION(BlueprintPure, Category = "People")
	int32 GetKnownCount() const { return known.Num(); }

	// --- Getting dressed ---
	// Puts the whole look on the mesh. Tools and bag are hidden: whoever owns the person shows those.
	static void Dress(USkeletalMeshComponent& mesh, const FPersonLook& look, bool hasClipboard = false, bool hasGlove = true);
	// Call it where the mesh component is made. The skin cache works on every outfit and haircut, hidden or
	// not, which cost ten times as much as the people themselves.
	static void SetUpMesh(USkeletalMeshComponent& mesh);
	static void ShowPart(USkeletalMeshComponent& mesh, FName slot, bool isShown);

	// Photographs of the staff, by name. AManagerView takes them.
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<class UMaterialInstanceDynamic>> portraits;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<class UTextureRenderTarget2D>> films;

	FOnPeopleChanged onManagerChanged;
	FOnPeopleChanged onCrewChanged;

	void WriteToSave(UGolfSaveGame& save) const;
	void ReadFromSave(const UGolfSaveGame& save);
	void ResetToNewGame();

private:
	static constexpr int32 maxKnown = 60;
	static constexpr float knownChance = 0.35f;   // of the strangers decide to come back some day

	FPersonLook manager;
	int32 crewColor = 7;
	TArray<FKnownGuest> known;
	TSet<int32> here;      // on the course right now, so nobody is in two places

	TSharedPtr<FStreamableHandle> models;
};

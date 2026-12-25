// GolfAudioSubsystem.h
// Every sound in the game. Loops (birds, wind, water, mower) fade up and down here each frame, and
// one-shots play from the events the other systems already send. Files are /Game/Audio/S_<name>.
//
// Water and the fireplace play from actors in the level tagged Sound.Stream, Sound.Falls and
// Sound.Fire. Move or add tagged Target Points to change where they are heard.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Data/GolfTypes.h"
#include "GolfAudioSubsystem.generated.h"

class APawn;
class UAudioComponent;
class USoundAttenuation;
class USoundWave;

UCLASS()
class GOLFGAME_API UGolfAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void OnWorldBeginPlay(UWorld& inWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UGolfAudioSubsystem, STATGROUP_Tickables); }

	// Plays a sound everywhere, or at a spot in the world. Safe to call with anything, does nothing
	// when there is no game world or no such sound.
	static void Play(const UObject* worldContext, const TCHAR* soundName, float volume = 1.0f, float pitchSpread = 0.0f);
	static void PlayAt(const UObject* worldContext, const TCHAR* soundName, const FVector& location, float volume = 1.0f);

	// The clubhouse interior sits off to the side of the course, past this X.
	static bool IsIndoors(const FVector& location) { return location.X > 160000.0; }

	// What the mower is doing, for the mower model. Engine is 0 (off) to 1 (cutting).
	float GetEngineLevel() const { return engineLevel; }

	// 0 just after a footstep, 1 right before the next. The camera moves with it.
	float GetStepPhase() const { return stepPhase; }

private:
	UFUNCTION()
	void HandlePhaseChanged(EDayPhase newPhase);

	UFUNCTION()
	void HandleCashChanged(int32 newCash);

	UFUNCTION()
	void HandleHoleUnlocked(int32 holeNumber);

	UFUNCTION()
	void HandleTierChanged(int32 newTier);

	UFUNCTION()
	void HandleRoomBuilt(FName roomID);

	UFUNCTION()
	void HandleItemPlaced(FPlacedItem placedItem);

	UFUNCTION()
	void HandleWeedPulled(int32 holeNumber);

	UFUNCTION()
	void HandleGoalsChanged();

	UFUNCTION()
	void HandleGameLoaded();

	void ApplyPrefs();
	void FindSoundSpots();
	void TickMusic(float deltaTime);

	UPROPERTY()
	TObjectPtr<class UAudioComponent> musicPlayer;
	float musicPause = 4.0f;
	int32 lastSong = -1;

	void TickNature(float deltaTime, const APawn* pawn);
	void TickMower(float deltaTime, const APawn* pawn);
	void TickFootsteps(float deltaTime, const APawn* pawn);
	const TCHAR* GetGroundName(const APawn* pawn, bool isIndoors) const;
	int32 CountDoneGoals() const;

	USoundWave* FindSound(FName soundName);

	// Moves a loop toward a volume, starting and stopping it as needed. With a location it is heard
	// from there, otherwise everywhere.
	void SetLoop(FName soundName, float volume, float pitch, float deltaTime, float fadeSpeed = 1.5f, const FVector* location = nullptr);

	UPROPERTY()
	TMap<FName, TObjectPtr<USoundWave>> sounds;

	UPROPERTY()
	TMap<FName, TObjectPtr<UAudioComponent>> loops;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> nearAttenuation;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> wideAttenuation;

	TMap<FName, float> loopVolumes;
	TArray<FVector> streamSpots;
	TArray<FVector> fallsSpots;
	TArray<FVector> fireSpots;
	FVector streamHeard = FVector::ZeroVector;

	int32 prefsRevision = -1;
	bool hasMix = false;
	bool isMenuWorld = false;
	bool wasIndoors = false;
	bool hasPlace = false;

	int32 lastCash = 0;
	int32 lastDoneGoals = 0;
	int32 lastTier = 0;
	float quietTime = 0.0f;         // cash sounds are skipped for a moment after a load

	float engineLevel = 0.0f;
	float engineHold = 0.0f;        // seconds the engine keeps idling after the last use
	float enginePitch = 1.0f;
	float engineDelay = 0.0f;       // the starter cord comes first
	int32 engineTier = -1;

	float stepDistance = 0.0f;
	float stepPhase = 0.0f;
	float stepPause = 0.0f;
	int32 lastStep = -1;
	bool wasOnGround = true;
};

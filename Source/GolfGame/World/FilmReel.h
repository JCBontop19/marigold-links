// FilmReel.h
// Makes videos inside the game: a camera on a track, every frame saved as a picture. While it films, the
// game takes exactly one step per picture, so the video is smooth however long a picture takes.
// Used from Python in the editor (Saved/ImportModels). It does nothing in the finished game.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FilmReel.generated.h"

UCLASS()
class GOLFGAME_API UFilmReel : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UFilmReel, STATGROUP_Tickables); }

	// Glides through the places and looks at the targets, both on smooth curves. Without places it films
	// through the player's own eyes. An empty folder only shows the shot. ease: 0 steady, 1 slow start and end.
	// follow: the places and targets are then relative to that actor, turning with it.
	UFUNCTION(BlueprintCallable, Category = "Golf|Film")
	void Shoot(const TArray<FVector>& places, const TArray<FVector>& targets, const TArray<float>& views, float seconds, const FString& folder,
		float ease = 0.5f, int32 framesPerSecond = 60, bool withScreens = false, AActor* follow = nullptr, float blurDistance = 0.0f);

	UFUNCTION(BlueprintPure, Category = "Golf|Film")
	bool IsShooting() const { return left > 0; }

	UFUNCTION(BlueprintPure, Category = "Golf|Film")
	int32 GetFrame() const { return frame; }

	UFUNCTION(BlueprintCallable, Category = "Golf|Film")
	void Cut();

	// Back to the player's view.
	UFUNCTION(BlueprintCallable, Category = "Golf|Film")
	void Wrap();

private:
	void PlaceCamera(float t);
	void SavePicture();

	UPROPERTY()
	TObjectPtr<class ACameraActor> camera;

	TArray<FVector> track;
	TArray<FVector> looks;
	TArray<float> angles;
	TWeakObjectPtr<AActor> followed;
	FString into;
	float smooth = 0.5f;
	float focus = 0.0f;
	bool hasScreens = false;
	int32 total = 0;
	int32 left = 0;
	int32 frame = 0;
	int32 warmUp = 0;       // frames before the first picture, for shadows and grass to settle
	FIntPoint size = FIntPoint::ZeroValue;
};

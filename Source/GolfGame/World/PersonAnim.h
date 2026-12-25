// PersonAnim.h
// Plays one movement on a person and fades from the last one. No animation Blueprint needed:
// whoever owns the person calls Play when something changes and Advance every frame.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "PersonAnim.generated.h"

class UAnimSequence;

UCLASS(Transient, NotBlueprintable)
class GOLFGAME_API UPersonAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Does nothing if this movement is already playing.
	void Play(UAnimSequence* sequence, bool isLooping, float fadeSeconds = 0.3f, float startAt = 0.0f);
	void Advance(float deltaTime, float rate = 1.0f);
	const UAnimSequence* GetPlaying() const { return now; }

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> now;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> before;

	float nowTime = 0.0f;
	float beforeTime = 0.0f;
	float fade = 1.0f;          // 0 = still the last movement, 1 = all the new one
	float fadeLength = 0.3f;
	bool isLoopingNow = true;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};

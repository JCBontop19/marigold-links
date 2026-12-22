// GuestGolfer.h
// One visible guest. Walks a GolferPath, stops to swing on the tee, the fairway and the green, then
// leaves. Built from separate low-poly parts that are rotated in code, so it needs no skeleton.
// Set the part meshes in a Blueprint child (BP_GuestGolfer). Each part's material needs a "Color"
// vector parameter; clothes get a random color from the palettes below.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GuestGolfer.generated.h"

class AGolferPath;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class GOLFGAME_API AGuestGolfer : public AActor
{
	GENERATED_BODY()

public:
	AGuestGolfer();

	virtual void Tick(float deltaTime) override;

	// Starts walking. sideOffsetCm keeps members of a group side by side.
	void StartRound(AGolferPath* inPath, float sideOffsetCm, float startDelay);

	// The course has closed: stop playing and walk off quickly.
	void HurryUp() { isHurrying = true; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Golfer")
	float walkSpeedCm = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Golfer")
	TArray<FLinearColor> shirtColors;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Golfer")
	TArray<FLinearColor> trouserColors;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Golfer")
	TArray<FLinearColor> skinColors;

	// Landscape height under a point. False if there is no landscape there.
	static bool FindGround(const UWorld* world, const FVector& location, float& outZ);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> head;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> hat;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> legLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> legRight;

	// Both arms and the club swing together from the shoulders.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> arms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Golfer")
	TObjectPtr<UStaticMeshComponent> club;

private:
	static void Tint(UStaticMeshComponent* part, const FLinearColor& color, int32 slot = 0);
	void PlaceOnPath(float deltaTime);

	TWeakObjectPtr<AGolferPath> path;
	TArray<float> stops;            // distances along the path where a shot is played
	int32 nextStop = 0;
	float distance = 0.0f;
	float pathLength = 0.0f;
	float sideOffset = 0.0f;
	float waitTime = 0.0f;          // standing around before or after a shot
	float swingTime = -1.0f;        // below 0 = not swinging
	float groundTimer = 0.0f;
	float groundZ = 0.0f;
	float smoothZ = 0.0f;
	bool hasGround = false;
	bool isHurrying = false;
};

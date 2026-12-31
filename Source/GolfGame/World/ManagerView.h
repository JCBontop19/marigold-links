// ManagerView.h
// A little photo studio high above the course. ManagerPanel shows its picture while the player picks
// a face and clothes. It keeps moving while the game is paused.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Systems/PeopleSystem.h"
#include "ManagerView.generated.h"

class UAnimSequence;
class UPointLightComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

UCLASS()
class GOLFGAME_API AManagerView : public AActor
{
	GENERATED_BODY()

public:
	AManagerView();

	virtual void Tick(float deltaTime) override;

	static AManagerView* Open(UWorld* world);

	// The face of somebody who works here, on paper. The first time it is empty for a moment, until the
	// photograph has been taken. Taken again when the uniforms change color.
	static class UMaterialInterface* GetPortrait(UWorld* world, const FString& staffName);

	void Wear(const FPersonLook& look);
	void Turn(float degrees) { wantedYaw += degrees; }
	void ShowFace(bool isClose) { isCloseUp = isClose; }
	UTextureRenderTarget2D* GetPicture() const { return picture; }

private:
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> person;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> stand;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> backdrop;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> keyLight;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> fillLight;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> camera;

	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> picture;

	UPROPERTY()
	TObjectPtr<UAnimSequence> idle;

	void TickPortraits(float deltaTime);
	void Hang();   // the backdrop
	bool isPhotographer = false;
	TArray<FString> waiting;         // whose portrait is next
	float posing = 0.0f;

	float yaw = 0.0f;
	float wantedYaw = 0.0f;
	bool isCloseUp = false;
	float close = 0.0f;
};

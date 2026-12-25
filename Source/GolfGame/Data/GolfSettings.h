// GolfSettings.h
// Project Settings > Game > Golf Game. Points the subsystems at the data registry asset
// and at the course-shape mask assets.
// Requires "DeveloperSettings" in your Build.cs PublicDependencyModuleNames.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GolfSettings.generated.h"

class UGolfDataRegistry;
class UTextureRenderTarget2D;
class UMaterialInterface;
class AGuestGolfer;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Golf Game"))
class GOLFGAME_API UGolfSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UGolfSettings()
	{
		CategoryName = TEXT("Game");
	}

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UGolfDataRegistry> dataRegistry;

	// ---- Guests on the course ----

	// Blueprint child of GuestGolfer spawned during open hours. Empty = no visible guests.
	UPROPERTY(Config, EditAnywhere, Category = "Guests")
	TSoftClassPtr<AGuestGolfer> golferClass;

	// ---- Course shapes (fairway / green mask drawn from HoleCoverageZone boxes) ----

	// Render target the shapes are drawn into (RGBA8, 8192 x 8192). R = fairway, G = green, B = rough.
	UPROPERTY(Config, EditAnywhere, Category = "Course Shapes")
	TSoftObjectPtr<UTextureRenderTarget2D> shapeMaskTarget;

	// User Interface / Additive material that stamps one rounded rectangle (M_ShapeStamp).
	UPROPERTY(Config, EditAnywhere, Category = "Course Shapes")
	TSoftObjectPtr<UMaterialInterface> shapeStampMaterial;

	// World XY (cm) of the mask's top-left corner. Same as MowOrigin in MPC_Course.
	UPROPERTY(Config, EditAnywhere, Category = "Course Shapes")
	FVector2D maskOrigin = FVector2D(-13000.0, -64000.0);

	// World size (cm) the mask covers. Same as MowSize in MPC_Course.
	UPROPERTY(Config, EditAnywhere, Category = "Course Shapes")
	float maskSize = 126000.0f;
};

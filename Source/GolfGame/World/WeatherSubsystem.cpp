// WeatherSubsystem.cpp

#include "World/WeatherSubsystem.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 dropCount = 2200;
	constexpr double rainReach = 1100.0;     // half the box of rain that travels with the camera
	constexpr double fallSpeed = 1500.0;
}

int32 UWeatherSubsystem::forced = -1;

static FAutoConsoleCommand GolfWeatherCmd(
	TEXT("golf.Weather"),
	TEXT("golf.Weather <0 sun, 1 clouds, 2 rain, -1 by the day>: force the weather for testing."),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& args)
	{
		UWeatherSubsystem::forced = args.Num() > 0 ? FCString::Atoi(*args[0]) : -1;
	}));

bool UWeatherSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

EWeather UWeatherSubsystem::GetWeather(int32 day)
{
	if (forced >= 0)
	{
		return static_cast<EWeather>(FMath::Min(forced, 2));
	}
	if (day <= 2)
	{
		return EWeather::Sunny;   // the first days show the course at its best
	}
	const float roll = FRandomStream(day * 7919 + 13).FRand();
	return roll < 0.20f ? EWeather::Rain : roll < 0.45f ? EWeather::Cloudy : EWeather::Sunny;
}

float UWeatherSubsystem::GetRainEndHour(int32 day)
{
	return FRandomStream(day * 1319 + 7).FRandRange(11.0f, 16.0f);
}

FText UWeatherSubsystem::GetName(EWeather weather)
{
	switch (weather)
	{
	case EWeather::Rain:   return NSLOCTEXT("Weather", "Rain", "Rain");
	case EWeather::Cloudy: return NSLOCTEXT("Weather", "Cloudy", "Cloudy");
	default:               return NSLOCTEXT("Weather", "Sunny", "Sunny");
	}
}

void UWeatherSubsystem::Build()
{
	holder = GetWorld()->SpawnActor<AActor>();
	if (!holder)
	{
		return;
	}
	USceneComponent* root = NewObject<USceneComponent>(holder);
	holder->SetRootComponent(root);
	root->RegisterComponent();

	mood = NewObject<UPostProcessComponent>(holder);
	mood->SetupAttachment(root);
	mood->bUnbound = true;
	mood->Priority = 5.0f;
	mood->BlendWeight = 0.0f;
	mood->Settings.bOverride_ColorSaturation = true;
	mood->Settings.ColorSaturation = FVector4(0.62, 0.66, 0.74, 1.0);
	mood->Settings.bOverride_ColorGain = true;
	mood->Settings.ColorGain = FVector4(0.80, 0.86, 0.94, 1.0);
	mood->RegisterComponent();

	drops = NewObject<UInstancedStaticMeshComponent>(holder);
	drops->SetupAttachment(root);
	drops->SetMobility(EComponentMobility::Movable);
	drops->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	if (UMaterialInterface* material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Audio/M_Rain.M_Rain"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		drops->SetMaterial(0, material);
	}
	drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	drops->SetCastShadow(false);
	drops->SetCanEverAffectNavigation(false);
	drops->RegisterComponent();
	TArray<FTransform> start;
	for (int32 i = 0; i < dropCount; ++i)
	{
		places.Add(FVector(FMath::FRandRange(-rainReach, rainReach), FMath::FRandRange(-rainReach, rainReach), FMath::FRandRange(-rainReach, rainReach)));
		start.Add(FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, -100000.0), FVector(0.0038, 0.0038, 0.75)));
	}
	drops->AddInstances(start, false, true);
}

void UWeatherSubsystem::MoveDrops(float deltaTime, const FVector& eye)
{
	TArray<FTransform> now;
	now.Reserve(places.Num());
	const int32 shown = FMath::RoundToInt(places.Num() * rain);
	auto wrap = [](double value) { return value - 2.0 * rainReach * FMath::FloorToDouble((value + rainReach) / (2.0 * rainReach)); };
	for (int32 i = 0; i < places.Num(); ++i)
	{
		FVector& place = places[i];
		place.Z -= fallSpeed * deltaTime;
		place.X += 90.0 * deltaTime;
		// Drops keep their place in the world and wrap round the camera as it moves.
		const FVector near(wrap(place.X - eye.X), wrap(place.Y - eye.Y), wrap(place.Z - eye.Z));
		now.Add(FTransform(FRotator(3.0, 0.0, 0.0), i < shown && near.SizeSquared2D() > FMath::Square(160.0) ? eye + near : FVector(0.0, 0.0, -100000.0), FVector(0.0038, 0.0038, 0.75)));
	}
	drops->BatchUpdateInstancesTransforms(0, now, true, true, true);
}

void UWeatherSubsystem::BrightenDawn(float hour)
{
	const float wanted = hour < 12.0f ? 1.0f - FMath::SmoothStep(5.5f, 6.5f, hour) : 0.0f;
	if (FMath::Abs(wanted - dawn) < 0.004f)
	{
		return;
	}
	if (!sky.IsValid() || !lens.IsValid())
	{
		for (TActorIterator<ASkyLight> it(GetWorld()); it && !sky.IsValid(); ++it)
		{
			sky = it->GetLightComponent();
			skyByDay = sky.IsValid() ? sky->Intensity : 0.0f;
		}
		for (TActorIterator<APostProcessVolume> it(GetWorld()); it && !lens.IsValid(); ++it)
		{
			if (it->bUnbound && it->Settings.bOverride_AutoExposureBias)
			{
				lens = *it;
				lensByDay = it->Settings.AutoExposureBias;
			}
		}
		if (!sky.IsValid() || !lens.IsValid())
		{
			return;
		}
	}
	dawn = wanted;
	sky->SetIntensity(skyByDay * (1.0f + 3.5f * dawn));
	lens->Settings.AutoExposureBias = lensByDay + 0.7f * dawn;
}

void UWeatherSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	const UDayCycleSubsystem* dayCycle = world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	const APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	if (!dayCycle || !controller || !world->GetName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	const EWeather weather = GetWeather(dayCycle->GetCurrentDay());
	const float hour = dayCycle->GetCurrentTimeMinutes() / 60.0f;
	const float dryHour = GetRainEndHour(dayCycle->GetCurrentDay());
	BrightenDawn(hour);
	const bool isRaining = weather == EWeather::Rain && hour < dryHour;
	rain = FMath::FInterpConstantTo(rain, isRaining ? 1.0f : 0.0f, deltaTime, 0.15f);
	rainbow = FMath::FInterpConstantTo(rainbow, weather == EWeather::Rain && rain < 0.4f && hour >= dryHour && hour < FMath::Min(dryHour + 2.0f, 18.5f) ? 1.0f : 0.0f, deltaTime, 0.08f);
	gray = FMath::FInterpConstantTo(gray, isRaining ? 1.0f : weather == EWeather::Rain ? 0.12f : weather == EWeather::Cloudy ? 0.45f : 0.0f, deltaTime, 0.15f);
	if (gray <= 0.0f && !holder)
	{
		return;
	}
	if (!holder)
	{
		Build();
	}
	if (!drops || !mood)
	{
		return;
	}
	FVector eye;
	FRotator look;
	controller->GetPlayerViewPoint(eye, look);
	const bool isIndoors = UGolfAudioSubsystem::IsIndoors(eye);
	mood->BlendWeight = isIndoors ? 0.0f : gray;
	// Haze swallows the blue sky. The density the level came with is remembered on the first try.
	static float clearDensity = -1.0f;
	static TWeakObjectPtr<UExponentialHeightFogComponent> haze;
	if (!haze.IsValid())
	{
		for (TActorIterator<AExponentialHeightFog> it(world); it; ++it)
		{
			haze = it->GetComponent();
			clearDensity = haze.IsValid() ? haze->FogDensity : 0.0f;
			break;
		}
	}
	if (haze.IsValid())
	{
		haze->SetFogDensity(clearDensity + gray * 0.045f);
	}
	drops->SetVisibility(rain > 0.0f && !isIndoors);
	if (rain > 0.0f && !isIndoors)
	{
		MoveDrops(deltaTime, eye);
	}
}

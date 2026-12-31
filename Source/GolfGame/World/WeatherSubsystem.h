// WeatherSubsystem.h
// Sun, clouds or rain, one for each day. The day number decides, so tomorrow can be forecast and
// nothing needs saving. Rain waters the grass but keeps some golfers at home.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WeatherSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UPostProcessComponent;

UENUM(BlueprintType)
enum class EWeather : uint8
{
	Sunny,
	Cloudy,
	Rain
};

UCLASS()
class GOLFGAME_API UWeatherSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* outer) const override;
	virtual void Tick(float deltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UWeatherSubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintPure, Category = "Weather")
	static EWeather GetWeather(int32 day);

	static FText GetName(EWeather weather);

	// How many golfers come compared to a sunny day.
	static float GetGuestFactor(int32 day) { return GetWeather(day) == EWeather::Rain ? 0.65f : 1.0f; }
	static constexpr float rainRestore = 0.02f;   // fairways and greens, once a day

	// A rainy day clears up at this hour.
	static float GetRainEndHour(int32 day);

	// 0 to 1: a rainbow for a while after the rain stops.
	float GetRainbow() const { return rainbow; }

	// 0 to 1, follows the weather softly. Used by the rain sound.
	float GetRain() const { return rain; }

	// -1 = by the day. Otherwise this weather, for testing: golf.Weather <0..2>
	static int32 forced;

private:
	void Build();
	void MoveDrops(float deltaTime, const FVector& eye);

	// Before sunrise the ground was too black to mow. More light from the sky, gone by half past six.
	void BrightenDawn(float hour);
	TWeakObjectPtr<class USkyLightComponent> sky;
	TWeakObjectPtr<class APostProcessVolume> lens;
	float skyByDay = 0.0f;
	float lensByDay = 0.0f;
	float dawn = -1.0f;

	UPROPERTY()
	TObjectPtr<AActor> holder;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> drops;

	UPROPERTY()
	TObjectPtr<UPostProcessComponent> mood;

	TArray<FVector> places;
	float rain = 0.0f;
	float gray = 0.0f;
	float rainbow = 0.0f;
};

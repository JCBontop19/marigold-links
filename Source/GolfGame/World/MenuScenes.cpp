// MenuScenes.cpp

#include "World/MenuScenes.h"
#include "Systems/DayCycleSubsystem.h"
#include "Camera/CameraActor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	constexpr float driftSeconds = 70.0f;      // one way
	const TCHAR* const section = TEXT("GolfGame.Prefs");
	const TCHAR* const lastKey = TEXT("LastMenuShot");
}

bool UMenuScenesSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

float UMenuScenesSubsystem::ReadTag(const AActor& actor, const TCHAR* name, float fallback)
{
	for (const FName& tag : actor.Tags)
	{
		FString text = tag.ToString();
		if (text.RemoveFromStart(name))
		{
			return FCString::Atof(*text);
		}
	}
	return fallback;
}

void UMenuScenesSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	if (!inWorld.GetMapName().Contains(TEXT("MainMenu")))
	{
		return;
	}
	for (TActorIterator<ACameraActor> it(&inWorld); it; ++it)
	{
		if (it->ActorHasTag(TEXT("MenuShot")))
		{
			shots.Add(*it);
		}
	}
	shots.Sort([](const TWeakObjectPtr<ACameraActor>& a, const TWeakObjectPtr<ACameraActor>& b) { return a->GetName() < b->GetName(); });
	if (shots.Num() == 0)
	{
		return;
	}
	// The next one in the row. Coming back from the course moves on as well.
	int32 last = -1;
	if (GConfig)
	{
		GConfig->GetInt(section, lastKey, last, GGameUserSettingsIni);
	}
	const int32 number = (last + 1) % shots.Num();
	if (GConfig)
	{
		GConfig->SetInt(section, lastKey, number, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	Show(number);
}

void UMenuScenesSubsystem::Deinitialize()
{
	const UWorld* world = GetWorld();
	UDayCycleSubsystem* dayCycle = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	if (dayCycle && shots.Num() > 0)
	{
		dayCycle->SetPreviewTime(-1.0f);
	}
	Super::Deinitialize();
}

void UMenuScenesSubsystem::Show(int32 number)
{
	if (!shots.IsValidIndex(number) || !shots[number].IsValid())
	{
		return;
	}
	if (ACameraActor* before = shown.Get())
	{
		before->SetActorTransform(start);
	}
	shown = shots[number];
	start = shown->GetActorTransform();
	age = 0.0f;
	if (UDayCycleSubsystem* dayCycle = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UDayCycleSubsystem>() : nullptr)
	{
		dayCycle->SetPreviewTime(ReadTag(*shown, TEXT("Time."), 720.0f));
	}
}

void UMenuScenesSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	ACameraActor* camera = shown.Get();
	APlayerController* controller = GetWorld()->GetFirstPlayerController();
	if (!camera || !controller)
	{
		return;
	}
	if (controller->GetViewTarget() != camera)
	{
		controller->SetViewTarget(camera);
	}
	age += deltaTime;
	const float along = 0.5f - 0.5f * FMath::Cos(age / driftSeconds * UE_PI);   // there and back, without a stop you can see
	const FVector side = start.GetRotation().GetRightVector() * ReadTag(*camera, TEXT("Slide."), 200.0f);
	camera->SetActorLocation(start.GetLocation() + side * along + FVector(0.0, 0.0, ReadTag(*camera, TEXT("Rise."), 0.0f) * along));
}

static FAutoConsoleCommandWithWorldAndArgs menuShotCommand(TEXT("golf.MenuShot"), TEXT("Show another view behind the main menu: 0 and up"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world)
	{
		UMenuScenesSubsystem* scenes = world ? world->GetSubsystem<UMenuScenesSubsystem>() : nullptr;
		if (scenes && args.Num() > 0)
		{
			scenes->Show(FCString::Atoi(*args[0]));
		}
	}));

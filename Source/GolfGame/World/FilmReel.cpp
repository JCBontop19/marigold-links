// FilmReel.cpp

#include "World/FilmReel.h"
#include "Async/Async.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

namespace
{
	// A smooth curve through all the points.
	template <typename T>
	T OnFilmTrack(const TArray<T>& points, float t)
	{
		if (points.Num() == 1)
		{
			return points[0];
		}
		const float place = FMath::Clamp(t, 0.0f, 1.0f) * (points.Num() - 1);
		const int32 i = FMath::Min(FMath::FloorToInt32(place), points.Num() - 2);
		const float f = place - i;
		const T& b = points[i];
		const T& c = points[i + 1];
		const T a = i > 0 ? points[i - 1] : b + (b - c);
		const T d = i + 2 < points.Num() ? points[i + 2] : c + (c - b);
		return (b * 2.0f + (c - a) * f + (a * 2.0f - b * 5.0f + c * 4.0f - d) * (f * f) + (b * 3.0f - a - c * 3.0f + d) * (f * f * f)) * 0.5f;
	}
}

bool UFilmReel::ShouldCreateSubsystem(UObject* outer) const
{
#if WITH_EDITOR
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
#else
	return false;
#endif
}

void UFilmReel::Deinitialize()
{
	Cut();
	Super::Deinitialize();
}

void UFilmReel::Shoot(const TArray<FVector>& places, const TArray<FVector>& targets, const TArray<float>& views, float seconds, const FString& folder,
	float ease, int32 framesPerSecond, bool withScreens, AActor* follow, float blurDistance)
{
	track = places;
	looks = targets;
	angles = views;
	followed = follow;
	into = folder;
	smooth = FMath::Clamp(ease, 0.0f, 1.0f);
	focus = blurDistance;
	hasScreens = withScreens;
	total = FMath::Max(1, FMath::RoundToInt32(seconds * framesPerSecond));
	left = total;
	frame = 0;
	warmUp = into.IsEmpty() ? 0 : 24;
	size = FIntPoint::ZeroValue;
	if (!into.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*into, true);
		FApp::SetFixedDeltaTime(1.0 / framesPerSecond);
		FApp::SetUseFixedTimeStep(true);
	}

	APlayerController* controller = UGameplayStatics::GetPlayerController(this, 0);
	if (track.Num() > 0 && looks.Num() > 0 && controller)
	{
		if (!camera)
		{
			camera = GetWorld()->SpawnActor<ACameraActor>();
			camera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		PlaceCamera(0.0f);
		controller->SetViewTarget(camera);
	}
	else if (controller)
	{
		controller->SetViewTarget(controller->GetPawn());
	}
}

void UFilmReel::PlaceCamera(float t)
{
	if (!camera || track.Num() == 0 || looks.Num() == 0)
	{
		return;
	}
	const float eased = FMath::Lerp(t, FMath::SmoothStep(0.0f, 1.0f, t), smooth);
	FVector place = OnFilmTrack(track, eased);
	FVector look = OnFilmTrack(looks, eased);
	if (const AActor* actor = followed.Get())
	{
		const FTransform base(FRotator(0.0, actor->GetActorRotation().Yaw, 0.0), actor->GetActorLocation());
		place = base.TransformPosition(place);
		look = base.TransformPosition(look);
	}
	camera->SetActorLocationAndRotation(place, (look - place).Rotation());
	UCameraComponent* lens = camera->GetCameraComponent();
	lens->SetFieldOfView(angles.Num() > 0 ? OnFilmTrack(angles, eased) : 60.0f);
	lens->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = focus > 0.0f;
	lens->PostProcessSettings.DepthOfFieldFocalDistance = focus > 1.0f ? focus : static_cast<float>(FVector::Dist(place, look));
	lens->PostProcessSettings.bOverride_DepthOfFieldFstop = focus > 0.0f;
	lens->PostProcessSettings.DepthOfFieldFstop = 2.0f;
}

void UFilmReel::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	if (left <= 0)
	{
		return;
	}
	if (warmUp > 0)
	{
		--warmUp;
		PlaceCamera(0.0f);
		return;
	}
	// What is on screen now was drawn with the previous step.
	if (!into.IsEmpty())
	{
		SavePicture();
		++frame;
		--left;
	}
	else
	{
		frame += FMath::Max(1, FMath::RoundToInt32(deltaTime * 60.0f));
		left = FMath::Max(0, total - frame);
	}
	if (left <= 0)
	{
		Cut();
		return;
	}
	PlaceCamera(static_cast<float>(frame) / FMath::Max(1, total - 1));
}

void UFilmReel::SavePicture()
{
	UGameViewportClient* client = GetWorld()->GetGameViewport();
	if (!client || !client->Viewport)
	{
		return;
	}
	TArray<FColor> pixels;
	FIntPoint shape = client->Viewport->GetSizeXY();
	if (hasScreens)
	{
		FIntVector drawn;
		const TSharedPtr<SViewport> widget = client->GetGameViewportWidget();
		if (!widget || !FSlateApplication::Get().TakeScreenshot(widget.ToSharedRef(), pixels, drawn))
		{
			return;
		}
		shape = FIntPoint(drawn.X, drawn.Y);
	}
	else if (!client->Viewport->ReadPixels(pixels))
	{
		return;
	}
	for (FColor& pixel : pixels)
	{
		pixel.A = 255;
	}
	const FString name = FString::Printf(TEXT("%s/f%05d.jpg"), *into, frame);
	Async(EAsyncExecution::ThreadPool, [pixels = MoveTemp(pixels), shape, name]()
	{
		const FImageView image(pixels.GetData(), shape.X, shape.Y, EGammaSpace::sRGB);
		FImageUtils::SaveImageByExtension(*name, image, 95);
	});
}

void UFilmReel::Cut()
{
	left = 0;
	FApp::SetUseFixedTimeStep(false);
}

void UFilmReel::Wrap()
{
	Cut();
	if (APlayerController* controller = UGameplayStatics::GetPlayerController(this, 0))
	{
		controller->SetViewTarget(controller->GetPawn());
	}
}

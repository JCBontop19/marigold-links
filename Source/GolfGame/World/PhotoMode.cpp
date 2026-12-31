// PhotoMode.cpp

#include "World/PhotoMode.h"
#include "World/CourseDecor.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "World/RideSubsystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "UI/GolfUIManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

bool UPhotoModeSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UPhotoModeSubsystem::Toggle(APlayerController& controller)
{
	APawn* pawn = controller.GetPawn();
	UGolfUIManager* ui = GetWorld()->GetGameInstance()->GetSubsystem<UGolfUIManager>();
	if (!pawn || !ui)
	{
		return;
	}
	if (camera)
	{
		camera->Destroy();
		camera = nullptr;
		controller.SetViewTargetWithBlend(pawn, 0.25f);
		pawn->EnableInput(&controller);
		ui->SetHudVisible(true);
		return;
	}
	FVector eyes;
	controller.GetPlayerViewPoint(eyes, view);
	view.Roll = 0.0;
	fieldOfView = 75.0f;
	camera = GetWorld()->SpawnActor<ACameraActor>(eyes, view);
	if (!camera)
	{
		return;
	}
	camera->GetCameraComponent()->bConstrainAspectRatio = false;
	pawn->DisableInput(&controller);
	controller.SetViewTarget(camera);
	ui->SetHudVisible(false);
	UGolfAudioSubsystem::Play(this, TEXT("ui_open"), 0.6f);
}

void UPhotoModeSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	UWorld* world = GetWorld();
	APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
	if (!controller || world->IsPaused() || !world->GetName().Contains(TEXT("Lvl_Course")))
	{
		return;
	}
	const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>();
	const URideSubsystem* ride = world->GetSubsystem<URideSubsystem>();
	const UCourseDecorSubsystem* garden = world->GetSubsystem<UCourseDecorSubsystem>();   // there C is another color
	const bool isBusy = (decor && decor->IsBusy()) || (garden && garden->IsPlacing()) || (ride && ride->IsRiding());
	if (controller->WasInputKeyJustPressed(EKeys::C) && (camera || !isBusy))
	{
		Toggle(*controller);
		return;
	}
	if (camera)
	{
		Fly(deltaTime, *controller);
	}
}

void UPhotoModeSubsystem::Fly(float deltaTime, APlayerController& controller)
{
	auto held = [&controller](const FKey& key) { return controller.IsInputKeyDown(key) ? 1.0f : 0.0f; };
	float turnX = 0.0f;
	float turnY = 0.0f;
	controller.GetInputMouseDelta(turnX, turnY);
	const float zoomed = fieldOfView / 75.0f;
	const auto stick = [&controller](const FKey& key)
	{
		const float tilt = controller.GetInputAnalogKeyState(key);
		return FMath::Abs(tilt) > 0.2f ? tilt : 0.0f;
	};
	turnX += stick(EKeys::Gamepad_RightX) * 40.0f * deltaTime;
	turnY += stick(EKeys::Gamepad_RightY) * 30.0f * deltaTime;
	view.Yaw += turnX * 2.2f * zoomed;
	view.Pitch = FMath::Clamp(view.Pitch + turnY * 2.2f * zoomed, -88.0, 88.0);
	if (controller.WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		fieldOfView = FMath::Max(18.0f, fieldOfView - 6.0f);
	}
	if (controller.WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		fieldOfView = FMath::Min(105.0f, fieldOfView + 6.0f);
	}

	const FVector move = view.RotateVector(FVector(held(EKeys::W) - held(EKeys::S) + stick(EKeys::Gamepad_LeftY), held(EKeys::D) - held(EKeys::A) + stick(EKeys::Gamepad_LeftX), 0.0))
		+ FVector(0.0, 0.0, held(EKeys::E) - held(EKeys::Q));
	const float speed = controller.IsInputKeyDown(EKeys::LeftShift) ? 1500.0f : 450.0f;
	FVector place = camera->GetActorLocation() + move * speed * deltaTime;
	if (const APawn* pawn = controller.GetPawn())
	{
		place = pawn->GetActorLocation() + (place - pawn->GetActorLocation()).GetClampedToMaxSize(maxDistance);
	}
	// Never through the ground.
	FHitResult hit;
	FCollisionQueryParams query;
	query.AddIgnoredActor(controller.GetPawn());
	if (GetWorld()->LineTraceSingleByChannel(hit, camera->GetActorLocation(), place - FVector(0.0, 0.0, 25.0), ECC_Camera, query))
	{
		place = camera->GetActorLocation();
	}
	camera->SetActorLocationAndRotation(place, view);
	camera->GetCameraComponent()->SetFieldOfView(fieldOfView);

	if (controller.WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		const FString name = FPaths::ProjectSavedDir() / TEXT("Photos") / (TEXT("Marigold_") + FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")) + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(name, false, false);
		UGolfAudioSubsystem::Play(this, TEXT("photo"), 0.8f);
	}
}

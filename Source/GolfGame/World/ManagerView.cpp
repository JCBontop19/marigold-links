// ManagerView.cpp

#include "World/ManagerView.h"
#include "World/PersonAnim.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"

namespace
{
	// Far off to the side, and high enough that only sky and hills are behind.
	const FVector studio(-60000.0, 0.0, 26000.0);
}

AManagerView::AManagerView()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	USceneComponent* root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(root);

	person = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Person"));
	person->SetupAttachment(root);
	UPeopleSystem::SetUpMesh(*person);
	person->PrimaryComponentTick.bTickEvenWhenPaused = true;
	person->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	person->SetForcedLOD(1);   // the best one, whatever the distance

	stand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stand"));
	stand->SetupAttachment(root);
	stand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	stand->SetRelativeLocation(FVector(0.0, 0.0, -6.0));
	stand->SetRelativeScale3D(FVector(1.25, 1.25, 0.12));

	backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	backdrop->SetupAttachment(root);
	backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	backdrop->SetCastShadow(false);
	backdrop->bAffectDynamicIndirectLighting = false;   // its color stays off their face
	backdrop->bVisibleInRayTracing = false;
	backdrop->SetRelativeLocationAndRotation(FVector(-170.0, 0.0, 105.0), FRotator(-90.0f, 0.0f, 0.0f));
	backdrop->SetRelativeScale3D(FVector(5.0, 5.0, 1.0));

	keyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Key"));
	keyLight->SetupAttachment(root);
	keyLight->SetRelativeLocation(FVector(210.0, -150.0, 235.0));
	keyLight->SetIntensityUnits(ELightUnits::Candelas);
	keyLight->SetIntensity(12.0f);
	keyLight->SetLightColor(FLinearColor(1.0f, 0.93f, 0.82f));
	keyLight->SetAttenuationRadius(900.0f);
	keyLight->SetSourceRadius(35.0f);

	fillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fill"));
	fillLight->SetupAttachment(root);
	fillLight->SetRelativeLocation(FVector(190.0, 210.0, 120.0));
	fillLight->SetIntensityUnits(ELightUnits::Candelas);
	fillLight->SetIntensity(4.0f);
	fillLight->SetLightColor(FLinearColor(0.85f, 0.92f, 1.0f));
	fillLight->SetAttenuationRadius(900.0f);
	fillLight->SetCastShadows(false);

	camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	camera->SetupAttachment(root);
	camera->bCaptureEveryFrame = false;
	camera->bCaptureOnMovement = false;
	camera->bAlwaysPersistRenderingState = true;
	camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	camera->ShowFlags.SetMotionBlur(false);
	// The same light at noon and at midnight.
	camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	camera->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	camera->PostProcessSettings.AutoExposureBias = 0.35f;
	camera->PostProcessSettings.bOverride_VignetteIntensity = true;
	camera->PostProcessSettings.VignetteIntensity = 0.0f;
	camera->ShowFlags.SetVolumetricFog(false);
}

AManagerView* AManagerView::Open(UWorld* world)
{
	AManagerView* view = world ? world->SpawnActor<AManagerView>(studio, FRotator::ZeroRotator) : nullptr;
	if (!view)
	{
		return nullptr;
	}
	view->picture = NewObject<UTextureRenderTarget2D>(view);
	view->picture->InitCustomFormat(1080, 1560, PF_B8G8R8A8, false);
	view->camera->TextureTarget = view->picture;
	view->Hang();
	view->stand->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	view->stand->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/People/M_Stand.M_Stand"), nullptr, LOAD_NoWarn | LOAD_Quiet));
	view->idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Models/People/AN_Idle.AN_Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	return view;
}

UMaterialInterface* AManagerView::GetPortrait(UWorld* world, const FString& staffName)
{
	UPeopleSystem* people = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UPeopleSystem>() : nullptr;
	if (!people)
	{
		return nullptr;
	}
	if (const TObjectPtr<UMaterialInstanceDynamic>* made = people->portraits.Find(staffName))
	{
		return *made;
	}
	UMaterialInterface* paper = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/People/M_ManagerPhoto.M_ManagerPhoto"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!paper)
	{
		return nullptr;
	}
	UTextureRenderTarget2D* film = NewObject<UTextureRenderTarget2D>(people);
	film->ClearColor = FLinearColor(0.60f, 0.50f, 0.36f);
	film->InitCustomFormat(320, 320, PF_B8G8R8A8, false);
	film->UpdateResourceImmediate(true);
	UMaterialInstanceDynamic* print = UMaterialInstanceDynamic::Create(paper, people);
	print->SetTextureParameterValue(TEXT("Photo"), film);
	people->portraits.Add(staffName, print);
	people->films.Add(staffName, film);

	// One photographer takes them all, one after the other.
	AManagerView* photographer = nullptr;
	for (TActorIterator<AManagerView> it(world); it && !photographer; ++it)
	{
		photographer = it->isPhotographer ? *it : nullptr;
	}
	if (!photographer)
	{
		photographer = world->SpawnActor<AManagerView>(studio + FVector(0.0, 3000.0, 0.0), FRotator::ZeroRotator);
		if (!photographer)
		{
			return print;
		}
		photographer->isPhotographer = true;
		photographer->stand->SetVisibility(false);
		photographer->Hang();
		photographer->idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Models/People/AN_Idle.AN_Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (photographer->waiting.Num() > 0 && photographer->waiting[0] == staffName)
	{
		photographer->posing = 0.0f;   // again, in the new uniform
	}
	photographer->waiting.AddUnique(staffName);
	return print;
}

void AManagerView::TickPortraits(float deltaTime)
{
	const UPeopleSystem* people = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPeopleSystem>() : nullptr;
	const TObjectPtr<UTextureRenderTarget2D>* film = people && waiting.Num() > 0 ? people->films.Find(waiting[0]) : nullptr;
	if (!film)
	{
		Destroy();
		return;
	}
	if (posing <= 0.0f)
	{
		Wear(people->MakeStaff(waiting[0]));
		person->SetRelativeRotation(FRotator(0.0f, 14.0f, 0.0f));
		camera->TextureTarget = *film;
		camera->bCameraCutThisFrame = true;
		const FVector eye(118.0, 0.0, 163.0);
		camera->SetRelativeLocationAndRotation(eye, (FVector(0.0, 0.0, 161.0) - eye).Rotation());
		camera->FOVAngle = 18.0f;
	}
	posing += FMath::Max(deltaTime, 0.001f);
	if (UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance()))
	{
		anim->Advance(deltaTime);
	}
	camera->CaptureSceneDeferred();
	if (posing > 0.30f)   // the light has settled and the edges are smooth
	{
		waiting.RemoveAt(0);
		posing = 0.0f;
	}
}

void AManagerView::Hang()
{
	backdrop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	backdrop->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/People/M_Backdrop.M_Backdrop"), nullptr, LOAD_NoWarn | LOAD_Quiet));
}

void AManagerView::Wear(const FPersonLook& look)
{
	UPeopleSystem::Dress(*person, look, !isPhotographer, false);
	if (!Cast<UPersonAnim>(person->GetAnimInstance()))
	{
		person->SetAnimInstanceClass(UPersonAnim::StaticClass());
	}
	if (UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance()))
	{
		anim->Play(idle, true, 0.0f);
	}
}

void AManagerView::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	deltaTime = FMath::Min(deltaTime, 0.1f);
	if (isPhotographer)
	{
		TickPortraits(deltaTime);
		return;
	}
	yaw = FMath::FInterpTo(yaw, wantedYaw, deltaTime, 7.0f);
	close = FMath::FInterpTo(close, isCloseUp ? 1.0f : 0.0f, deltaTime, 6.0f);
	person->SetRelativeRotation(FRotator(0.0f, yaw, 0.0f));
	if (UPersonAnim* anim = Cast<UPersonAnim>(person->GetAnimInstance()))
	{
		anim->Advance(deltaTime);
	}
	const FVector eye = FMath::Lerp(FVector(385.0, 0.0, 118.0), FVector(96.0, -16.0, 166.0), close);
	const FVector target = FMath::Lerp(FVector(0.0, 0.0, 88.0), FVector(0.0, 0.0, 162.0), close);
	camera->SetRelativeLocationAndRotation(eye, (target - eye).Rotation());
	camera->FOVAngle = FMath::Lerp(23.0f, 24.0f, close);
	camera->CaptureSceneDeferred();
}

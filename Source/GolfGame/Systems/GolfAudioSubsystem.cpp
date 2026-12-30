// GolfAudioSubsystem.cpp

#include "Systems/GolfAudioSubsystem.h"
#include "World/WeatherSubsystem.h"
#include "Components/AudioComponent.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/CourseManager.h"
#include "Systems/MachineSystem.h"
#include "World/MotionFeel.h"
#include "World/RideSubsystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Systems/GolfSaveSubsystem.h"
#include "UI/GolfPrefs.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundWave.h"

namespace
{
	// 0 to 1 to 0 over the day, with an hour or so of fade at each end.
	float DayFade(float minutes)
	{
		return FMath::SmoothStep(300.0f, 370.0f, minutes) * (1.0f - FMath::SmoothStep(1110.0f, 1190.0f, minutes));
	}

	float StopAt(const FVector& from, const TArray<FVector>& spots, FVector& nearest)
	{
		float best = TNumericLimits<float>::Max();
		for (const FVector& spot : spots)
		{
			const float distance = static_cast<float>(FVector::Dist(from, spot));
			if (distance < best)
			{
				best = distance;
				nearest = spot;
			}
		}
		return best;
	}

	// The first person Blueprint owns "is the mow button down". Looked up by name, once per class.
	bool IsMowButtonDown(const APawn* pawn)
	{
		const FBoolProperty* property = pawn ? FindFProperty<FBoolProperty>(pawn->GetClass(), TEXT("isMowing")) : nullptr;
		return property && property->GetPropertyValue_InContainer(pawn);
	}
}

bool UGolfAudioSubsystem::ShouldCreateSubsystem(UObject* outer) const
{
	const UWorld* world = Cast<UWorld>(outer);
	return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UGolfAudioSubsystem::OnWorldBeginPlay(UWorld& inWorld)
{
	Super::OnWorldBeginPlay(inWorld);
	isMenuWorld = inWorld.GetMapName().Contains(TEXT("MainMenu"));

	auto makeAttenuation = [this](float fullVolumeRadius, float falloff)
	{
		USoundAttenuation* attenuation = NewObject<USoundAttenuation>(this);
		attenuation->Attenuation.bAttenuate = true;
		attenuation->Attenuation.bSpatialize = true;
		attenuation->Attenuation.AttenuationShapeExtents = FVector(fullVolumeRadius, 0.0f, 0.0f);
		attenuation->Attenuation.FalloffDistance = falloff;
		return attenuation;
	};
	nearAttenuation = makeAttenuation(300.0f, 3200.0f);
	wideAttenuation = makeAttenuation(900.0f, 11000.0f);

	FindSoundSpots();

	UGameInstance* gameInstance = inWorld.GetGameInstance();
	if (!gameInstance || isMenuWorld)
	{
		return;
	}
	if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
	{
		dayCycle->onPhaseChanged.AddDynamic(this, &UGolfAudioSubsystem::HandlePhaseChanged);
	}
	if (UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>())
	{
		course->onCashChanged.AddDynamic(this, &UGolfAudioSubsystem::HandleCashChanged);
		course->onHoleRestored.AddDynamic(this, &UGolfAudioSubsystem::HandleHoleUnlocked);
		course->onEquipmentTierChanged.AddDynamic(this, &UGolfAudioSubsystem::HandleTierChanged);
		lastTier = course->GetOwnedEquipmentTier();
		lastCash = course->GetPlayerCash();
	}
	if (UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>())
	{
		clubhouse->onRoomBuilt.AddDynamic(this, &UGolfAudioSubsystem::HandleRoomBuilt);
		clubhouse->onItemPlaced.AddDynamic(this, &UGolfAudioSubsystem::HandleItemPlaced);
	}
	if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
	{
		garden->onWeedPulled.AddDynamic(this, &UGolfAudioSubsystem::HandleWeedPulled);
	}
	if (UGoalSystem* goalSystem = gameInstance->GetSubsystem<UGoalSystem>())
	{
		goalSystem->onGoalsChanged.AddDynamic(this, &UGolfAudioSubsystem::HandleGoalsChanged);
	}
	if (UGolfSaveSubsystem* saves = gameInstance->GetSubsystem<UGolfSaveSubsystem>())
	{
		saves->onGameLoaded.AddDynamic(this, &UGolfAudioSubsystem::HandleGameLoaded);
	}
	lastDoneGoals = CountDoneGoals();
	quietTime = 1.0f;
}

void UGolfAudioSubsystem::Deinitialize()
{
	const UWorld* world = GetWorld();
	if (UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr)
	{
		if (UDayCycleSubsystem* dayCycle = gameInstance->GetSubsystem<UDayCycleSubsystem>())
		{
			dayCycle->onPhaseChanged.RemoveAll(this);
		}
		if (UCourseManager* course = gameInstance->GetSubsystem<UCourseManager>())
		{
			course->onCashChanged.RemoveAll(this);
			course->onHoleRestored.RemoveAll(this);
			course->onEquipmentTierChanged.RemoveAll(this);
		}
		if (UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>())
		{
			clubhouse->onRoomBuilt.RemoveAll(this);
			clubhouse->onItemPlaced.RemoveAll(this);
		}
		if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
		{
			garden->onWeedPulled.RemoveAll(this);
		}
		if (UGoalSystem* goalSystem = gameInstance->GetSubsystem<UGoalSystem>())
		{
			goalSystem->onGoalsChanged.RemoveAll(this);
		}
		if (UGolfSaveSubsystem* saves = gameInstance->GetSubsystem<UGolfSaveSubsystem>())
		{
			saves->onGameLoaded.RemoveAll(this);
		}
	}
	for (const TPair<FName, TObjectPtr<UAudioComponent>>& loop : loops)
	{
		if (loop.Value)
		{
			loop.Value->Stop();
		}
	}
	Super::Deinitialize();
}

void UGolfAudioSubsystem::FindSoundSpots()
{
	for (TActorIterator<AActor> it(GetWorld()); it; ++it)
	{
		if (it->ActorHasTag(TEXT("Sound.Stream")))
		{
			streamSpots.Add(it->GetActorLocation());
		}
		else if (it->ActorHasTag(TEXT("Sound.Falls")))
		{
			fallsSpots.Add(it->GetActorLocation());
		}
		else if (it->ActorHasTag(TEXT("Sound.Fire")))
		{
			fireSpots.Add(it->GetActorLocation());
		}
	}
}

// ---------------------------------------------------------------- Playing

USoundWave* UGolfAudioSubsystem::FindSound(FName soundName)
{
	if (const TObjectPtr<USoundWave>* known = sounds.Find(soundName))
	{
		return *known;
	}
	const FString text = soundName.ToString();
	USoundWave* wave = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), *text, *text), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (wave && text.EndsWith(TEXT("_loop")))
	{
		wave->bLooping = true;
	}
	if (!wave)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Audio] no sound called S_%s"), *text);
	}
	sounds.Add(soundName, wave);   // a missing one is remembered too, so it is only looked for once
	return wave;
}

void UGolfAudioSubsystem::Play(const UObject* worldContext, const TCHAR* soundName, float volume, float pitchSpread)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	UGolfAudioSubsystem* audio = world ? world->GetSubsystem<UGolfAudioSubsystem>() : nullptr;
	if (USoundWave* wave = audio ? audio->FindSound(soundName) : nullptr)
	{
		UGameplayStatics::PlaySound2D(world, wave, volume, 1.0f + FMath::FRandRange(-pitchSpread, pitchSpread));
	}
}

void UGolfAudioSubsystem::PlayAt(const UObject* worldContext, const TCHAR* soundName, const FVector& location, float volume)
{
	const UWorld* world = worldContext ? worldContext->GetWorld() : nullptr;
	UGolfAudioSubsystem* audio = world ? world->GetSubsystem<UGolfAudioSubsystem>() : nullptr;
	if (USoundWave* wave = audio ? audio->FindSound(soundName) : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(world, wave, location, volume, FMath::FRandRange(0.95f, 1.05f), 0.0f, audio->wideAttenuation);
	}
}

void UGolfAudioSubsystem::SetLoop(FName soundName, float volume, float pitch, float deltaTime, float fadeSpeed, const FVector* location)
{
	float& current = loopVolumes.FindOrAdd(soundName, 0.0f);
	current = FMath::FInterpTo(current, volume, deltaTime, fadeSpeed);
	if (volume <= 0.0f && current < 0.004f)
	{
		current = 0.0f;
	}

	TObjectPtr<UAudioComponent>& component = loops.FindOrAdd(soundName);
	if (current <= 0.0f)
	{
		if (component && component->IsPlaying())
		{
			component->Stop();
		}
		return;
	}

	if (!component)
	{
		USoundWave* wave = FindSound(soundName);
		if (!wave)
		{
			return;
		}
		component = location
			? UGameplayStatics::SpawnSoundAtLocation(GetWorld(), wave, *location, FRotator::ZeroRotator, current, pitch, 0.0f, soundName == TEXT("waterfall_loop") ? wideAttenuation : nearAttenuation, nullptr, false)
			: UGameplayStatics::CreateSound2D(GetWorld(), wave, current, pitch, 0.0f, nullptr, false, false);
		if (!component)
		{
			return;   // no audio device
		}
		// Nature carries on behind the menus. Mowers and carts stop with the game.
		component->bIsUISound = !(soundName.ToString().StartsWith(TEXT("mower")) || soundName == TEXT("cart_loop"));
	}
	if (location)
	{
		component->SetWorldLocation(*location);
	}
	component->SetVolumeMultiplier(FMath::Max(current, 0.001f));
	component->SetPitchMultiplier(pitch);
	if (!component->IsPlaying())
	{
		component->Play();
	}
}

void UGolfAudioSubsystem::ApplyPrefs()
{
	UWorld* world = GetWorld();
	const FGolfPrefs& prefs = FGolfPrefs::Get();
	USoundMix* mix = LoadObject<USoundMix>(nullptr, TEXT("/Game/Audio/Mix_Volumes.Mix_Volumes"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	USoundClass* effects = LoadObject<USoundClass>(nullptr, TEXT("/Game/Audio/SC_Effects.SC_Effects"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	USoundClass* nature = LoadObject<USoundClass>(nullptr, TEXT("/Game/Audio/SC_Nature.SC_Nature"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (mix && effects && nature)
	{
		// Squared, because loudness is not linear and half way should sound like half.
		const float fade = hasMix ? 0.05f : 0.0f;
		UGameplayStatics::SetSoundMixClassOverride(world, mix, effects, FMath::Square(prefs.masterVolume * prefs.effectsVolume), 1.0f, fade);
		UGameplayStatics::SetSoundMixClassOverride(world, mix, nature, FMath::Square(prefs.masterVolume * prefs.natureVolume), 1.0f, fade);
		if (USoundClass* music = LoadObject<USoundClass>(nullptr, TEXT("/Game/Audio/SC_Music.SC_Music"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::SetSoundMixClassOverride(world, mix, music, FMath::Square(prefs.masterVolume * prefs.musicVolume), 1.0f, fade);
		}
		if (!hasMix)
		{
			UGameplayStatics::PushSoundMixModifier(world, mix);
			hasMix = true;
		}
	}

	// The template multiplies mouse movement by these (bEnableLegacyInputScales in DefaultInput.ini).
	// The class default is the untouched speed, so this never piles up.
	if (APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0))
	{
PRAGMA_DISABLE_DEPRECATION_WARNINGS
		const APlayerController* original = controller->GetClass()->GetDefaultObject<APlayerController>();
		controller->SetDeprecatedInputYawScale(original->GetDeprecatedInputYawScale() * prefs.mouseSensitivity);
		controller->SetDeprecatedInputPitchScale(original->GetDeprecatedInputPitchScale() * prefs.mouseSensitivity);
PRAGMA_ENABLE_DEPRECATION_WARNINGS
		prefsRevision = prefs.revision;
	}
}

// ---------------------------------------------------------------- Every frame

void UGolfAudioSubsystem::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
	const UWorld* world = GetWorld();
	if (!world)
	{
		return;
	}
	if (prefsRevision != FGolfPrefs::Get().revision)
	{
		ApplyPrefs();
	}

	const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
	TickNature(deltaTime, pawn);
	TickMusic(deltaTime);
	if (world->IsPaused() || isMenuWorld || !pawn)
	{
		return;
	}
	quietTime = FMath::Max(0.0f, quietTime - deltaTime);
	TickMower(deltaTime, pawn);
	TickFootsteps(deltaTime, pawn);
}

// A few songs in turn, never the same one twice running, with a while of birds in between.
void UGolfAudioSubsystem::TickMusic(float deltaTime)
{
	constexpr int32 songCount = 7;
	if (musicPlayer && musicPlayer->IsPlaying())
	{
		return;
	}
	musicPause -= FMath::Min(deltaTime, 0.1f);
	if (musicPause > 0.0f)
	{
		return;
	}
	lastSong = lastSong < 0 ? FMath::RandHelper(songCount) : (lastSong + FMath::RandRange(1, songCount - 1)) % songCount;
	const FString name = FString::Printf(TEXT("S_music_%d"), lastSong + 1);
	USoundBase* song = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), *name, *name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	musicPause = FMath::FRandRange(25.0f, 60.0f);
	if (song)
	{
		musicPlayer = UGameplayStatics::SpawnSound2D(this, song, 1.0f, 1.0f, 0.0f, nullptr, false, true);
		if (musicPlayer)
		{
			musicPlayer->bIsUISound = true;   // keeps playing while a panel pauses the game
		}
	}
}

void UGolfAudioSubsystem::TickNature(float deltaTime, const APawn* pawn)
{
	const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
	const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	const APlayerController* viewer = GetWorld()->GetFirstPlayerController();
	const FVector ear = isMenuWorld && viewer && viewer->PlayerCameraManager ? viewer->PlayerCameraManager->GetCameraLocation() : pawn ? pawn->GetActorLocation() : FVector::ZeroVector;
	const bool isIndoors = pawn && !isMenuWorld && IsIndoors(ear);
	const float day = !dayCycle ? 1.0f : DayFade(dayCycle->GetCurrentTimeMinutes());
	const float outside = isIndoors ? 0.10f : 1.0f;

	if (pawn && !isMenuWorld)
	{
		if (hasPlace && isIndoors != wasIndoors)
		{
			Play(this, TEXT("door"));
		}
		wasIndoors = isIndoors;
		hasPlace = true;
	}

	SetLoop(TEXT("birds_loop"), 0.60f * day * outside, 1.0f, deltaTime);
	SetLoop(TEXT("night_loop"), 0.55f * (1.0f - day) * outside, 1.0f, deltaTime);
	SetLoop(TEXT("wind_loop"), 0.50f * outside, 1.0f, deltaTime);

	const UWeatherSubsystem* weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();
	SetLoop(TEXT("rain_loop"), weather ? 0.75f * weather->GetRain() * (isIndoors ? 0.3f : 1.0f) : 0.0f, 1.0f, deltaTime);

	FVector spot;
	if (streamSpots.Num() > 0)
	{
		const float distance = StopAt(ear, streamSpots, spot);
		streamHeard = streamHeard.IsZero() ? spot : FMath::VInterpTo(streamHeard, spot, deltaTime, 3.0f);
		SetLoop(TEXT("stream_loop"), distance < 4500.0f ? (isMenuWorld ? 0.35f : 0.75f) : 0.0f, 1.0f, deltaTime, 1.5f, &streamHeard);
	}
	if (fallsSpots.Num() > 0)
	{
		const float distance = StopAt(ear, fallsSpots, spot);
		SetLoop(TEXT("waterfall_loop"), distance < 13000.0f ? (isMenuWorld ? 0.45f : 0.95f) : 0.0f, 1.0f, deltaTime, 1.5f, &spot);
	}
	if (fireSpots.Num() > 0)
	{
		StopAt(ear, fireSpots, spot);
		SetLoop(TEXT("fireplace_loop"), isIndoors ? 0.8f : 0.0f, 1.0f, deltaTime, 1.5f, &spot);
	}
}

void UGolfAudioSubsystem::TickMower(float deltaTime, const APawn* pawn)
{
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	const EGolfMachine machine = ride ? ride->GetMachineInUse() : EGolfMachine::None;
	const bool isRiding = ride && ride->IsRiding();
	const int32 tier = UMachineSystem::IsMower(machine) ? static_cast<int32>(machine) : -1;
	const UPawnMovementComponent* movement = pawn->GetMovementComponent();
	const float speed = static_cast<float>(pawn->GetVelocity().Size2D());
	const float pace = FMath::Clamp(speed / 600.0f, 0.0f, 1.7f);
	const bool isOutside = !IsIndoors(pawn->GetActorLocation());
	const bool isButtonDown = isOutside && IsMowButtonDown(pawn);
	const bool isCutting = isButtonDown && speed > 5.0f && movement && movement->IsMovingOnGround();

	if (tier != engineTier)
	{
		if (engineTier >= 1 && engineHold > 0.0f)
		{
			Play(this, TEXT("mower_stop"), 0.6f);   // left it, or walked indoors
		}
		engineTier = tier;
		engineHold = 0.0f;
	}

	// The carts are electric: a hum that follows the speed.
	const bool isCart = UMachineSystem::IsCart(machine);
	const float cartSpeed = isCart ? FMath::Clamp(FMath::Abs(ride->GetSpeed()) / 1400.0f, 0.0f, 1.0f) : 0.0f;
	SetLoop(TEXT("cart_loop"), cartSpeed > 0.01f ? 0.30f + 0.45f * cartSpeed : 0.0f, 0.62f + 0.75f * cartSpeed, deltaTime, 6.0f);

	// The hand mower has no engine: its blades only whir while they roll over grass.
	SetLoop(TEXT("mower_push_loop"), tier == 0 && isCutting ? 0.85f : 0.0f, FMath::Clamp(0.72f + pace * 0.38f, 0.6f, 1.5f), deltaTime, 9.0f);
	if (tier <= 0)
	{
		engineLevel = tier == 0 && isCutting ? 1.0f : 0.0f;
	}
	else
	{
		// Walk-behind: runs while the button is down. Ride-ons: as long as someone sits on them.
		const bool isInUse = isButtonDown || isRiding || (tier >= 2 && isOutside && speed > 30.0f);
		if (isInUse)
		{
			if (engineHold <= 0.0f)
			{
				// A cord for the walk-behind, a key for the ride-ons.
				Play(this, tier >= 2 ? TEXT("mower_start_key") : TEXT("mower_start"), 0.8f);
				engineDelay = 0.95f;
			}
			engineHold = tier >= 2 ? 6.0f : 3.0f;
		}
		else if (engineHold > 0.0f)
		{
			engineHold = isOutside ? engineHold - deltaTime : 0.0f;
			if (engineHold <= 0.0f)
			{
				Play(this, TEXT("mower_stop"), isOutside ? 0.7f : 0.3f);
			}
		}
		engineDelay = FMath::Max(0.0f, engineDelay - deltaTime);
		const bool isRunning = engineHold > 0.0f && engineDelay <= 0.0f;
		engineLevel = !isRunning ? 0.0f : isCutting ? 1.0f : isButtonDown ? 0.75f : 0.45f;
	}
	// Long grass makes the engine work.
	const UMotionFeelSubsystem* feel = GetWorld()->GetSubsystem<UMotionFeelSubsystem>();
	const float strain = feel ? feel->GetLoad() : 0.0f;
	enginePitch = FMath::FInterpTo(enginePitch, tier <= 0 ? 1.0f : 0.80f + 0.16f * engineLevel + 0.08f * pace - 0.07f * strain, deltaTime, 3.0f);
	const bool isBig = tier >= 2;
	SetLoop(TEXT("mower_gas_loop"), tier == 1 ? 0.80f * engineLevel : 0.0f, enginePitch, deltaTime, 7.0f);
	SetLoop(TEXT("mower_big_loop"), isBig ? 0.80f * engineLevel : 0.0f, enginePitch * (tier == 3 ? 0.93f : 1.0f), deltaTime, 7.0f);
}

const TCHAR* UGolfAudioSubsystem::GetGroundName(const APawn* pawn, bool isIndoors) const
{
	if (isIndoors)
	{
		return TEXT("tile");
	}
	FHitResult hit;
	FCollisionQueryParams params(SCENE_QUERY_STAT(GolfFootstep), true, pawn);
	params.bReturnPhysicalMaterial = true;
	const FVector start = pawn->GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(hit, start, start - FVector(0.0f, 0.0f, 260.0f), ECC_Visibility, params))
	{
		const UPhysicalMaterial* surface = hit.PhysMaterial.Get();
		const FString surfaceName = surface ? surface->GetName() : FString();
		const AActor* ground = hit.GetActor();
		if (surfaceName.Contains(TEXT("Wood")) || (ground && ground->ActorHasTag(TEXT("GolferGround"))))
		{
			return TEXT("wood");
		}
		if (surfaceName.Contains(TEXT("Path")) || (ground && !ground->GetClass()->GetName().Contains(TEXT("Landscape"))))
		{
			return TEXT("path");
		}
	}
	return TEXT("grass");
}

void UGolfAudioSubsystem::TickFootsteps(float deltaTime, const APawn* pawn)
{
	const UPawnMovementComponent* movement = pawn->GetMovementComponent();
	const bool isOnGround = movement && movement->IsMovingOnGround();
	const bool isIndoors = IsIndoors(pawn->GetActorLocation());
	const float speed = static_cast<float>(pawn->GetVelocity().Size2D());
	const bool hasLanded = isOnGround && !wasOnGround;
	wasOnGround = isOnGround;
	stepPause = FMath::Max(0.0f, stepPause - deltaTime);
	const URideSubsystem* ride = GetWorld()->GetSubsystem<URideSubsystem>();
	if (!isOnGround || (ride && !isIndoors && (ride->IsRiding() || (!ride->HasBarn() && engineTier >= 2))))
	{
		return;   // in the air, or sitting on the mower
	}

	stepDistance = speed > 20.0f ? stepDistance + speed * deltaTime : FMath::Min(stepDistance, 120.0f);
	const float stride = FMath::Clamp(speed * 0.36f, 130.0f, 260.0f);
	stepPhase = FMath::Clamp(stepDistance / stride, 0.0f, 1.0f);
	if ((stepDistance >= stride && stepPause <= 0.0f) || hasLanded)
	{
		stepDistance = 0.0f;
		stepPause = 0.22f;
		int32 step = FMath::RandHelper(4);
		step = step == lastStep ? (step + 1) % 4 : step;
		lastStep = step;
		const FString name = FString::Printf(TEXT("step_%s_%d"), GetGroundName(pawn, isIndoors), step + 1);
		Play(this, *name, hasLanded ? 0.65f : 0.38f, 0.06f);
	}
}

// ---------------------------------------------------------------- Events

int32 UGolfAudioSubsystem::CountDoneGoals() const
{
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UGoalSystem* goalSystem = gameInstance ? gameInstance->GetSubsystem<UGoalSystem>() : nullptr;
	int32 count = 0;
	if (goalSystem)
	{
		for (const FDailyGoal& goal : goalSystem->GetGoals())
		{
			count += goal.isComplete ? 1 : 0;
		}
	}
	return count;
}

void UGolfAudioSubsystem::HandlePhaseChanged(EDayPhase newPhase)
{
	Play(this, newPhase == EDayPhase::OpenHours ? TEXT("banner_open") : newPhase == EDayPhase::MorningPrep ? TEXT("new_day") : TEXT("banner_close"), 0.8f);
}

void UGolfAudioSubsystem::HandleCashChanged(int32 newCash)
{
	const int32 change = newCash - lastCash;
	lastCash = newCash;
	if (change != 0 && quietTime <= 0.0f)
	{
		Play(this, change > 0 ? TEXT("cash_gain") : TEXT("cash_spend"), 0.7f, 0.03f);
	}
}

void UGolfAudioSubsystem::HandleHoleUnlocked(int32 holeNumber)
{
	if (quietTime <= 0.0f)
	{
		Play(this, TEXT("unlock"), 0.8f);
	}
}

void UGolfAudioSubsystem::HandleTierChanged(int32 newTier)
{
	// This also fires when the player takes a mower or leaves it. Only a better one is news.
	const bool isBetter = newTier > lastTier;
	lastTier = newTier;
	if (isBetter && quietTime <= 0.0f)
	{
		Play(this, TEXT("unlock"), 0.8f);
	}
}

void UGolfAudioSubsystem::HandleRoomBuilt(FName roomID)
{
	Play(this, TEXT("unlock"), 0.8f);
}

void UGolfAudioSubsystem::HandleItemPlaced(FPlacedItem placedItem)
{
	Play(this, TEXT("place_furniture"), 0.8f, 0.05f);
}

void UGolfAudioSubsystem::HandleWeedPulled(int32 holeNumber)
{
	Play(this, TEXT("pull_weed"), 0.8f, 0.08f);
}

void UGolfAudioSubsystem::HandleGoalsChanged()
{
	const int32 done = CountDoneGoals();
	if (done > lastDoneGoals && quietTime <= 0.0f)
	{
		Play(this, TEXT("goal_done"), 0.8f);
	}
	lastDoneGoals = done;
}

void UGolfAudioSubsystem::HandleGameLoaded()
{
	const UWorld* world = GetWorld();
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	lastCash = course ? course->GetPlayerCash() : 0;
	lastTier = course ? course->GetOwnedEquipmentTier() : 0;
	lastDoneGoals = CountDoneGoals();
	quietTime = 1.0f;
}

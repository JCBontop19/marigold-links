// GolfPrefs.h
// What the player picked on the settings screen. Lives in GameUserSettings.ini, not in save slots,
// so it is the same in every save and on the main menu.

#pragma once

#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

struct FGolfPrefs
{
	int32 hudStyle = 0;               // 0 Background, 1 Transparent, 2 Bordered
	float masterVolume = 0.8f;
	float effectsVolume = 1.0f;
	float natureVolume = 0.8f;
	float musicVolume = 0.6f;
	bool showBallFlight = true;       // golf balls fly where the golfers hit them
	float mouseSensitivity = 1.0f;    // 1 = the speed the game shipped with
	bool useMeters = false;           // distances on signs and maps: yards, or meters when this is on
	bool cameraMotion = true;         // the view moves a little with steps, turns and bumps
	int32 playerView = 0;             // your own character: 0 during jobs, 1 always, 2 never
	FSimpleMulticastDelegate onUnitsChanged;
	int32 revision = 0;               // goes up on every change, so others can notice

	static FGolfPrefs& Get()
	{
		static FGolfPrefs prefs;
		static bool isLoaded = false;
		if (!isLoaded && GConfig)
		{
			isLoaded = true;
			const TCHAR* section = Section();
			GConfig->GetInt(section, TEXT("HudStyle"), prefs.hudStyle, GGameUserSettingsIni);
			GConfig->GetFloat(section, TEXT("MasterVolume"), prefs.masterVolume, GGameUserSettingsIni);
			GConfig->GetFloat(section, TEXT("EffectsVolume"), prefs.effectsVolume, GGameUserSettingsIni);
			GConfig->GetFloat(section, TEXT("NatureVolume"), prefs.natureVolume, GGameUserSettingsIni);
			GConfig->GetFloat(section, TEXT("MusicVolume"), prefs.musicVolume, GGameUserSettingsIni);
			GConfig->GetBool(section, TEXT("BallFlight"), prefs.showBallFlight, GGameUserSettingsIni);
			GConfig->GetFloat(section, TEXT("MouseSensitivity"), prefs.mouseSensitivity, GGameUserSettingsIni);
			GConfig->GetBool(section, TEXT("Meters"), prefs.useMeters, GGameUserSettingsIni);
			GConfig->GetBool(section, TEXT("CameraMotion"), prefs.cameraMotion, GGameUserSettingsIni);
			GConfig->GetInt(section, TEXT("PlayerView"), prefs.playerView, GGameUserSettingsIni);
			prefs.Tidy();
		}
		return prefs;
	}

	void Changed()
	{
		Tidy();
		++revision;
	}

	void Save() const
	{
		if (GConfig)
		{
			const TCHAR* section = Section();
			GConfig->SetInt(section, TEXT("HudStyle"), hudStyle, GGameUserSettingsIni);
			GConfig->SetFloat(section, TEXT("MasterVolume"), masterVolume, GGameUserSettingsIni);
			GConfig->SetFloat(section, TEXT("EffectsVolume"), effectsVolume, GGameUserSettingsIni);
			GConfig->SetFloat(section, TEXT("NatureVolume"), natureVolume, GGameUserSettingsIni);
			GConfig->SetFloat(section, TEXT("MusicVolume"), musicVolume, GGameUserSettingsIni);
			GConfig->SetBool(section, TEXT("BallFlight"), showBallFlight, GGameUserSettingsIni);
			GConfig->SetFloat(section, TEXT("MouseSensitivity"), mouseSensitivity, GGameUserSettingsIni);
			GConfig->SetBool(section, TEXT("Meters"), useMeters, GGameUserSettingsIni);
			GConfig->SetBool(section, TEXT("CameraMotion"), cameraMotion, GGameUserSettingsIni);
			GConfig->SetInt(section, TEXT("PlayerView"), playerView, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
	}

private:
	static const TCHAR* Section() { return TEXT("GolfGame.Prefs"); }

	void Tidy()
	{
		hudStyle = FMath::Clamp(hudStyle, 0, 2);
		playerView = FMath::Clamp(playerView, 0, 2);
		masterVolume = FMath::Clamp(masterVolume, 0.0f, 1.0f);
		effectsVolume = FMath::Clamp(effectsVolume, 0.0f, 1.0f);
		natureVolume = FMath::Clamp(natureVolume, 0.0f, 1.0f);
		musicVolume = FMath::Clamp(musicVolume, 0.0f, 1.0f);
		mouseSensitivity = FMath::Clamp(mouseSensitivity, 0.2f, 3.0f);
	}
};

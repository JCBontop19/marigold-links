// GolfSettingsPanel.cpp

#include "UI/GolfSettingsPanel.h"
#include "UI/GolfPrefs.h"
#include "UI/ControlsPanel.h"
#include "GameFramework/GameUserSettings.h"
#include "UI/GolfUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

namespace
{
	const TCHAR* const styleNames[] = { TEXT("Background"), TEXT("Transparent"), TEXT("Bordered") };
}

TSharedRef<SWidget> UGolfSettingsPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = canvas;

		UBorder* dim = WidgetTree->ConstructWidget<UBorder>();
		dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.6f));
		UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
		dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		dimSlot->SetOffsets(FMargin(0.0f));

		UBorder* card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		card->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		card->SetPadding(FMargin(84.0f, 62.0f, 84.0f, 80.0f));
		UCanvasPanelSlot* cardSlot = canvas->AddChildToCanvas(card);
		cardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		cardSlot->SetAlignment(FVector2D(0.5, 0.5));
		cardSlot->SetAutoSize(true);

		USizeBox* width = WidgetTree->ConstructWidget<USizeBox>();
		width->SetWidthOverride(900.0f);
		card->AddChild(width);
		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		width->AddChild(column);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Settings", "Title", "Settings"), 40, true, GolfUI::Terracotta()))->SetHorizontalAlignment(HAlign_Center);

		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Settings", "Hud", "On-screen info"), 23, true))
			->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 6.0f));
		UHorizontalBox* choices = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(choices);
		for (int32 style = 0; style < 3; ++style)
		{
			UHorizontalBoxSlot* choiceSlot = choices->AddChildToHorizontalBox(MakeStyleChoice(style));
			choiceSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			choiceSlot->SetPadding(FMargin(style == 0 ? 0.0f : 7.0f, 0.0f, style == 2 ? 0.0f : 7.0f, 0.0f));
		}

		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Settings", "Sound", "Sound and mouse"), 23, true))
			->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 2.0f));
		column->AddChildToVerticalBox(MakeSliderRow(NSLOCTEXT("Settings", "Volume", "Volume"), 0));
		column->AddChildToVerticalBox(MakeSliderRow(NSLOCTEXT("Settings", "Effects", "Mower, menus and effects"), 1));
		column->AddChildToVerticalBox(MakeSliderRow(NSLOCTEXT("Settings", "Nature", "Birds, wind and water"), 2));
		column->AddChildToVerticalBox(MakeSliderRow(NSLOCTEXT("Settings", "Mouse", "Mouse speed"), 3));
		column->AddChildToVerticalBox(MakeSliderRow(NSLOCTEXT("Settings", "Music", "Music"), 4));
		UButton* ball = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		ball->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleBallFlight);
		ballLabel = Cast<UTextBlock>(ball->GetChildAt(0));
		UHorizontalBox* switches = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(switches)->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
		UButton* quality = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		quality->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleQuality);
		qualityLabel = Cast<UTextBlock>(quality->GetChildAt(0));
		UButton* window = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		window->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleWindow);
		windowLabel = Cast<UTextBlock>(window->GetChildAt(0));
		UButton* units = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		units->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleUnits);
		unitsLabel = Cast<UTextBlock>(units->GetChildAt(0));
		UButton* motionSwitch = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		motionSwitch->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleCameraMotion);
		motionLabel = Cast<UTextBlock>(motionSwitch->GetChildAt(0));
		UButton* viewSwitch = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 16);
		viewSwitch->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandlePlayerView);
		viewLabel = Cast<UTextBlock>(viewSwitch->GetChildAt(0));
		UHorizontalBox* moreSwitches = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(moreSwitches)->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		UButton* controls = GolfUI::Button(WidgetTree, NSLOCTEXT("Settings", "Controls", "Controls"), TEXT("Cream"), 16);
		controls->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleControls);
		for (UButton* each : { quality, window, controls, ball, units, motionSwitch, viewSwitch })
		{
			UHorizontalBoxSlot* eachSlot = (each == quality || each == window || each == controls ? switches : moreSwitches)->AddChildToHorizontalBox(each);
			eachSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			eachSlot->SetPadding(FMargin(4.0f, 0.0f));
		}

		UButton* done = GolfUI::Button(WidgetTree, NSLOCTEXT("Settings", "Done", "Done"), TEXT("Orange"), 20);
		done->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleDone);
		UVerticalBoxSlot* doneSlot = column->AddChildToVerticalBox(done);
		doneSlot->SetHorizontalAlignment(HAlign_Center);
		doneSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		Refresh();
	}
	return Super::RebuildWidget();
}

// A patch of grass with a piece of the HUD on it, drawn the way that style looks, and its button.
UWidget* UGolfSettingsPanel::MakeStyleChoice(int32 style)
{
	UVerticalBox* choice = WidgetTree->ConstructWidget<UVerticalBox>();
	USizeBox* size = WidgetTree->ConstructWidget<USizeBox>();
	size->SetHeightOverride(112.0f);
	choice->AddChildToVerticalBox(size);
	UBorder* grass = WidgetTree->ConstructWidget<UBorder>();
	grass->SetBrush(GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f)));
	grass->SetBrushColor(GolfUI::Hex(TEXT("7FA84A")));
	grass->SetHorizontalAlignment(HAlign_Center);
	grass->SetVerticalAlignment(VAlign_Center);
	size->AddChild(grass);

	UBorder* plate = WidgetTree->ConstructWidget<UBorder>();
	plate->SetBrush(GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f)));
	plate->SetBrushColor(style == 0 ? GolfUI::Hex(TEXT("2F5220")) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	plate->SetPadding(FMargin(22.0f, 9.0f));
	grass->AddChild(plate);
	UVerticalBox* lines = WidgetTree->ConstructWidget<UVerticalBox>();
	plate->AddChild(lines);
	UTextBlock* cash = GolfUI::Text(WidgetTree, FText::FromString(TEXT("$1,250")), 25, GolfUI::EFace::Number, GolfUI::Gold());
	UTextBlock* day = GolfUI::Text(WidgetTree, FText::FromString(TEXT("Day 4, 10:20 AM")), 14, GolfUI::EFace::Number, GolfUI::Cream());
	for (UTextBlock* line : { cash, day })
	{
		if (style == 2)
		{
			GolfUI::Outline(line, GolfUI::hudOutline);
		}
		lines->AddChildToVerticalBox(line)->SetHorizontalAlignment(HAlign_Center);
	}

	UButton* button = GolfUI::Button(WidgetTree, FText::FromString(styleNames[style]), TEXT("Cream"), 17);
	switch (style)
	{
	case 0: button->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleBackground); break;
	case 1: button->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleTransparent); break;
	default: button->OnClicked.AddDynamic(this, &UGolfSettingsPanel::HandleBordered); break;
	}
	styleButtons.Add(button);
	styleLabels.Add(Cast<UTextBlock>(button->GetChildAt(0)));
	choice->AddChildToVerticalBox(button)->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	return choice;
}

UWidget* UGolfSettingsPanel::MakeSliderRow(const FText& label, int32 index)
{
	const FGolfPrefs& prefs = FGolfPrefs::Get();
	UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
	USizeBox* labelSize = WidgetTree->ConstructWidget<USizeBox>();
	labelSize->SetWidthOverride(290.0f);
	labelSize->SetHeightOverride(40.0f);
	labelSize->AddChild(GolfUI::Text(WidgetTree, label, 17));
	row->AddChildToHorizontalBox(labelSize)->SetVerticalAlignment(VAlign_Center);

	USlider* slider = WidgetTree->ConstructWidget<USlider>();
	FSliderStyle style;
	FSlateBrush bar = GolfUI::Box(TEXT("UI_Round"), FVector2D(14.0, 14.0), FMargin(0.4f));
	bar.TintColor = FSlateColor(GolfUI::Hex(TEXT("D9C08A")));
	FSlateBrush thumb = GolfUI::Picture(TEXT("UI_Round"), 30.0f);
	thumb.TintColor = FSlateColor(GolfUI::Hex(TEXT("E08A1E")));
	FSlateBrush thumbHover = thumb;
	thumbHover.TintColor = FSlateColor(GolfUI::Hex(TEXT("F5A63C")));
	style.SetNormalBarImage(bar).SetHoveredBarImage(bar).SetDisabledBarImage(bar);
	style.SetNormalThumbImage(thumb).SetHoveredThumbImage(thumbHover).SetDisabledThumbImage(thumb);
	style.SetBarThickness(12.0f);
	slider->SetWidgetStyle(style);
	slider->SetMinValue(index == 3 ? 0.2f : 0.0f);
	slider->SetMaxValue(index == 3 ? 2.0f : 1.0f);
	const float values[] = { prefs.masterVolume, prefs.effectsVolume, prefs.natureVolume, prefs.mouseSensitivity, prefs.musicVolume };
	slider->SetValue(values[index]);
	slider->OnValueChanged.AddDynamic(this, &UGolfSettingsPanel::HandleSlider);
	sliders.Add(slider);
	UHorizontalBoxSlot* sliderSlot = row->AddChildToHorizontalBox(slider);
	sliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	sliderSlot->SetVerticalAlignment(VAlign_Center);

	USizeBox* valueSize = WidgetTree->ConstructWidget<USizeBox>();
	valueSize->SetWidthOverride(82.0f);
	UTextBlock* value = GolfUI::Text(WidgetTree, FText::GetEmpty(), 17, GolfUI::EFace::Number, GolfUI::SoftInk());
	value->SetJustification(ETextJustify::Right);
	valueSize->AddChild(value);
	sliderValues.Add(value);
	row->AddChildToHorizontalBox(valueSize)->SetVerticalAlignment(VAlign_Center);
	return row;
}

void UGolfSettingsPanel::Refresh()
{
	const FGolfPrefs& prefs = FGolfPrefs::Get();
	for (int32 i = 0; i < styleButtons.Num(); ++i)
	{
		const bool isPicked = i == prefs.hudStyle;
		styleButtons[i]->SetStyle(GolfUI::ButtonStyle(isPicked ? TEXT("Green") : TEXT("Cream")));
		if (styleLabels.IsValidIndex(i) && styleLabels[i])
		{
			styleLabels[i]->SetColorAndOpacity(FSlateColor(isPicked ? FLinearColor::White : GolfUI::Ink()));
		}
	}
	if (ballLabel)
	{
		ballLabel->SetText(prefs.showBallFlight ? NSLOCTEXT("Settings", "BallOn", "Ball flight: on") : NSLOCTEXT("Settings", "BallOff", "Ball flight: off"));
	}
	if (unitsLabel)
	{
		unitsLabel->SetText(prefs.useMeters ? NSLOCTEXT("Settings", "Meters", "Distances: meters") : NSLOCTEXT("Settings", "Yards", "Distances: yards"));
	}
	if (motionLabel)
	{
		motionLabel->SetText(prefs.cameraMotion ? NSLOCTEXT("Settings", "MotionOn", "Camera sway: on") : NSLOCTEXT("Settings", "MotionOff", "Camera sway: off"));
	}
	if (viewLabel)
	{
		viewLabel->SetText(prefs.playerView == 0 ? NSLOCTEXT("Settings", "ViewJobs", "See yourself: at work") : prefs.playerView == 1 ? NSLOCTEXT("Settings", "ViewAlways", "See yourself: always") : NSLOCTEXT("Settings", "ViewNever", "See yourself: never"));
	}
	if (const UGameUserSettings* video = qualityLabel && windowLabel ? UGameUserSettings::GetGameUserSettings() : nullptr)
	{
		static const TCHAR* levels[] = { TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("very high") };
		const int32 level = video->GetOverallScalabilityLevel();
		qualityLabel->SetText(FText::FromString(FString::Printf(TEXT("Graphics: %s"), level >= 0 && level < 4 ? levels[level] : TEXT("custom"))));
		windowLabel->SetText(video->GetFullscreenMode() == EWindowMode::Windowed ? NSLOCTEXT("Settings", "Windowed", "Screen: window") : NSLOCTEXT("Settings", "Full", "Screen: full"));
	}
	for (int32 i = 0; i < sliders.Num() && i < sliderValues.Num(); ++i)
	{
		sliderValues[i]->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(sliders[i]->GetValue() * 100.0f))));
	}
}

void UGolfSettingsPanel::HandleQuality()
{
	if (UGameUserSettings* video = UGameUserSettings::GetGameUserSettings())
	{
		video->SetOverallScalabilityLevel((FMath::Clamp(video->GetOverallScalabilityLevel(), -1, 3) + 1) % 4);
		video->ApplyNonResolutionSettings();
		video->SaveSettings();
	}
	Refresh();
}

void UGolfSettingsPanel::HandleWindow()
{
	if (UGameUserSettings* video = UGameUserSettings::GetGameUserSettings())
	{
		video->SetFullscreenMode(video->GetFullscreenMode() == EWindowMode::Windowed ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		video->ApplyResolutionSettings(false);
		video->SaveSettings();
	}
	Refresh();
}

void UGolfSettingsPanel::HandleBallFlight()
{
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.showBallFlight = !prefs.showBallFlight;
	prefs.Changed();
	Refresh();
}

void UGolfSettingsPanel::HandleUnits()
{
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.useMeters = !prefs.useMeters;
	prefs.Changed();
	prefs.onUnitsChanged.Broadcast();
	Refresh();
}

void UGolfSettingsPanel::HandleCameraMotion()
{
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.cameraMotion = !prefs.cameraMotion;
	prefs.Changed();
	Refresh();
}

void UGolfSettingsPanel::HandlePlayerView()
{
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.playerView = (prefs.playerView + 1) % 3;
	prefs.Changed();
	Refresh();
}

void UGolfSettingsPanel::PickHudStyle(int32 style)
{
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.hudStyle = style;
	prefs.Changed();
	Refresh();
}

void UGolfSettingsPanel::HandleBackground() { PickHudStyle(0); }
void UGolfSettingsPanel::HandleTransparent() { PickHudStyle(1); }
void UGolfSettingsPanel::HandleBordered() { PickHudStyle(2); }

void UGolfSettingsPanel::HandleSlider(float newValue)
{
	if (sliders.Num() < 5)
	{
		return;
	}
	FGolfPrefs& prefs = FGolfPrefs::Get();
	prefs.masterVolume = sliders[0]->GetValue();
	prefs.effectsVolume = sliders[1]->GetValue();
	prefs.natureVolume = sliders[2]->GetValue();
	prefs.mouseSensitivity = sliders[3]->GetValue();
	prefs.musicVolume = sliders[4]->GetValue();
	prefs.Changed();
	Refresh();
}

void UGolfSettingsPanel::HandleControls()
{
	UControlsPanel::Open(GetWorld());
}

void UGolfSettingsPanel::HandleDone()
{
	FGolfPrefs::Get().Save();
	RemoveFromParent();
}

// ---------------------------------------------------------------- Button

UGolfSettingsButton::UGolfSettingsButton()
{
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		OnClicked.AddDynamic(this, &UGolfSettingsButton::HandleClicked);
	}
}

void UGolfSettingsButton::HandleClicked()
{
	if (UWorld* world = GetWorld())
	{
		if (UGolfSettingsPanel* panel = CreateWidget<UGolfSettingsPanel>(world, UGolfSettingsPanel::StaticClass()))
		{
			panel->AddToViewport(50);
		}
	}
}

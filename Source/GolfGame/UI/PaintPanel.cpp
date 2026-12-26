// PaintPanel.cpp

#include "UI/PaintPanel.h"
#include "UI/GolfUIStyle.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 targetCount = UMachineSystem::machineCount + UMachineSystem::buildingCount;

	bool IsBuilding(int32 target) { return target >= UMachineSystem::machineCount; }
	EGolfBuilding ToBuilding(int32 target) { return static_cast<EGolfBuilding>(target - UMachineSystem::machineCount); }

	const TCHAR* rowIcons[targetCount] =
	{
		TEXT("Ico_Mower0"), TEXT("Ico_Mower1"), TEXT("Ico_Mower2"), TEXT("Ico_Mower3"), TEXT("Ico_GolfCart"), TEXT("Ico_WorkCart"), TEXT("Ico_SnackCart"), TEXT("Ico_RangeCart"),
		TEXT("Ico_Barn"), TEXT("Ico_Clubhouse")
	};
}

// ---------------------------------------------------------------- Pot

void UPaintPot::Setup(UPaintPanel* inPanel, int32 inTarget, int32 inPaint, bool inIsPicked)
{
	panel = inPanel;
	target = inTarget;
	paint = inPaint;
	isPicked = inIsPicked;
}

TSharedRef<SWidget> UPaintPot::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* size = WidgetTree->ConstructWidget<USizeBox>();
		size->SetWidthOverride(58.0f);
		size->SetHeightOverride(58.0f);
		WidgetTree->RootWidget = size;

		// A thin ring round every pot, so the cream one shows too. A dark one marks the color it has now.
		UBorder* ring = WidgetTree->ConstructWidget<UBorder>();
		ring->SetBrush(GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f)));
		ring->SetBrushColor(isPicked ? GolfUI::Ink() : GolfUI::Hex(TEXT("C9AD74")));
		ring->SetPadding(FMargin(isPicked ? 7.0f : 2.0f));
		size->AddChild(ring);

		const FLinearColor color = IsBuilding(target) ? UMachineSystem::GetBuildingColor(ToBuilding(target), paint)
			: UMachineSystem::GetPaintColor(static_cast<EGolfMachine>(target), paint);
		const auto face = [&color](float light)
		{
			FSlateBrush brush = GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f));
			brush.TintColor = FSlateColor(FLinearColor(color.R * light, color.G * light, color.B * light, 1.0f));
			return brush;
		};
		FButtonStyle style;
		style.SetNormal(face(1.0f));
		style.SetHovered(face(1.25f));
		style.SetPressed(face(0.8f));
		style.SetNormalPadding(FMargin(0.0f));
		style.SetPressedPadding(FMargin(0.0f));
		style.SetHoveredSound(GolfUI::Sound(TEXT("ui_hover")));
		UButton* button = WidgetTree->ConstructWidget<UButton>();
		button->SetStyle(style);
		button->SetToolTipText(UMachineSystem::GetPaintName(paint));
		button->OnClicked.AddDynamic(this, &UPaintPot::HandleClicked);
		ring->AddChild(button);
	}
	return Super::RebuildWidget();
}

void UPaintPot::HandleClicked()
{
	if (panel)
	{
		panel->Pick(target, paint);
	}
}

TSharedRef<SWidget> UPaintPatternButton::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* size = WidgetTree->ConstructWidget<USizeBox>();
		size->SetWidthOverride(130.0f);
		WidgetTree->RootWidget = size;
		UButton* button = GolfUI::Button(WidgetTree, UMachineSystem::GetPatternName(pattern), TEXT("Cream"), 15);
		button->SetToolTipText(NSLOCTEXT("Paint", "Pattern", "Change the pattern"));
		button->OnClicked.AddDynamic(this, &UPaintPatternButton::HandleClicked);
		size->AddChild(button);
	}
	return Super::RebuildWidget();
}

void UPaintPatternButton::HandleClicked()
{
	if (panel)
	{
		panel->NextPattern(target);
	}
}

// ---------------------------------------------------------------- Bench

TSharedRef<SWidget> UPaintPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = canvas;

		UBorder* dim = WidgetTree->ConstructWidget<UBorder>();
		dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.35f));
		UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
		dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		dimSlot->SetOffsets(FMargin(0.0f));

		UBorder* frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		frame->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		frame->SetPadding(FMargin(76.0f, 58.0f, 76.0f, 74.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetAutoSize(true);

		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		frame->AddChild(column);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Paint", "Title", "Paint bench"), 38, GolfUI::EFace::Place, GolfUI::Terracotta()))->SetHorizontalAlignment(HAlign_Center);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Paint", "About", "Pick a color for your machines and buildings. It's free, and the first pot puts the original back."), 15, false, GolfUI::SoftInk()))
			->SetHorizontalAlignment(HAlign_Center);
		rows = WidgetTree->ConstructWidget<UVerticalBox>();
		column->AddChildToVerticalBox(rows)->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 14.0f));
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Paint", "Close", "Done"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UPaintPanel::HandleClose);
		column->AddChildToVerticalBox(close)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UPaintPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UPaintPanel::Refresh()
{
	const UGameInstance* gameInstance = GetGameInstance();
	const UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	if (!rows || !machines)
	{
		return;
	}
	rows->ClearChildren();
	for (int32 i = 0; i < targetCount; ++i)
	{
		const EGolfMachine machine = static_cast<EGolfMachine>(i);
		const int32 current = IsBuilding(i) ? machines->GetBuildingPaint(ToBuilding(i)) : machines->GetState(machine).paint;
		if (!IsBuilding(i) && !machines->IsOwned(machine))
		{
			continue;
		}
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		rows->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
		row->AddChildToHorizontalBox(GolfUI::Image(WidgetTree, rowIcons[i], 56.0f))->SetVerticalAlignment(VAlign_Center);
		USizeBox* nameBox = WidgetTree->ConstructWidget<USizeBox>();
		nameBox->SetWidthOverride(268.0f);
		FString label = (IsBuilding(i) ? UMachineSystem::GetBuildingName(ToBuilding(i)) : UMachineSystem::GetName(machine)).ToString();
		label[0] = FChar::ToUpper(label[0]);
		nameBox->AddChild(GolfUI::Text(WidgetTree, FText::FromString(label), 19, true));
		UHorizontalBoxSlot* nameSlot = row->AddChildToHorizontalBox(nameBox);
		nameSlot->SetVerticalAlignment(VAlign_Center);
		nameSlot->SetPadding(FMargin(12.0f, 0.0f, 8.0f, 0.0f));
		for (int32 paint = 0; paint < UMachineSystem::paintCount; ++paint)
		{
			UPaintPot* pot = CreateWidget<UPaintPot>(this, UPaintPot::StaticClass());
			pot->Setup(this, i, paint, current == paint);
			row->AddChildToHorizontalBox(pot)->SetPadding(FMargin(1.0f, 0.0f));
		}
		if (!IsBuilding(i) && machines->GetBarnLevel() >= 3)
		{
			UPaintPatternButton* pattern = CreateWidget<UPaintPatternButton>(this, UPaintPatternButton::StaticClass());
			pattern->Setup(this, i, machines->GetState(machine).pattern);
			UHorizontalBoxSlot* patternSlot = row->AddChildToHorizontalBox(pattern);
			patternSlot->SetPadding(FMargin(10.0f, 0.0f, 0.0f, 0.0f));
			patternSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
}

void UPaintPanel::Pick(int32 target, int32 paint)
{
	const UGameInstance* gameInstance = GetGameInstance();
	UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr;
	if (!machines)
	{
		return;
	}
	const EGolfMachine machine = static_cast<EGolfMachine>(target);
	const int32 current = IsBuilding(target) ? machines->GetBuildingPaint(ToBuilding(target)) : machines->GetState(machine).paint;
	if (current == paint)
	{
		return;
	}
	if (IsBuilding(target))
	{
		machines->SetBuildingPaint(ToBuilding(target), paint);
	}
	else
	{
		machines->SetPaint(machine, paint);
	}
	UGolfAudioSubsystem::Play(this, TEXT("paint_spray"), 0.7f, 0.05f);
	Refresh();
}

void UPaintPanel::NextPattern(int32 target)
{
	const UGameInstance* gameInstance = GetGameInstance();
	if (UMachineSystem* machines = gameInstance ? gameInstance->GetSubsystem<UMachineSystem>() : nullptr)
	{
		const EGolfMachine machine = static_cast<EGolfMachine>(target);
		machines->SetPattern(machine, (machines->GetState(machine).pattern + 1) % UMachineSystem::patternCount);
		UGolfAudioSubsystem::Play(this, TEXT("paint_spray"), 0.7f, 0.05f);
		Refresh();
	}
}

void UPaintPanel::HandleClose()
{
	ClosePanel();
}

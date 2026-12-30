// ControlsPanel.cpp

#include "UI/ControlsPanel.h"
#include "UI/GolfControls.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

// ---------------------------------------------------------------- One control

TSharedRef<SWidget> UControlRow::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		const FGolfControl& info = UGolfControls::GetAll()[control];
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = row;
		UHorizontalBoxSlot* nameSlot = row->AddChildToHorizontalBox(GolfUI::Text(WidgetTree, FText::FromString(info.name), 16));
		nameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		nameSlot->SetVerticalAlignment(VAlign_Center);

		USizeBox* keySize = WidgetTree->ConstructWidget<USizeBox>();
		keySize->SetWidthOverride(168.0f);
		keySize->SetHeightOverride(50.0f);
		UButton* key = GolfUI::Button(WidgetTree, FText::GetEmpty(), TEXT("Cream"), 15);
		key->SetIsEnabled(info.canChange);
		key->OnClicked.AddDynamic(this, &UControlRow::HandleClicked);
		keyLabel = Cast<UTextBlock>(key->GetChildAt(0));
		keySize->AddChild(key);
		row->AddChildToHorizontalBox(keySize)->SetVerticalAlignment(VAlign_Center);
	}
	return Super::RebuildWidget();
}

void UControlRow::Refresh(bool isPicking)
{
	const UGolfControls* controls = UGolfControls::Get(this);
	if (!keyLabel || !controls)
	{
		return;
	}
	const FKey game = UGolfControls::GetAll()[control].game;
	FString name = isPicking ? FString(TEXT("Press a key")) : game == EKeys::LeftMouseButton ? FString(TEXT("Left click"))
		: game == EKeys::MouseScrollUp ? FString(TEXT("Scroll up")) : game == EKeys::MouseScrollDown ? FString(TEXT("Scroll down")) : controls->GetKeyName(game);
	if (controls->IsUsingPad() && !isPicking)
	{
		name = controls->GetKeyName(game);   // what it is on the controller in their hands
		const bool isWalking = game == EKeys::W || game == EKeys::A || game == EKeys::S || game == EKeys::D;
		const bool isArrow = name == TEXT("Up") || name == TEXT("Down") || name == TEXT("Left") || name == TEXT("Right");
		name = isWalking ? FString(TEXT("Left stick")) : isArrow ? TEXT("D-pad ") + name.ToLower() : name;
	}
	keyLabel->SetText(FText::FromString(name));
	keyLabel->SetColorAndOpacity(FSlateColor(isPicking ? GolfUI::Terracotta() : GolfUI::Ink()));
}

void UControlRow::HandleClicked()
{
	if (panel)
	{
		panel->Pick(control);
	}
}

// ---------------------------------------------------------------- The screen

void UControlsPanel::Open(UWorld* world)
{
	if (UControlsPanel* panel = world ? CreateWidget<UControlsPanel>(world, UControlsPanel::StaticClass()) : nullptr)
	{
		panel->AddToViewport(60);
	}
}

TSharedRef<SWidget> UControlsPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(1240.0, 860.0), NSLOCTEXT("Controls", "Title", "Controls"));
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Controls", "About", "Press one to pick another key. Two that want the same key trade places"), 16, false, GolfUI::SoftInk()))->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* halves = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(halves)->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
		const int32 count = UGolfControls::GetAll().Num();
		for (int32 half = 0; half < 2; ++half)
		{
			UVerticalBox* list = WidgetTree->ConstructWidget<UVerticalBox>();
			UHorizontalBoxSlot* listSlot = halves->AddChildToHorizontalBox(list);
			listSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			listSlot->SetPadding(FMargin(half == 0 ? 0.0f : 26.0f, 0.0f, half == 0 ? 26.0f : 0.0f, 0.0f));
			for (int32 i = half * (count + 1) / 2; i < (half == 0 ? (count + 1) / 2 : count); ++i)
			{
				UControlRow* row = CreateWidget<UControlRow>(this, UControlRow::StaticClass());
				row->Setup(this, i);
				rows.Add(row);
				list->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 1.0f));
			}
		}
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Controls", "Pad", "On a controller: left stick to walk, right stick to look, A to jump"), 15, false, GolfUI::SoftInk()))->SetHorizontalAlignment(HAlign_Center);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Controls", "PadMenus", "In menus: left stick moves the pointer, A presses, B goes back"), 15, false, GolfUI::SoftInk()))->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
		UVerticalBoxSlot* buttonsSlot = column->AddChildToVerticalBox(buttons);
		buttonsSlot->SetHorizontalAlignment(HAlign_Center);
		buttonsSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
		UButton* reset = GolfUI::Button(WidgetTree, NSLOCTEXT("Controls", "Reset", "Back to normal"), TEXT("Cream"), 18);
		reset->OnClicked.AddDynamic(this, &UControlsPanel::HandleReset);
		buttons->AddChildToHorizontalBox(reset)->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 0.0f));
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Controls", "Close", "Done"), TEXT("Orange"), 18);
		close->OnClicked.AddDynamic(this, &UControlsPanel::HandleClose);
		buttons->AddChildToHorizontalBox(close);
	}
	return Super::RebuildWidget();
}

void UControlsPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UControlsPanel::NativeDestruct()
{
	if (UGolfControls* controls = UGolfControls::Get(this); controls && controls->IsWaiting())
	{
		controls->WaitForKey(nullptr);
	}
	Super::NativeDestruct();
}

void UControlsPanel::Refresh()
{
	for (int32 i = 0; i < rows.Num(); ++i)
	{
		rows[i]->Refresh(i == picking);
	}
}

void UControlsPanel::Pick(int32 control)
{
	UGolfControls* controls = UGolfControls::Get(this);
	if (!controls)
	{
		return;
	}
	picking = control;
	Refresh();
	controls->WaitForKey([weak = TWeakObjectPtr<UControlsPanel>(this), control](const FKey& key)
	{
		UControlsPanel* panel = weak.Get();
		UGolfControls* all = UGolfControls::Get(panel);
		if (!panel || !all)
		{
			return;
		}
		if (key.IsValid())
		{
			all->SetKey(control, key);
		}
		panel->picking = -1;
		panel->Refresh();
	});
}

void UControlsPanel::HandleReset()
{
	if (UGolfControls* controls = UGolfControls::Get(this))
	{
		controls->WaitForKey(nullptr);
		controls->ResetKeys();
	}
	picking = -1;
	Refresh();
}

void UControlsPanel::HandleClose()
{
	RemoveFromParent();
}

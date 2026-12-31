#include "UI/GolfUIManager.h"
#include "UI/GolfPrefs.h"
#include "UI/GolfPanelBase.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/MachineSystem.h"
#include "Systems/ExtrasSystem.h"
#include "Data/GolfData.h"
#include "UI/GolfUIStyle.h"
#include "UI/GolfUIParts.h"
#include "World/ManagerView.h"
#include "Materials/MaterialInterface.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Containers/Ticker.h"

// ---------------------------------------------------------------- Filling in the panels
// The Widget Blueprints own the layout and the buttons. These write the nicer wording, bars, and
// icons into widgets found by name, and skip any that a layout does not have.

static void SetLabel(const UUserWidget* widget, const TCHAR* name, const FText& text)
{
	if (UTextBlock* block = Cast<UTextBlock>(widget->GetWidgetFromName(name)))
	{
		block->SetText(text);
	}
}

static void SetBar(const UUserWidget* widget, const TCHAR* name, float percent)
{
	if (UProgressBar* bar = Cast<UProgressBar>(widget->GetWidgetFromName(name)))
	{
		bar->SetPercent(FMath::Clamp(percent, 0.0f, 1.0f));
	}
}

static FText Percent(float value)
{
	return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(value * 100.0f)));
}

// Button wording. A button that cannot be pressed gets dark text, because it turns grey.
static void SetButtonLabel(const UUserWidget* widget, const TCHAR* name, const FText& text, bool canPress)
{
	if (UTextBlock* block = Cast<UTextBlock>(widget->GetWidgetFromName(name)))
	{
		block->SetText(text);
		block->SetColorAndOpacity(FSlateColor(canPress ? FLinearColor::White : GolfUI::Hex(TEXT("2E2013"))));
	}
}

// "Hire  $50", or how much is still missing.
static FText PriceLabel(const TCHAR* verb, int32 price, int32 cash)
{
	return cash >= price
		? FText::FromString(FString::Printf(TEXT("%s  %s"), verb, *GolfUI::Dollars(price).ToString()))
		: FText::FromString(FString::Printf(TEXT("Need %s more"), *GolfUI::Dollars(price - cash).ToString()));
}

template <typename T>
static T* GetRowData(const UUserWidget* row, const TCHAR* variable)
{
	const FObjectProperty* property = FindFProperty<FObjectProperty>(row->GetClass(), variable);
	return property ? Cast<T>(property->GetObjectPropertyValue_InContainer(row)) : nullptr;
}

static void EnableBuy(const UUserWidget* row, bool canBuy)
{
	const UWidget* label = row->GetWidgetFromName(TEXT("Buy"));
	if (UButton* button = label ? Cast<UButton>(label->GetParent()) : nullptr)
	{
		button->SetIsEnabled(canBuy);
	}
}

// Carts and boots are bought once each. Carts wait in the barn.
static void FillCartRow(const UUserWidget* row, const UEquipmentData* equipment, const UCourseManager* course)
{
	const UMachineSystem* machines = course->GetGameInstance()->GetSubsystem<UMachineSystem>();
	const bool isOwned = machines && (!equipment->upgrade.IsNone() ? machines->HasUpgrade(equipment->upgrade) : equipment->boots > 0 ? machines->GetBootsLevel() >= equipment->boots : machines->IsOwned(equipment->cart));
	const FText lock = isOwned ? FText::GetEmpty() : course->GetLockReason(equipment);
	bool canBuy = !isOwned && lock.IsEmpty() && course->GetPlayerCash() >= equipment->cost;
	FText label = isOwned ? FText::FromString(TEXT("Owned")) : !lock.IsEmpty() ? NSLOCTEXT("Store", "Locked", "Locked") : PriceLabel(TEXT("Buy"), equipment->cost, course->GetPlayerCash());
	if (equipment->upgrade == TEXT("CompostSack"))
	{
		const UGardenSystem* garden = course->GetGameInstance()->GetSubsystem<UGardenSystem>();
		const int32 amount = garden ? garden->GetCompost() : 0;
		canBuy = amount > 0;
		label = canBuy ? FText::Format(NSLOCTEXT("Store", "Sell", "Sell  ${0}"), amount * UGardenSystem::sackPrice) : NSLOCTEXT("Store", "NoCompost", "No compost");
	}
	FText about = equipment->description;
	if (equipment->upgrade == TEXT("ClubCart"))
	{
		const UExtrasSystem* extras = course->GetGameInstance()->GetSubsystem<UExtrasSystem>();
		const int32 carts = extras ? extras->GetClubCarts() : 0;
		about = FText::Format(NSLOCTEXT("Store", "Carts", "{0}. You have {1} of {2}"), about, carts, UExtrasSystem::maxClubCarts);
		if (carts >= UExtrasSystem::maxClubCarts)
		{
			canBuy = false;
			label = NSLOCTEXT("Store", "AllCarts", "Owned");
		}
	}
	SetLabel(row, TEXT("InfoLabel"), equipment->equipmentName);
	SetLabel(row, TEXT("RowSub"), lock.IsEmpty() ? about : lock);
	SetButtonLabel(row, TEXT("Buy"), label, canBuy);
	EnableBuy(row, canBuy);
	if (UImage* icon = Cast<UImage>(row->GetWidgetFromName(TEXT("RowIcon"))))
	{
		icon->SetBrush(GolfUI::Picture(!equipment->upgrade.IsNone() ? *(TEXT("Ico_") + equipment->upgrade.ToString()) : equipment->boots > 0 ? TEXT("Ico_Boots") : equipment->cart == EGolfMachine::GolfCart ? TEXT("Ico_GolfCart") : equipment->cart == EGolfMachine::SnackCart ? TEXT("Ico_SnackCart") : equipment->cart == EGolfMachine::RangeCart ? TEXT("Ico_RangeCart") : TEXT("Ico_WorkCart"), 64.0f));
	}
}

static void FillEquipmentRow(const UUserWidget* row, const UEquipmentData* equipment, const UCourseManager* course)
{
	if (!equipment->IsMower())
	{
		FillCartRow(row, equipment, course);
		return;
	}
	SetLabel(row, TEXT("InfoLabel"), FText::FromString(equipment->equipmentName.ToString()));
	const bool isOwned = equipment->tier <= course->GetOwnedEquipmentTier();
	const FText lock = isOwned ? FText::GetEmpty() : course->GetLockReason(equipment);
	const bool canBuy = !isOwned && lock.IsEmpty() && course->GetPlayerCash() >= equipment->cost;
	SetLabel(row, TEXT("RowSub"), !lock.IsEmpty() ? lock : FText::FromString(equipment->tier == 0
		? FString(TEXT("Where every greenkeeper starts")) : FString::Printf(TEXT("Cuts %.1f %s wide, grass heals faster"), equipment->cutRadiusCm * (FGolfPrefs::Get().useMeters ? 0.02f : 0.02f / 0.9144f), FGolfPrefs::Get().useMeters ? TEXT("meters") : TEXT("yards"))));
	SetButtonLabel(row, TEXT("Buy"), isOwned ? FText::FromString(TEXT("Owned")) : !lock.IsEmpty() ? NSLOCTEXT("Store", "Locked", "Locked")
		: PriceLabel(TEXT("Buy"), equipment->cost, course->GetPlayerCash()), canBuy);
	EnableBuy(row, canBuy);
	if (UImage* icon = Cast<UImage>(row->GetWidgetFromName(TEXT("RowIcon"))))
	{
		icon->SetBrush(GolfUI::Picture(FString::Printf(TEXT("Ico_Mower%d"), FMath::Clamp(equipment->tier, 0, 3)), 64.0f));
	}
}

// Rows are rebuilt after every purchase, so this looks for ones that still have an empty RowSub.
static void FillRows(const UGolfPanelBase* panel)
{
	const UCourseManager* course = panel->GetCourseManager();
	const UPanelWidget* list = Cast<UPanelWidget>(panel->GetWidgetFromName(TEXT("ListContainer")));
	if (!list || !course)
	{
		return;
	}
	SetLabel(panel, TEXT("CashLabel"), GolfUI::Dollars(course->GetPlayerCash()));
	for (UWidget* child : list->GetAllChildren())
	{
		const UUserWidget* row = Cast<UUserWidget>(child);
		const UTextBlock* sub = row ? Cast<UTextBlock>(row->GetWidgetFromName(TEXT("RowSub"))) : nullptr;
		if (!sub || !sub->GetText().IsEmpty())
		{
			continue;
		}
		if (const UEquipmentData* equipment = GetRowData<UEquipmentData>(row, TEXT("Equipment")))
		{
			FillEquipmentRow(row, equipment, course);
		}
	}
}

static void FillApplicant(const UUserWidget* panel, const UStaffData* staff, const FString& side, int32 cash)
{
	if (!staff)
	{
		return;
	}
	const FString name = staff->staffName.ToString();
	SetLabel(panel, *FString::Printf(TEXT("Applicant%sLabel"), *side), FText::FromString(name));
	if (UTextBlock* signature = Cast<UTextBlock>(panel->GetWidgetFromName(*FString::Printf(TEXT("Applicant%sLabel"), *side))))
	{
		signature->SetFont(GolfUI::Handwriting(name, 30));   // signed by hand
	}
	// Their photograph goes where the drawing is in the layout.
	const FString drawing = TEXT("T_Ico_Person") + side;
	UMaterialInterface* photo = AManagerView::GetPortrait(panel->GetWorld(), name);
	panel->WidgetTree->ForEachWidget([&drawing, photo](UWidget* widget)
	{
		UImage* image = Cast<UImage>(widget);
		const UObject* shown = image ? image->GetBrush().GetResourceObject() : nullptr;
		if (photo && shown && shown->GetName() == drawing)
		{
			const FVector2D size = image->GetBrush().GetImageSize();
			image->SetBrushFromMaterial(photo);
			image->SetDesiredSizeOverride(size);
		}
	});
	SetLabel(panel, *FString::Printf(TEXT("Skill%s"), *side), Percent(staff->skillLevel));
	SetLabel(panel, *FString::Printf(TEXT("Wage%s"), *side), FText::FromString(GolfUI::Dollars(staff->dailyWage).ToString() + TEXT(" a day")));
	SetBar(panel, *FString::Printf(TEXT("SkillBar%s"), *side), staff->skillLevel);
	SetButtonLabel(panel, *FString::Printf(TEXT("Hire%s"), *side), PriceLabel(TEXT("Hire"), staff->hireCost, cash), cash >= staff->hireCost);
}

static void FillPanel(const UGolfPanelBase* panel)
{
	const UCourseManager* course = panel->GetCourseManager();
	if (const UApplicationPairData* pair = Cast<UApplicationPairData>(panel->panelContext))
	{
		FillApplicant(panel, pair->applicantA, TEXT("A"), course ? course->GetPlayerCash() : 0);
		FillApplicant(panel, pair->applicantB, TEXT("B"), course ? course->GetPlayerCash() : 0);
	}
	const UDayCycleSubsystem* dayCycle = panel->GetDayCycle();
	if (dayCycle && panel->GetWidgetFromName(TEXT("NetLabel")))
	{
		const FDayReport report = dayCycle->GetLastReport();
		SetLabel(panel, TEXT("DayLabel"), FText::FromString(FString::Printf(TEXT("Day %d Report"), report.day)));
		SetLabel(panel, TEXT("GuestLabel"), FText::AsNumber(report.guests));
		// Layouts without a clubhouse row get one combined figure, so the sum still adds up.
		const bool hasClubhouseRow = panel->GetWidgetFromName(TEXT("ClubhouseLabel")) != nullptr;
		SetLabel(panel, TEXT("RevenueLabel"), GolfUI::Dollars(report.revenue + (hasClubhouseRow ? 0 : report.clubhouseIncome)));
		SetLabel(panel, TEXT("ClubhouseLabel"), GolfUI::Dollars(report.clubhouseIncome));
		SetLabel(panel, TEXT("WagesLabel"), GolfUI::Dollars(-report.wages));
		SetLabel(panel, TEXT("GoalsLabel"), GolfUI::Dollars(report.goalBonus));
		SetLabel(panel, TEXT("NetLabel"), GolfUI::Dollars(report.net));
		SetLabel(panel, TEXT("SatisfactionLabel"), Percent(report.satisfaction));
		SetLabel(panel, TEXT("ReputationLabel"), Percent(report.reputation));
		SetBar(panel, TEXT("SatisfactionBar"), report.satisfaction);
		SetBar(panel, TEXT("ReputationBar"), report.reputation);
		if (UTextBlock* net = Cast<UTextBlock>(panel->GetWidgetFromName(TEXT("NetLabel"))))
		{
			net->SetColorAndOpacity(FSlateColor(report.net >= 0 ? GolfUI::Leaf() : GolfUI::Terracotta()));
		}
	}
	FillRows(panel);
	if (panel->GetWidgetFromName(TEXT("NetLabel")))
	{
		GolfUI::AddReportNotes(panel->WidgetTree, panel->GetGameInstance());
	}
}

// Pops the card in, then keeps the rows filled. Uses the core ticker because the game is paused.
static void AnimatePanel(UGolfPanelBase* panel)
{
	panel->SetRenderOpacity(0.0f);
	const TSharedRef<float> age = MakeShared<float>(0.0f);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[weakPanel = TWeakObjectPtr<UGolfPanelBase>(panel), age](float deltaTime)
		{
			UGolfPanelBase* open = weakPanel.Get();
			if (!open || !open->IsInViewport())
			{
				return false;
			}
			*age += FMath::Min(deltaTime, 0.05f);
			const float in = FMath::Clamp(*age / 0.28f, 0.0f, 1.0f) - 1.0f;
			open->SetRenderOpacity(FMath::Clamp(*age / 0.14f, 0.0f, 1.0f));
			if (UWidget* card = open->GetWidgetFromName(TEXT("Card")))
			{
				card->SetRenderScale(FVector2D(0.86 + 0.14 * (1.0 + 2.7 * in * in * in + 1.7 * in * in)));
			}
			FillRows(open);
			return true;
		}));
}

UGolfPanelBase* UGolfUIManager::ShowPanel(TSubclassOf<UGolfPanelBase> panelClass, UObject* context)
{
	if (activePanel || !panelClass.Get())
	{
		return nullptr;
	}

	UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	APlayerController* controller = world ? UGameplayStatics::GetPlayerController(world, 0) : nullptr;
	if (!controller)
	{
		return nullptr;
	}

	UGolfPanelBase* panel = CreateWidget<UGolfPanelBase>(controller, panelClass);
	if (!panel)
	{
		return nullptr;
	}

	activePanel = panel;
	panel->AddToViewport(10);
	panel->InitPanel(context);
	FillPanel(panel);
	AnimatePanel(panel);

	SetHudVisible(false);
	UGolfAudioSubsystem::Play(world, TEXT("ui_open"));

	FInputModeUIOnly inputMode;
	inputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	if (panel->IsFocusable())
	{
		inputMode.SetWidgetToFocus(panel->TakeWidget());   // so its keys work, like M on the map
	}
	controller->SetInputMode(inputMode);
	controller->bShowMouseCursor = true;
	UGameplayStatics::SetGamePaused(world, true);

	onPanelOpened.Broadcast();
	return panel;
}

void UGolfUIManager::CloseActivePanel()
{
	if (!activePanel)
	{
		return;
	}

	activePanel->RemoveFromParent();
	activePanel = nullptr;

	UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (world)
	{
		UGameplayStatics::SetGamePaused(world, false);
		UGolfAudioSubsystem::Play(world, TEXT("ui_close"));
		if (APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0))
		{
			controller->SetInputMode(FInputModeGameOnly());
			controller->bShowMouseCursor = false;
		}
	}

	SetHudVisible(true);
	onPanelClosed.Broadcast();
}

void UGolfUIManager::RegisterHud(UUserWidget* hudWidget)
{
	hud = hudWidget;
}

void UGolfUIManager::SetHudVisible(bool visible)
{
	if (UUserWidget* hudWidget = hud.Get())
	{
		hudWidget->SetVisibility(visible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

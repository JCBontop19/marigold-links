// CourseMapPanel.cpp

#include "UI/CourseMapPanel.h"
#include "UI/GolfPrefs.h"
#include "UI/GolfControls.h"
#include "UI/GolfUIStyle.h"
#include "UI/GolfUIParts.h"
#include "Data/GolfData.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "World/EquipmentBarn.h"
#include "World/ParkedMachine.h"
#include "World/RideSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"

namespace
{
	constexpr float mapSize = 740.0f;

	// The square of the course that T_MapUI_Color shows: its corner and its size in cm.
	constexpr double mapLeft = -6200.0;
	constexpr double mapTop = -50200.0;
	constexpr double mapSpan = 111000.0;

	FVector2D WorldToMap(const FVector& location)
	{
		return FVector2D((location.X - mapLeft) / mapSpan, (location.Y - mapTop) / mapSpan) * mapSize;
	}

	const TCHAR* machineIcons[] =
	{
		TEXT("Ico_Mower0"), TEXT("Ico_Mower1"), TEXT("Ico_Mower2"), TEXT("Ico_Mower3"), TEXT("Ico_GolfCart"), TEXT("Ico_WorkCart"), TEXT("Ico_SnackCart"), TEXT("Ico_RangeCart")
	};
}

TSharedRef<SWidget> UCourseMapPanel::RebuildWidget()
{
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = canvas;

		UBorder* dim = WidgetTree->ConstructWidget<UBorder>();
		dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.55f));
		UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
		dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		dimSlot->SetOffsets(FMargin(0.0f));

		UBorder* frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		frame->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		frame->SetPadding(FMargin(72.0f, 58.0f, 72.0f, 72.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetSize(FVector2D(1540.0, 920.0));

		UHorizontalBox* page = WidgetTree->ConstructWidget<UHorizontalBox>();
		frame->AddChild(page);

		// Left: the map with everything on top of it.
		USizeBox* mapBox = WidgetTree->ConstructWidget<USizeBox>();
		mapBox->SetWidthOverride(mapSize);
		mapBox->SetHeightOverride(mapSize);
		UHorizontalBoxSlot* mapSlot = page->AddChildToHorizontalBox(mapBox);
		mapSlot->SetVerticalAlignment(VAlign_Center);
		mapSlot->SetPadding(FMargin(0.0f, 0.0f, 30.0f, 0.0f));
		UOverlay* layers = WidgetTree->ConstructWidget<UOverlay>();
		mapBox->AddChild(layers);
		layers->AddChildToOverlay(GolfUI::Image(WidgetTree, FGolfPrefs::Get().useMeters ? TEXT("MapUI_ColorM") : TEXT("MapUI_Color"), mapSize));
		markers = WidgetTree->ConstructWidget<UCanvasPanel>();
		UOverlaySlot* markerSlot = layers->AddChildToOverlay(markers);
		markerSlot->SetHorizontalAlignment(HAlign_Fill);
		markerSlot->SetVerticalAlignment(VAlign_Fill);

		// Right: what each hole needs.
		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		page->AddChildToHorizontalBox(column)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Map", "Title", "Course map"), 36, true, GolfUI::Terracotta()))->SetHorizontalAlignment(HAlign_Center);
		holeList = WidgetTree->ConstructWidget<UVerticalBox>();
		UVerticalBoxSlot* listSlot = column->AddChildToVerticalBox(holeList);
		listSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		listSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 8.0f));
		const UGolfControls* controls = UGolfControls::Get(this);
		const FString key = !controls ? FString(TEXT("M")) : controls->IsUsingPad() ? FString(TEXT("B")) : controls->GetKeyName(EKeys::M);
		UButton* close = GolfUI::Button(WidgetTree, FText::Format(NSLOCTEXT("Map", "Close", "Close  ({0})"), FText::FromString(key)), TEXT("Orange"), 19);
		close->OnClicked.AddDynamic(this, &UCourseMapPanel::HandleClose);
		column->AddChildToVerticalBox(close)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UCourseMapPanel::NativeConstruct()
{
	Super::NativeConstruct();
	SetKeyboardFocus();
	if (!markers || !holeList || markers->GetChildrenCount() > 0)
	{
		return;
	}
	AddMarkers();
	if (const UCourseManager* course = GetCourseManager())
	{
		for (const UHoleData* hole : course->GetAllHoleData())
		{
			if (hole && hole->countsForRevenue)
			{
				GolfUI::AddHoleRow(WidgetTree, holeList, GetGameInstance(), hole->holeNumber);
			}
		}
	}
}

FReply UCourseMapPanel::NativeOnKeyDown(const FGeometry& geometry, const FKeyEvent& keyEvent)
{
	const UGolfControls* controls = UGolfControls::Get(this);
	if (keyEvent.GetKey() == (controls ? controls->GetKey(EKeys::M) : FKey(EKeys::M)) || keyEvent.GetKey() == EKeys::Escape)
	{
		ClosePanel();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(geometry, keyEvent);
}

UImage* UCourseMapPanel::AddMarker(const TCHAR* picture, const FVector& worldLocation, float size, float angle)
{
	UImage* image = GolfUI::Image(WidgetTree, picture, size);
	image->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	image->SetRenderTransformAngle(angle);
	UCanvasPanelSlot* markerSlot = markers->AddChildToCanvas(image);
	markerSlot->SetAlignment(FVector2D(0.5, 0.5));
	markerSlot->SetPosition(WorldToMap(worldLocation));
	markerSlot->SetSize(FVector2D(size, size));
	return image;
}

void UCourseMapPanel::AddMarkers()
{
	const URideSubsystem* ride = GetWorld() ? GetWorld()->GetSubsystem<URideSubsystem>() : nullptr;
	const AEquipmentBarn* barn = ride ? ride->GetBarn() : nullptr;
	if (barn)
	{
		AddMarker(TEXT("Ico_Barn"), barn->GetActorLocation(), 46.0f);
		for (const AParkedMachine* machine : ride->GetParked())
		{
			// The ones in the barn would only pile up on top of it.
			if (machine && FVector::DistSquared2D(machine->GetActorLocation(), barn->GetActorLocation()) > FMath::Square(1100.0))
			{
				AddMarker(machineIcons[FMath::Clamp(static_cast<int32>(machine->GetMachine()), 0, static_cast<int32>(UE_ARRAY_COUNT(machineIcons)) - 1)], machine->GetActorLocation(), 38.0f);
			}
		}
	}
	if (const APawn* pawn = GetOwningPlayerPawn())
	{
		// The arrow is drawn pointing up, which is -Y on the course.
		AddMarker(TEXT("Ico_You"), pawn->GetActorLocation(), 44.0f, static_cast<float>(pawn->GetControlRotation().Yaw) + 90.0f);
	}
}

void UCourseMapPanel::HandleClose()
{
	ClosePanel();
}

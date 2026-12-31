// ManagerPanel.cpp

#include "UI/ManagerPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/GolfSaveSubsystem.h"
#include "World/ManagerView.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// ---------------------------------------------------------------- One button

void ULookButton::SetupColor(const FLinearColor& inColor, const FText& tip, bool inIsPicked, float inSize, TFunction<void()> inPick)
{
	isColor = true;
	color = inColor;
	text = tip;
	isPicked = inIsPicked;
	size = inSize;
	pick = MoveTemp(inPick);
}

void ULookButton::SetupText(const FText& inText, const FString& inKind, TFunction<void()> inPick)
{
	text = inText;
	kind = inKind;
	pick = MoveTemp(inPick);
}

TSharedRef<SWidget> ULookButton::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		if (!isColor)
		{
			UButton* button = GolfUI::Button(WidgetTree, text, kind, 16);
			button->OnClicked.AddDynamic(this, &ULookButton::HandleClicked);
			WidgetTree->RootWidget = button;
			return Super::RebuildWidget();
		}
		// The same pots as on the paint bench. A dark ring marks the color it has now.
		USizeBox* box = WidgetTree->ConstructWidget<USizeBox>();
		box->SetWidthOverride(size);
		box->SetHeightOverride(size);
		WidgetTree->RootWidget = box;
		UBorder* ring = WidgetTree->ConstructWidget<UBorder>();
		ring->SetBrush(GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f)));
		ring->SetBrushColor(isPicked ? GolfUI::Ink() : GolfUI::Hex(TEXT("C9AD74")));
		ring->SetPadding(FMargin(isPicked ? 5.0f : 2.0f));
		box->AddChild(ring);
		const auto face = [this](float light)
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
		button->SetToolTipText(text);
		button->OnClicked.AddDynamic(this, &ULookButton::HandleClicked);
		ring->AddChild(button);
	}
	return Super::RebuildWidget();
}

void ULookButton::HandleClicked()
{
	if (pick)
	{
		const TFunction<void()> chosen = pick;   // picking rebuilds the row this button is in
		chosen();
	}
}

// ---------------------------------------------------------------- The screen

void UManagerPanel::OpenForNewGame(UWorld* world)
{
	if (UManagerPanel* panel = world ? CreateWidget<UManagerPanel>(world, UManagerPanel::StaticClass()) : nullptr)
	{
		panel->isNewGame = true;
		panel->AddToViewport(60);
	}
}

TSharedRef<SWidget> UManagerPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(1420.0, 980.0), NSLOCTEXT("Manager", "Title", "Your manager"));
		UHorizontalBox* page = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(page)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// Left: the picture and what turns it.
		UVerticalBox* left = WidgetTree->ConstructWidget<UVerticalBox>();
		page->AddChildToHorizontalBox(left)->SetPadding(FMargin(0.0f, 4.0f, 34.0f, 0.0f));
		USizeBox* photoSize = WidgetTree->ConstructWidget<USizeBox>();
		photoSize->SetWidthOverride(440.0f);
		photoSize->SetHeightOverride(630.0f);
		photo = WidgetTree->ConstructWidget<UImage>();
		photoSize->AddChild(photo);
		UBorder* mat = WidgetTree->ConstructWidget<UBorder>();
		mat->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		mat->SetPadding(FMargin(8.0f, 10.0f));
		mat->AddChild(photoSize);
		left->AddChildToVerticalBox(mat);
		UHorizontalBox* turns = WidgetTree->ConstructWidget<UHorizontalBox>();
		UVerticalBoxSlot* turnSlot = left->AddChildToVerticalBox(turns);
		turnSlot->SetHorizontalAlignment(HAlign_Center);
		turnSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		UButton* turnLeft = GolfUI::Button(WidgetTree, FText::FromString(TEXT("<")), TEXT("Cream"), 20);
		turnLeft->OnClicked.AddDynamic(this, &UManagerPanel::HandleLeft);
		turns->AddChildToHorizontalBox(turnLeft);
		UButton* closer = GolfUI::Button(WidgetTree, NSLOCTEXT("Manager", "Closer", "Closer"), TEXT("Cream"), 17);
		closeLabel = Cast<UTextBlock>(closer->GetChildAt(0));
		closer->OnClicked.AddDynamic(this, &UManagerPanel::HandleClose);
		turns->AddChildToHorizontalBox(closer)->SetPadding(FMargin(8.0f, 0.0f));
		UButton* turnRight = GolfUI::Button(WidgetTree, FText::FromString(TEXT(">")), TEXT("Cream"), 20);
		turnRight->OnClicked.AddDynamic(this, &UManagerPanel::HandleRight);
		turns->AddChildToHorizontalBox(turnRight);

		// Right: everything there is to pick.
		rows = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* rowsSlot = page->AddChildToHorizontalBox(rows);
		rowsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		rowsSlot->SetVerticalAlignment(VAlign_Center);

		UHorizontalBox* foot = WidgetTree->ConstructWidget<UHorizontalBox>();
		UVerticalBoxSlot* footSlot = column->AddChildToVerticalBox(foot);
		footSlot->SetHorizontalAlignment(HAlign_Center);
		footSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		UButton* surprise = GolfUI::Button(WidgetTree, NSLOCTEXT("Manager", "Surprise", "Surprise me"), TEXT("Cream"), 20);
		surprise->OnClicked.AddDynamic(this, &UManagerPanel::HandleSurprise);
		foot->AddChildToHorizontalBox(surprise)->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
		UButton* done = GolfUI::Button(WidgetTree, isNewGame ? NSLOCTEXT("Manager", "Start", "Start the first day") : NSLOCTEXT("Manager", "Done", "Done"), TEXT("Orange"), 20);
		done->OnClicked.AddDynamic(this, &UManagerPanel::HandleDone);
		foot->AddChildToHorizontalBox(done);
	}
	return Super::RebuildWidget();
}

void UManagerPanel::NativeConstruct()
{
	Super::NativeConstruct();
	const UPeopleSystem* people = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPeopleSystem>() : nullptr;
	look = people ? people->GetManager() : FPersonLook();
	view = AManagerView::Open(GetWorld());
	if (view && photo)
	{
		// The camera leaves the alpha empty, so the picture goes through a material that fills it in.
		if (UMaterialInterface* paper = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/People/M_ManagerPhoto.M_ManagerPhoto"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UMaterialInstanceDynamic* print = UMaterialInstanceDynamic::Create(paper, this);
			print->SetTextureParameterValue(TEXT("Photo"), view->GetPicture());
			photo->SetBrushFromMaterial(print);
		}
	}
	Refresh();
}

void UManagerPanel::NativeDestruct()
{
	if (view)
	{
		view->Destroy();
		view = nullptr;
	}
	Super::NativeDestruct();
}

void UManagerPanel::Change(TFunctionRef<void(FPersonLook&)> edit)
{
	edit(look);
	Refresh();
}

UHorizontalBox* UManagerPanel::StartRow(const FText& label, bool isBeside)
{
	UHorizontalBox* row = isBeside && rows->GetChildrenCount() > 0 ? Cast<UHorizontalBox>(rows->GetChildAt(rows->GetChildrenCount() - 1)) : nullptr;
	UTextBlock* name = GolfUI::Text(WidgetTree, label, 17);
	if (row)
	{
		UHorizontalBoxSlot* nameSlot = row->AddChildToHorizontalBox(name);
		nameSlot->SetVerticalAlignment(VAlign_Center);
		nameSlot->SetPadding(FMargin(26.0f, 0.0f, 12.0f, 0.0f));
		return row;
	}
	row = WidgetTree->ConstructWidget<UHorizontalBox>();
	rows->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	USizeBox* nameBox = WidgetTree->ConstructWidget<USizeBox>();
	nameBox->SetWidthOverride(116.0f);
	nameBox->AddChild(name);
	row->AddChildToHorizontalBox(nameBox)->SetVerticalAlignment(VAlign_Center);
	return row;
}

void UManagerPanel::AddColors(const FText& label, int32 count, int32 current, TFunction<FLinearColor(int32)> getColor, TFunction<FText(int32)> getName, TFunction<void(FPersonLook&, int32)> set, bool isBeside)
{
	UHorizontalBox* row = StartRow(label, isBeside);
	for (int32 i = 0; i < count; ++i)
	{
		ULookButton* pot = CreateWidget<ULookButton>(this, ULookButton::StaticClass());
		pot->SetupColor(getColor(i), getName ? getName(i) : FText::GetEmpty(), i == current, 40.0f, [this, set, i]() { Change([&set, i](FPersonLook& person) { set(person, i); }); });
		UHorizontalBoxSlot* potSlot = row->AddChildToHorizontalBox(pot);
		potSlot->SetPadding(FMargin(1.0f, 0.0f));
		potSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UManagerPanel::AddChoice(const FText& label, const TArray<FText>& choices, int32 current, TFunction<void(FPersonLook&, int32)> set, bool isBeside)
{
	UHorizontalBox* row = StartRow(label, isBeside);
	for (int32 i = 0; i < choices.Num(); ++i)
	{
		ULookButton* button = CreateWidget<ULookButton>(this, ULookButton::StaticClass());
		button->SetupText(choices[i], i == current ? TEXT("Green") : TEXT("Cream"), [this, set, i]() { Change([&set, i](FPersonLook& person) { set(person, i); }); });
		row->AddChildToHorizontalBox(button)->SetPadding(FMargin(1.0f, 0.0f));
	}
}

void UManagerPanel::Refresh()
{
	if (!rows)
	{
		return;
	}
	if (view)
	{
		view->Wear(look);
	}
	rows->ClearChildren();
	const bool isWoman = UPeopleSystem::IsWoman(look);
	auto numbers = [](int32 count)
	{
		TArray<FText> list;
		for (int32 i = 1; i <= count; ++i)
		{
			list.Add(FText::AsNumber(i));
		}
		return list;
	};
	auto cloth = [](int32 i) { return UPeopleSystem::GetClothColor(i); };
	auto clothName = [](int32 i) { return UPeopleSystem::GetClothName(i); };

	// Man or woman first: it decides which faces and hair there are.
	const int32 firstFace = isWoman ? UPeopleSystem::firstWoman : 0;
	AddChoice(NSLOCTEXT("Manager", "Gender", "I am a"), { NSLOCTEXT("Manager", "Man", "Man"), NSLOCTEXT("Manager", "Woman", "Woman") }, isWoman ? 1 : 0, [](FPersonLook& person, int32 i)
	{
		if (UPeopleSystem::IsWoman(person) != (i == 1))
		{
			person.face = i == 1 ? UPeopleSystem::firstWoman : 0;
			person.hair = 0;
		}
	});
	AddChoice(NSLOCTEXT("Manager", "Age", "Age"), { NSLOCTEXT("Manager", "Younger", "Younger"), NSLOCTEXT("Manager", "Older", "Older") }, look.isOlder ? 1 : 0, [](FPersonLook& person, int32 i) { person.isOlder = i == 1; }, true);
	AddChoice(NSLOCTEXT("Manager", "Face", "Face"), numbers(isWoman ? UPeopleSystem::faceCount - UPeopleSystem::firstWoman : UPeopleSystem::firstWoman), look.face - firstFace,
		[firstFace](FPersonLook& person, int32 i) { person.face = firstFace + i; });
	AddColors(NSLOCTEXT("Manager", "Skin", "Skin"), UPeopleSystem::toneCount, look.tone, [isWoman](int32 i) { return UPeopleSystem::GetToneColor(i, isWoman); }, nullptr, [](FPersonLook& person, int32 i) { person.tone = i; });
	AddColors(NSLOCTEXT("Manager", "Eyes", "Eyes"), UPeopleSystem::eyeCount, look.eyes, [](int32 i) { return UPeopleSystem::GetEyeColor(i); }, nullptr, [](FPersonLook& person, int32 i) { person.eyes = i; }, true);
	AddChoice(NSLOCTEXT("Manager", "Hair", "Hair"), numbers(UPeopleSystem::hairCount), look.hair, [](FPersonLook& person, int32 i) { person.hair = i; });
	AddColors(NSLOCTEXT("Manager", "HairColor", "Color"), UPeopleSystem::hairColorCount, look.hairColor, [](int32 i) { return UPeopleSystem::GetHairColor(i); }, nullptr, [](FPersonLook& person, int32 i) { person.hairColor = i; }, true);
	AddChoice(NSLOCTEXT("Manager", "Top", "Top"), { NSLOCTEXT("Manager", "Polo", "Polo"), NSLOCTEXT("Manager", "Zip", "Quarter-zip") }, look.hasZip ? 1 : 0, [](FPersonLook& person, int32 i) { person.hasZip = i == 1; });
	AddColors(NSLOCTEXT("Manager", "TopColor", "Top color"), UPeopleSystem::clothCount, look.shirt, cloth, clothName, [](FPersonLook& person, int32 i) { person.shirt = i; });
	AddColors(look.hasZip ? NSLOCTEXT("Manager", "ZipTrim", "Zip") : NSLOCTEXT("Manager", "Collar", "Collar"), UPeopleSystem::clothCount, look.trim, cloth, clothName, [](FPersonLook& person, int32 i) { person.trim = i; });
	AddChoice(NSLOCTEXT("Manager", "Bottoms", "Bottoms"), { NSLOCTEXT("Manager", "Trousers", "Trousers"), isWoman ? NSLOCTEXT("Manager", "Skirt", "Skirt") : NSLOCTEXT("Manager", "Shorts", "Shorts") }, look.hasShorts ? 1 : 0, [](FPersonLook& person, int32 i) { person.hasShorts = i == 1; });
	AddColors(NSLOCTEXT("Manager", "BottomColor", "Color"), UPeopleSystem::clothCount, look.pants, cloth, clothName, [](FPersonLook& person, int32 i) { person.pants = i; });
	AddChoice(NSLOCTEXT("Manager", "Cap", "Cap"), { NSLOCTEXT("Manager", "NoCap", "None"), NSLOCTEXT("Manager", "ClubCap", "Club cap") }, look.hasCap ? 1 : 0, [](FPersonLook& person, int32 i) { person.hasCap = i == 1; });
	AddColors(NSLOCTEXT("Manager", "Shoes", "Shoes"), UPeopleSystem::shoeCount, look.shoes, [](int32 i) { return UPeopleSystem::GetShoeColor(i); }, nullptr, [](FPersonLook& person, int32 i) { person.shoes = i; }, true);
	if (look.hasCap)
	{
		AddColors(NSLOCTEXT("Manager", "CapColor", "Cap color"), UPeopleSystem::clothCount, look.cap, cloth, clothName, [](FPersonLook& person, int32 i) { person.cap = i; });
	}
}

void UManagerPanel::HandleSurprise()
{
	const FPersonLook random = UPeopleSystem::MakeGolfer(FMath::RandRange(1, MAX_int32 - 1));
	Change([&random](FPersonLook& person) { person = random; });
}

void UManagerPanel::HandleLeft()
{
	if (view) { view->Turn(-45.0f); }
}

void UManagerPanel::HandleRight()
{
	if (view) { view->Turn(45.0f); }
}

void UManagerPanel::HandleClose()
{
	isClose = !isClose;
	if (view)
	{
		view->ShowFace(isClose);
	}
	if (closeLabel)
	{
		closeLabel->SetText(isClose ? NSLOCTEXT("Manager", "Whole", "Head to toe") : NSLOCTEXT("Manager", "Closer", "Closer"));
	}
}

void UManagerPanel::HandleDone()
{
	UGameInstance* gameInstance = GetGameInstance();
	if (UPeopleSystem* people = gameInstance ? gameInstance->GetSubsystem<UPeopleSystem>() : nullptr)
	{
		people->SetManager(look);
	}
	if (!isNewGame)
	{
		ClosePanel();
		return;
	}
	if (UGolfSaveSubsystem* saves = gameInstance ? gameInstance->GetSubsystem<UGolfSaveSubsystem>() : nullptr)
	{
		saves->SaveFirstMorning();
	}
	RemoveFromParent();
	UGameplayStatics::OpenLevel(GetWorld(), TEXT("Lvl_Course"));
}

// PinButton.cpp

#include "UI/PinButton.h"
#include "UI/GolfUIStyle.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

void UPinButton::Setup(UWidgetTree* tree, int32 inHoleNumber)
{
	holeNumber = inHoleNumber;
	FButtonStyle style = GolfUI::ButtonStyle(TEXT("Cream"));
	style.SetNormalPadding(FMargin(9.0f, 3.0f, 9.0f, 8.0f));
	style.SetPressedPadding(FMargin(9.0f, 7.0f, 9.0f, 4.0f));
	SetStyle(style);
	picture = GolfUI::Image(tree, TEXT("Ico_Pin0"), 26.0f);
	AddChild(picture);
	OnClicked.AddDynamic(this, &UPinButton::HandlePick);
	Refresh();
}

void UPinButton::HandlePick()
{
	const UWorld* world = GetWorld();
	if (UCourseJobsSystem* jobs = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UCourseJobsSystem>() : nullptr)
	{
		jobs->SetPin(holeNumber, (jobs->GetPin(holeNumber) + 1) % UCourseJobsSystem::pinCount);
		Refresh();
	}
}

void UPinButton::Refresh()
{
	const UWorld* world = GetWorld();
	const UCourseJobsSystem* jobs = world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UCourseJobsSystem>() : nullptr;
	if (jobs && picture)
	{
		const int32 pin = jobs->GetPin(holeNumber);
		picture->SetBrush(GolfUI::Picture(FString::Printf(TEXT("Ico_Pin%d"), pin), 26.0f));
		SetToolTipText(pin == 0 ? NSLOCTEXT("Pins", "Easy", "Easy pin. Golfers like it")
			: pin == 1 ? NSLOCTEXT("Pins", "Medium", "Medium pin") : NSLOCTEXT("Pins", "Hard", "Hard pin. Golfers grumble, but better players pay 10% more"));
	}
}
